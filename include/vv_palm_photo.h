/* Experimental offline RGB candidate extraction. See docs/PALM_PHOTO.md. */
#ifndef VV_PALM_PHOTO_H
#define VV_PALM_PHOTO_H
#include "vv_palm_review.h"

typedef struct {
    /* Coordinates on the 192-pixel long-edge grid. turn counts CCW quarter turns. */
    int x,y,radius,turn;
    vv_pm_candidates lines;
    /* Percent of supported samples, not probability. Indexed by VV_PM_LIFE..SUN. */
    int support[5],mid[5],slope[5],curve[5];
} vv_photo_result;

typedef struct {
    int fg[192*192], dist[192*192], crop[128*128];
} vv_photo_work;

static inline int vv_photo_min(int a,int b) { return a<b?a:b; }

/* A vertical track must be a local valley at two widths. Integrate
 * adjacent rows to retain weak, continuous creases across small gaps. */
static inline int vv_photo_vertical(const int *p) {
    int best=0;
    for(int offset=-1;offset<=1;offset++) {
        const int *q=p+offset;
        int narrow=0,wide=0;
        for(int row=-1;row<=1;row++) {
            const int *r=q+128*row;
            if(*r<32) continue;
            narrow+=vv_photo_min(r[-2],r[2])-*r;
            wide+=vv_photo_min(r[-4],r[4])-*r;
        }
        int strength=vv_photo_min(narrow,wide)/3;
        if(strength>best) best=strength;
    }
    return best;
}

static inline int vv_photo_arc(int mid,int slope,int curve,int k,int span) {
    int z=2*k-span;
    return mid+(slope*z*span+curve*z*z)/(span*span);
}

/* Address an upright pixel without rotating or copying the input. */
static inline int vv_photo_index(int a,int b,int stride,int w,int h,int turn) {
    switch(turn) {
    case 1: return a*stride+h-1-b;
    case 2: return (h-1-b)*stride+w-1-a;
    case 3: return (w-1-a)*stride+b;
    default: return b*stride+a;
    }
}

/* First pass estimates orientation symmetrically. Second pass reproduces
 * the original upright sampling and tie order for every input rotation. */
static inline enum vv_pv_status vv_photo_locate(const uint8_t *rgb,int w,int h,
        int nx,int ny,int gain,int orient,int input_turn,vv_photo_work *ws,vv_photo_result *out) {
    int *d=ws->dist;
    int cx=0,cy=0;
    int stride=(input_turn%2)?h:w;
    memset(d,0,sizeof ws->dist);
    for (int y=0;y<ny;y++) for (int x=0;x<nx;x++) {
        int r=0,b=0,v=0;
        /* Mirror the sampling lattice around each image axis. At an
         * exact pixel boundary split the weight between both neighbours. */
        for (int j=0;j<3;j++) for (int k=0;k<3;k++) {
            int u=(6*x+2*k+1)*w,t=(6*y+2*j+1)*h;
            int x0=(u-1)/(6*nx),x1=u/(6*nx);
            int y0=(t-1)/(6*ny),y1=t/(6*ny);
            for(int l=orient?0:3;l<4;l++) {
                int a=(l&1)?x1:x0,row=(l&2)?y1:y0;
                const uint8_t *p=rgb+3*vv_photo_index(a,row,stride,w,h,input_turn);
                r+=p[0]; v+=p[1]; b+=p[2];
            }
        }
        int i=y*192+x;
        if(!orient) {r*=4;v*=4;b*=4;}
        r=(r*gain+128)/256;
        v=(v*gain+128)/256;
        b=(b*gain+128)/256;
        int intensity=(r+2*v+b)/144;
        if (x && y && x<nx-1 && y<ny-1 && r>v+144 && r>b+216 &&
            v>b-360 && intensity>36 && r-v<3600)
            d[i]=1;
    }
    memcpy(ws->fg,d,sizeof ws->dist);
    if(orient) memset(d,0,sizeof ws->dist);
    for (int y=2;y<ny-2;y++) for(int x=2;x<nx-2;x++) {
        int i=y*192+x,sum=0;
        for(int j=-2;j<=2;j++) for(int k=-2;k<=2;k++) sum+=ws->fg[i+192*j+k];
        d[i]=sum>=12?1+vv_photo_min(d[i-1],d[i-192]):0;
    }
    int best=0,sumx=0,sumy=0,count_max=0;
    for (int y=ny-2;y>0;y--) for (int x=nx-2;x>0;x--) {
        int i=y*192+x;
        d[i]=vv_photo_min(d[i],1+vv_photo_min(d[i+1],d[i+192]));
        if (d[i]>best) {best=d[i];cx=x;cy=y;sumx=sumy=count_max=0;}
        if (d[i]==best) {sumx+=x;sumy+=y;count_max++;}
    }
    if (best<12 || !count_max) return VV_PV_RETAKE;
    if(!orient) {
        out->x=cx;out->y=cy;out->radius=best;
        return VV_PV_OK;
    }
    /* Round toward the positive axes of each candidate upright frame. */
    int xlo=sumx/count_max,xhi=(sumx+count_max-1)/count_max;
    int ylo=sumy/count_max,yhi=(sumy+count_max-1)/count_max;
    int high=0,second=0;
    for(int turn=0;turn<4;turn++){
        int dx=(turn==1)-(turn==3),dy=(turn==2)-(turn==0),score=0;
        for(int z=best*13/10;z<best*26/10;z++){
            int prev=0,runs=0,count=0;
            for(int u=-best;u<=best;u++){
                int x=((dx<0 || dy<0)?xhi:xlo)+dx*z-dy*u;
                int y=((dy<0 || dx>0)?yhi:ylo)+dy*z+dx*u;
                int on=x>=0 && y>=0 && x<nx && y<ny && d[y*192+x]>1;
                count+=on; runs+=on && !prev; prev=on;
            }
            score+=count+(runs>1?2*best:0);
        }
        if(score>high){second=high;high=score;out->turn=turn;}
        else if(score>second) second=score;
    }
    if (high<best*best/2 || high-second<best) return VV_PV_RETAKE;
    return VV_PV_OK;
}

/* All crop offsets are in the upright grid, before thumb mirroring. */
static inline enum vv_pv_status vv_photo_fit(const uint8_t *rgb,int w,int cw,int ch,
        int nx,int ny,int thumb_left,int gain,int gx,int gy,
        vv_photo_work *ws,vv_photo_result *out) {
    int best=out->radius,turn=out->turn,swap=turn%2,scale=cw>ch?cw:ch;
    int centre=vv_photo_index(gx,gy,nx,swap?ny:nx,swap?nx:ny,turn);
    out->x=centre%nx;out->y=centre/nx;
    for (int y=0;y<128;y++) for(int x=0;x<128;x++) {
        int u=(x-64)*(thumb_left?1:-1),v=y-64;
        int sx=gx*112+56+u*best*2,sy=gy*112+56+v*best*2;
        int sum=0;
        for(int j=-1;j<=1;j++) for(int k=-1;k<=1;k++) {
            int px=sx+k*best/2,py=sy+j*best/2;
            if(px<0 || py<0) continue;
            int a=px*scale/(112*192),b=py*scale/(112*192);
            if(a<cw && b<ch) {
                const uint8_t *p=rgb+3*vv_photo_index(a,b,w,cw,ch,turn);
                sum+=p[0]+2*p[1]+p[2];
            }
        }
        ws->crop[y*128+x]=vv_photo_min(255,(sum*gain)/(36*256));
    }
    int rough=0;
    for(int y=26;y<102;y++) for(int x=26;x<102;x++) {
        int i=128*y+x,delta=ws->crop[i]-ws->crop[i-1];
        rough+=(delta>14 || delta< -14);
    }
    if(rough>1100) return VV_PV_RETAKE;
    /* Search short parabolic arcs. Local valleys must be darker on
     * both sides, with support distributed across the path. */
    for (int pass=0;pass<5;pass++) {
        int t=pass==1?2:pass==2?1:pass;
        int horizontal=t==1 || t==2;
        int start=t==2?51:t==1?27:t==0?39:37;
        int span=t==2?52:t==1?49:t==0?50:43;
        int low=t==2?10:t==1?14:t==0?32:t==3?52:77;
        int upper=t==2?48:t==1?74:t==0?84:t==3?74:96;
        int strongest=0, best_overlap=0, scores[128]={0};
        for(int mid=low;mid<=upper;mid++)
        for(int slope=t==0?4:horizontal?-3:-6;slope<=(horizontal?29:t==0?22:6);slope+=2)
        for(int curve=t==0?-14:horizontal?-6:-4;curve<=(t==0?-2:horizontal?6:4);curve+=4) {
            if (t==1 && (out->lines.suggested&4u) &&
                mid+slope/2 < out->mid[2]-out->slope[2]/2+7) continue;
            int hits=0,parts=0,total=0,overlap=0;
            for(int k=0;k<span;k++) {
                int a=start+k,b=vv_photo_arc(mid,slope,curve,k,span);
                if(t>=3 && (out->lines.suggested&1u) && a>=39) {
                    int life=vv_photo_arc(out->mid[0],out->slope[0],out->curve[0],a-39,50);
                    if(b>=life-3 && b<=life+3) overlap++;
                }
                if(b<6 || b>121) continue;
                int idx=horizontal?b*128+a:a*128+b,step=horizontal?128:1;
                int contrast=t>=3?vv_photo_vertical(ws->crop+idx):0;
                if(t<3) for(int off=-1;off<=1;off++) {
                    int *p=ws->crop+idx+off*step;
                    int val=vv_photo_min(p[-3*step]+p[-4*step],p[3*step]+p[4*step])/2-*p;
                    if(t==0) {
                        int wider=vv_photo_min(p[-4]+p[-5],p[4]+p[5])/2-*p;
                        if(wider>val) val=wider;
                    }
                    if(*p>=32 && val>contrast) contrast=val;
                }
                if(contrast>=(t>=3?6:8)) {
                    hits++; parts|=1<<(k*4/span);
                    total+=vv_photo_min(contrast,24);
                }
            }
            if(parts!=15 || hits*100<span*60 || (overlap>span/2 &&
               (curve!=0 || out->curve[0]<=-6 || out->slope[0]>=10 || (hits<span && hits*100/span<out->support[0]+10)))) continue;
            if(t>=3) {
                if(hits*100<span*78) continue;
                if(total>scores[mid]) scores[mid]=total;
            }
            if(total>strongest) {
                strongest=total; best_overlap=overlap;
                out->mid[t]=mid; out->slope[t]=slope; out->curve[t]=curve;
                out->support[t]=hits*100/span;
            }
        }
        if(t>=3 && strongest) {
            /* A sustained straight valley can displace a weak life arc. */
            if(best_overlap>span/2) out->lines.suggested&=~1u;
            for(int m=low;m<=upper;m++)
                if((m<out->mid[t]-6 || m>out->mid[t]+6) && scores[m]*5>=strongest*4)
                    out->lines.ambiguous|=1u<<t;
            if(out->lines.ambiguous&(1u<<t)) continue;
        }
        if(out->support[t]>=(t>=3?78:60)) out->lines.suggested|=1u<<t;
    }
    return out->lines.suggested?VV_PV_OK:VV_PV_RETAKE;
}

/* RGB8. Downsample without stretching and find the widest warm foreground
 * region. This prerequisite deliberately rejects unsupported lighting. */
static inline enum vv_pv_status vv_photo_scan(const uint8_t *rgb,size_t bytes,
        int w,int h,int thumb_left,vv_photo_work *ws,vv_photo_result *out) {
    const vv_photo_result empty={0,0,0,0,{0,0,0},{0},{0},{0},{0}};
    if (!out) return VV_PV_INVALID;
    *out=empty;
    if (!rgb || !ws || w<96 || h<96 || w>8192 || h>8192 ||
        bytes<(size_t)w*h*3 || thumb_left<0 || thumb_left>1) return VV_PV_INVALID;
    int scale=w>h?w:h, nx=w*192/scale, ny=h*192/scale;
    if(nx<3 || ny<3) return VV_PV_RETAKE;
    /* A rotation-invariant green-channel percentile estimates exposure.
     * Limit gain and preserve the original midrange. Never modify RGB. */
    int hist[256]={0};
    for(int i=1;i<w*h*3;i+=3) hist[rgb[i]]++;
    int level=0,goal=(w*h*9+9)/10;
    while(level<255 && (goal-=hist[level])>0) level++;
    if(level<32) return VV_PV_RETAKE;
    int gain=256;
    if(level<136 || level>225)
        gain=level>225?192:256+6*vv_photo_min(16,136-level);
    if(vv_photo_locate(rgb,w,h,nx,ny,gain,1,0,ws,out)!=VV_PV_OK) return VV_PV_RETAKE;
    int turn=out->turn,swap=turn%2;
    int cw=swap?h:w,ch=swap?w:h;
    if(vv_photo_locate(rgb,cw,ch,swap?ny:nx,swap?nx:ny,gain,0,turn,ws,out)!=VV_PV_OK)
        return VV_PV_RETAKE;
    vv_photo_result origin=*out;
    int gx=origin.x,gy=origin.y,best=origin.radius;
    enum vv_pv_status status=vv_photo_fit(rgb,w,cw,ch,nx,ny,thumb_left,gain,gx,gy,ws,out);
    const unsigned transverse=1u<<VV_PM_HEART;
    const unsigned primary=transverse|(1u<<VV_PM_HEAD)|(1u<<VV_PM_LIFE);
    unsigned initial=out->lines.suggested;
    if(status!=VV_PV_OK || !(initial&transverse) || initial==primary ||
       out->lines.ambiguous || (initial&~primary)) return status;

    /* The widest foreground can drift toward the wrist. Test nearby
     * centres only inside the same broad foreground region. */

    static const int offsets[][2]={
        {-1,0},{1,0},{0,-1},{0,1},{0,-2},{0,-4},{0,-6},{0,2},
        {-2,0},{2,0},{-2,-2},{2,-2}
    };
    int score=0;
    int upper_y=out->mid[2];
    memcpy(ws->fg,ws->crop,sizeof ws->crop);
    for(size_t i=0;i<sizeof offsets/sizeof offsets[0];i++) {
        int y=gy+offsets[i][1]*best/16;
        int x=gx+offsets[i][0]*best/16;
        if(x<0 || x>=(swap?ny:nx)) continue;
        if(y<0 || y>=(swap?nx:ny) || ws->dist[y*192+x]*3<best*2) continue;
        vv_photo_result alt=origin;
        if(vv_photo_fit(rgb,w,cw,ch,nx,ny,thumb_left,gain,x,y,ws,&alt)!=VV_PV_OK) continue;
        if((alt.lines.suggested&initial)!=initial || alt.lines.ambiguous ||
           (alt.lines.suggested&~primary) || alt.lines.suggested==initial) continue;
        /* Compare the same point on the upper transverse path in the
         * original frame. Reject unrelated traces found by moving the crop. */
        int shift=(x-gx)*56/best*(thumb_left?1:-1);
        int delta=vv_photo_arc(alt.mid[2],alt.slope[2],alt.curve[2],26-shift,52)
                  +(y-gy)*56/best-upper_y;
        if(delta>9 || delta< -9) continue;
        if(alt.lines.suggested&(1u<<VV_PM_HEAD)) {
            int separate=0;
            for(int u=53;u<=73;u+=10) {
                int head=vv_photo_arc(alt.mid[1],alt.slope[1],alt.curve[1],u-27,49);
                int heart=vv_photo_arc(alt.mid[2],alt.slope[2],alt.curve[2],u-51,52);
                separate+=head>=heart+5;
            }
            if(separate<2) continue;
        }
        int quality=alt.support[0]+alt.support[1]+alt.support[2];
        if(quality>score) {
            score=quality;
            *out=alt;
            memcpy(ws->fg,ws->crop,sizeof ws->crop);
            if(alt.lines.suggested==primary) break;
        }
    }
    memcpy(ws->crop,ws->fg,sizeof ws->crop);
    return status;
}

/* Candidate paths in original pixel coordinates. A gap starts a new
 * segment. No source image or additional allocation is needed. */
typedef struct { int x,y,move; } vv_photo_point;
typedef struct {
    int count;
    unsigned rgb;
    vv_photo_point points[52];
} vv_photo_path;

static inline enum vv_sm_status vv_photo_trace(const vv_photo_result *r,
        int w,int h,int thumb_left,int t,vv_photo_path *path) {
    static const unsigned colors[5]={0xe63946u,0x0077d6u,0xffb000u,0x009879u,0x913adcu};
    static const int starts[5]={39,27,51,37,37}, spans[5]={50,49,52,43,43};
    if(!path) return VV_SM_INVALID;
    memset(path,0,sizeof *path);
    if(!r || w<96 || h<96 || w>8192 || h>8192 || thumb_left<0 || thumb_left>1 ||
       t<0 || t>4 || r->turn<0 || r->turn>3) return VV_SM_INVALID;
    if(r->lines.ambiguous&(1u<<t)) return VV_SM_CONFLICT;
    if(!(r->lines.suggested&(1u<<t))) return VV_SM_NO_REFERENCE;
    int scale=w>h?w:h,nx=w*192/scale,ny=h*192/scale;
    if(r->x<0 || r->x>=nx || r->y<0 || r->y>=ny || r->radius<12 || r->radius>96 ||
       r->mid[t]<0 || r->mid[t]>127 || r->slope[t]<-32 || r->slope[t]>32 ||
       r->curve[t]<-16 || r->curve[t]>16) return VV_SM_INVALID;
    int swap=r->turn%2,cw=swap?h:w,ch=swap?w:h;
    int cols=swap?ny:nx;
    int center=vv_photo_index(r->x,r->y,cols,nx,ny,(4-r->turn)%4);
    int horizontal=t==VV_PM_HEAD || t==VV_PM_HEART,move=1;
    for(int k=0;k<spans[t];k++) {
        int u=starts[t]+k,v=vv_photo_arc(r->mid[t],r->slope[t],r->curve[t],k,spans[t]);
        if(v<6 || v>121) {move=1;continue;}
        int dx=((horizontal?u:v)-64)*(thumb_left?1:-1);
        int dy=(horizontal?v:u)-64;
        int sx=(center%cols)*112+56+dx*r->radius*2;
        int sy=(center/cols)*112+56+dy*r->radius*2;
        if(sx<0 || sy<0) {move=1;continue;}
        int a=sx*scale/(112*192),b=sy*scale/(112*192);
        if(a>=cw || b>=ch) {move=1;continue;}
        int idx=vv_photo_index(a,b,w,cw,ch,r->turn);
        vv_photo_point *pt=&path->points[path->count++];
        pt->x=idx%w; pt->y=idx/w; pt->move=move;
        move=0;
    }
    if(!path->count) return VV_SM_NO_REFERENCE;
    path->rgb=colors[t];
    return VV_SM_OK;
}

/* Internal rasterizer for bounded paths produced by the trace APIs. */
static inline void vv_photo_paint_paths(const vv_photo_path paths[5],
        int w,int h,uint8_t *rgba) {
    memset(rgba,0,(size_t)w*h*4);
    for(int t=0;t<5;t++) for(int i=0;i<paths[t].count;i++) {
        vv_photo_point b=paths[t].points[i],a=b.move?b:paths[t].points[i-1];
        int dx=b.x-a.x,dy=b.y-a.y;
        int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy,steps=ax>ay?ax:ay;
        for(int j=0;j<=steps;j++) {
            int x=a.x+(steps?dx*j/steps:0),y=a.y+(steps?dy*j/steps:0);
            uint8_t *p=rgba+4*((size_t)y*w+x);
            p[0]=(uint8_t)(paths[t].rgb>>16);
            p[1]=(uint8_t)(paths[t].rgb>>8);
            p[2]=(uint8_t)paths[t].rgb;
            p[3]=255;
        }
    }
}

/* Write a separate, tightly packed transparent RGBA8 overlay. The caller
 * supplies a non-overlapping buffer. Later topic IDs win at intersections. */
static inline enum vv_sm_status vv_photo_overlay(const vv_photo_result *r,
        int w,int h,int thumb_left,uint8_t *rgba,size_t capacity) {
    if(!r || !rgba || w<96 || h<96 || w>8192 || h>8192 ||
       capacity<(size_t)w*h*4) return VV_SM_INVALID;
    vv_photo_path paths[5];
    int drawn=0;
    for(int t=0;t<5;t++) {
        enum vv_sm_status s=vv_photo_trace(r,w,h,thumb_left,t,&paths[t]);
        if(s==VV_SM_INVALID) return s;
        if(s==VV_SM_OK) drawn++;
    }
    vv_photo_paint_paths(paths,w,h,rgba);
    return drawn?VV_SM_OK:VV_SM_NO_REFERENCE;
}

/* Optional quality gate. Diagnostics are heuristics, not probabilities. */
enum vv_photo_flag {
    VV_PHOTO_DARK=1, VV_PHOTO_BRIGHT=2, VV_PHOTO_LOW_DETAIL=4,
    VV_PHOTO_BLUR=8, VV_PHOTO_NOISY=16, VV_PHOTO_FRAME=32,
    VV_PHOTO_NO_MATCH=64
};
typedef struct {
    unsigned flags;
    int palm_region, p10, p90, sharp_pixels;
} vv_photo_quality;

static inline enum vv_pv_status vv_photo_scan_checked(const uint8_t *rgb,size_t bytes,
        int w,int h,int thumb_left,vv_photo_work *ws,vv_photo_result *out,
        vv_photo_quality *quality) {
    if(!quality) return VV_PV_INVALID;
    memset(quality,0,sizeof *quality);
    enum vv_pv_status status=vv_photo_scan(rgb,bytes,w,h,thumb_left,ws,out);
    if(status==VV_PV_INVALID) return status;

    /* Measure unadjusted luminance in the central palm square. Fall back
     * to the middle half of the frame when localization was unsuccessful. */
    int scale=w>h?w:h;
    int x0=w/4,y0=h/4,x1=w-x0,y1=h-y0;
    if(out->radius>=12) {
        quality->palm_region=1;
        int r=out->radius/2;
        x0=(out->x-r)*scale/192;
        y0=(out->y-r)*scale/192;
        x1=(out->x+r+1)*scale/192;
        y1=(out->y+r+1)*scale/192;
        if(x0<0) x0=0;
        if(y0<0) y0=0;
        if(x1>w) x1=w;
        if(y1>h) y1=h;
    } else quality->flags|=VV_PHOTO_FRAME;
    int hist[256]={0};
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) {
        const uint8_t *p=rgb+3*(y*w+x);
        hist[(p[0]+2*p[1]+p[2])/4]++;
    }
    int n=(x1-x0)*(y1-y0),total=0;
    for(int k=0;k<256;k++) {
        total+=hist[k];
        if(total*10<n) quality->p10=k+1;
        if(total*10<9*n) quality->p90=k+1;
    }
    if(quality->p90<48) quality->flags|=VV_PHOTO_DARK;
    if(quality->p10>222 || (hist[252]+hist[253]+hist[254]+hist[255])*5>=n)
        quality->flags|=VV_PHOTO_BRIGHT;

    if(quality->palm_region) {
        int rough=0,edges=0;
        for(int y=28;y<100;y++) for(int x=28;x<100;x++) {
            const int *p=ws->crop+y*128+x;
            int lap=4*p[0]-p[-1]-p[1]-p[-128]-p[128];
            int dx=p[2]-p[-2],dy=p[256]-p[-256];
            int gradient=(dx<0?-dx:dx)+(dy<0?-dy:dy);
            if(lap<0) lap=-lap;
            if(gradient>=12) edges++;
            if(lap>=18) quality->sharp_pixels++;
            if(lap>=65) rough++;
        }
        if(rough>800) quality->flags|=VV_PHOTO_NOISY;
        if(edges<36) quality->flags|=VV_PHOTO_LOW_DETAIL;
        else if(quality->sharp_pixels<24) quality->flags|=VV_PHOTO_BLUR;
    }
    if(status==VV_PV_RETAKE && !quality->flags) quality->flags=VV_PHOTO_NO_MATCH;
    if(quality->flags) {
        memset(out,0,sizeof *out);
        return VV_PV_RETAKE;
    }
    return VV_PV_OK;
}
#endif
