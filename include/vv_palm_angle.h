#ifndef VV_PALM_ANGLE_H
#define VV_PALM_ANGLE_H
#include "vv_palm_photo.h"
#include <math.h>

/* Image coordinates: clockwise degrees from up. */
typedef struct {
    double degrees,cx,cy,scale;
} vv_palm_pose;

typedef struct {
    vv_photo_work scan;
    uint8_t upright[384*384*3];
} vv_angle_work;

typedef struct {
    vv_palm_pose pose;
    int w,h,thumb_left;
    vv_photo_result fit;
    vv_photo_quality quality;
} vv_angle_result;

static inline double vv_angle_rad(double degrees) {
    return degrees*0.017453292519943295;
}

/* Estimate the hand axis from a compact foreground distance map.
 * A separated set of fingers should score higher than the wrist. */
static inline enum vv_pv_status vv_palm_estimate(const uint8_t *rgb,size_t bytes,
        int w,int h,vv_photo_work *ws,vv_palm_pose *pose) {
    if(!pose) return VV_PV_INVALID;
    memset(pose,0,sizeof *pose);
    if(!ws || !rgb || w<96 || h<96 || w>8192 || h>8192 ||
        bytes<(size_t)w*h*3) return VV_PV_INVALID;
    int scale=w>h?w:h,nx=w*192/scale,ny=h*192/scale;
    if(nx<24 || ny<24) return VV_PV_RETAKE;
    /* Allow near-neutral fingers under cool lighting. */
    memset(ws->dist,0,sizeof ws->dist);
    for(int y=1;y<ny-1;y++) for(int x=1;x<nx-1;x++) {
        int count=0;
        for(int j=0;j<4;j++) for(int k=0;k<4;k++) {
            int a=(8*x+2*k+1)*w/(8*nx),b=(8*y+2*j+1)*h/(8*ny);
            const uint8_t *p=rgb+3*(b*w+a);
            count+=p[0]+6>p[1] && p[0]+7>p[2] && p[1]+12>p[2] &&
                   p[0]<p[1]+85 && p[1]>40 && p[1]<235;
        }
        ws->dist[y*192+x]=count>=9;
    }
    int *d=ws->dist;
    for(int y=1;y<ny-1;y++) for(int x=1;x<nx-1;x++) {
        int i=y*192+x;
        if(d[i]) d[i]=vv_photo_min(3+vv_photo_min(d[i-1],d[i-192]),
                                   4+vv_photo_min(d[i-193],d[i-191]));
    }
    int best=0,sx=0,sy=0,n=0;
    for(int y=ny-2;y>0;y--) for(int x=nx-2;x>0;x--) {
        int i=y*192+x;
        d[i]=vv_photo_min(d[i],vv_photo_min(3+vv_photo_min(d[i+1],d[i+192]),
                                             4+vv_photo_min(d[i+193],d[i+191])));
        if(d[i]>best) {best=d[i];sx=sy=n=0;}
        if(d[i]==best) {sx+=x;sy+=y;n++;}
    }
    if(best<36 || !n) return VV_PV_RETAKE;
    double ox=(double)sx/n,oy=(double)sy/n,r=best/3.0;
    if(d[(int)(oy+0.5)*192+(int)(ox+0.5)]<best/2) return VV_PV_RETAKE;
    int score[360],peak=0;
    for(int deg=0;deg<360;deg++) {
        double c=cos(vv_angle_rad(deg)),s=sin(vv_angle_rad(deg));
        int sum=0;
        for(int j=12;j<=27;j++) {
            double along=r*j/10;
            int runs=0,last=0,pixels=0;
            for(int k=-20;k<=20;k++) {
                double across=r*k/20;
                int x=(int)floor(ox+s*along+c*across+0.5);
                int y=(int)floor(oy-c*along+s*across+0.5);
                int on=x>=0 && y>=0 && x<nx && y<ny && d[y*192+x]>=4;
                if(on) {
                    int width=d[y*192+x];
                    int weight=24-(k<0?-k:k);
                    pixels+=width*10>best*4 ? -weight : weight;
                }
                runs+=on && !last;
                last=on;
            }
            sum+=pixels+120*vv_photo_min(runs,4);
        }
        score[deg]=sum;
        if(sum>score[peak]) peak=deg;
    }
    if(score[peak]<3200) return VV_PV_RETAKE;
    double weighted=0,total=0;
    for(int i=-24;i<=24;i++) {
        double v=score[(peak+360+i)%360]-score[peak]*0.65;
        if(v>0) {weighted+=i*v;total+=v;}
    }
    for(int i=60;i<=300;i++)
        if(score[(peak+i)%360]*100>=score[peak]*95) return VV_PV_RETAKE;
    double angle=peak+weighted/total;
    pose->degrees=angle<0?angle+360:angle>=360?angle-360:angle;
    pose->cx=(ox+0.5)*scale/192-0.5;
    pose->cy=(oy+0.5)*scale/192-0.5;
    pose->scale=r*scale/(192*44);
    return VV_PV_OK;
}

/* Rotate about the estimated palm centre. Pixel centres are integer points. */
static inline void vv_palm_project(const vv_palm_pose *pose,double c,double s,
        double u,double v,double *x,double *y) {
    u-=191.5;
    v-=311.5;
    *x=pose->cx+pose->scale*(c*u-s*v);
    *y=pose->cy+pose->scale*(s*u+c*v);
}

static inline int vv_palm_valid_pose(const vv_palm_pose *pose,int w,int h) {
    return pose && w>=96 && h>=96 && w<=8192 && h<=8192 &&
        pose->degrees>=0 && pose->degrees<=360 && pose->scale>=0.05 &&
        pose->scale<=160 && pose->cx>=0 && pose->cx<w && pose->cy>=0 && pose->cy<h;
}

/* A supplied pose overrides automatic orientation for manual review. */
static inline enum vv_pv_status vv_palm_scan_angle(const uint8_t *rgb,size_t bytes,
        int w,int h,int thumb_left,const vv_palm_pose *manual,
        vv_angle_work *work,vv_angle_result *out) {
    if(!out) return VV_PV_INVALID;
    vv_palm_pose pose={0,0,0,0};
    if(manual) pose=*manual;
    memset(out,0,sizeof *out);
    if(!work || !rgb || w<96 || h<96 || w>8192 || h>8192 ||
       bytes<(size_t)w*h*3 || thumb_left<0 || thumb_left>1) return VV_PV_INVALID;
    if(!manual && vv_palm_estimate(rgb,bytes,w,h,&work->scan,&pose)!=VV_PV_OK) {
        out->quality.flags=VV_PHOTO_FRAME;
        return VV_PV_RETAKE;
    }
    if(!vv_palm_valid_pose(&pose,w,h)) return VV_PV_INVALID;
    if(pose.degrees==360) pose.degrees=0;
    out->pose=pose; out->w=w; out->h=h; out->thumb_left=thumb_left;
    double c=cos(vv_angle_rad(pose.degrees)),s=sin(vv_angle_rad(pose.degrees));
    for(int v=0;v<384;v++) for(int u=0;u<384;u++) {
        double x,y;
        vv_palm_project(&pose,c,s,u,v,&x,&y);
        uint8_t *dst=work->upright+3*(384*v+u);
        if(x<0 || y<0 || x>w-1 || y>h-1) {
            dst[0]=dst[1]=dst[2]=0;
            continue;
        }
        int ix=(int)x,iy=(int)y;
        if(ix==w-1) ix--;
        if(iy==h-1) iy--;
        const uint8_t *p=rgb+3*(iy*w+ix);
        x-=ix; y-=iy;
        for(int k=0;k<3;k++)
            dst[k]=(uint8_t)(0.5+(1-y)*((1-x)*p[k]+x*p[k+3])+
                               y*((1-x)*p[3*w+k]+x*p[3*w+k+3]));
    }
    enum vv_pv_status rc=vv_photo_scan_checked(work->upright,sizeof work->upright,
        384,384,thumb_left,&work->scan,&out->fit,&out->quality);
    if(rc==VV_PV_OK && out->fit.turn!=0) {
        memset(&out->fit,0,sizeof out->fit);
        out->quality.flags=VV_PHOTO_FRAME;
        return VV_PV_RETAKE;
    }
    /* The second localization can shift toward a broad wrist. Compare
     * with the original pose only if a transverse path is missing. */
    if(rc==VV_PV_OK && out->fit.lines.suggested==4u && !out->fit.lines.ambiguous) {
        vv_photo_result candidate;
        memset(&candidate,0,sizeof candidate);
        candidate.radius=22;
        memcpy(work->scan.fg,work->scan.crop,sizeof work->scan.crop);
        enum vv_pv_status alt=vv_photo_fit(work->upright,384,384,384,192,192,
            thumb_left,256,96,156,&work->scan,&candidate);
        if(alt==VV_PV_OK && (candidate.lines.suggested&6u)==6u &&
           !candidate.lines.ambiguous && !(candidate.lines.suggested&24u))
            out->fit=candidate;
        else memcpy(work->scan.crop,work->scan.fg,sizeof work->scan.crop);
    }
    return rc;
}

static inline enum vv_sm_status vv_palm_angle_trace(const vv_angle_result *r,
        int topic,vv_photo_path *out) {
    if(!out) return VV_SM_INVALID;
    memset(out,0,sizeof *out);
    if(!r || topic<0 || topic>4) return VV_SM_INVALID;
    if(r->quality.flags) return VV_SM_NO_REFERENCE;
    if(!vv_palm_valid_pose(&r->pose,r->w,r->h)) return VV_SM_INVALID;
    vv_photo_path src;
    enum vv_sm_status rc=vv_photo_trace(&r->fit,384,384,r->thumb_left,topic,&src);
    if(rc!=VV_SM_OK) return rc;
    double c=cos(vv_angle_rad(r->pose.degrees)),s=sin(vv_angle_rad(r->pose.degrees));
    int move=1;
    for(int i=0;i<src.count;i++) {
        double x,y;
        vv_palm_project(&r->pose,c,s,src.points[i].x,src.points[i].y,&x,&y);
        if(x<0 || y<0 || x>r->w-1 || y>r->h-1) {move=1;continue;}
        vv_photo_point *pt=out->points+out->count++;
        pt->x=(int)(x+0.5); pt->y=(int)(y+0.5);
        pt->move=move || src.points[i].move;
        move=0;
    }
    if(!out->count) return VV_SM_NO_REFERENCE;
    out->rgb=src.rgb;
    return VV_SM_OK;
}

static inline enum vv_sm_status vv_palm_angle_overlay(const vv_angle_result *r,
        uint8_t *rgba,size_t capacity) {
    if(!r || !rgba || r->w<96 || r->w>8192 || r->h<96 || r->h>8192 ||
       capacity<(size_t)r->w*r->h*4) return VV_SM_INVALID;
    vv_photo_path paths[5];
    int drawn=0;
    for(int t=0;t<5;t++) {
        enum vv_sm_status s=vv_palm_angle_trace(r,t,&paths[t]);
        if(s==VV_SM_INVALID) return s;
        if(s==VV_SM_OK) drawn++;
    }
    vv_photo_paint_paths(paths,r->w,r->h,rgba);
    return drawn?VV_SM_OK:VV_SM_NO_REFERENCE;
}
#endif
