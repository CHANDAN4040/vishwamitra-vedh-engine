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
    int *d=ws->dist;
    memset(d,0,sizeof ws->dist);
    for (int y=0;y<ny;y++) for (int x=0;x<nx;x++) {
        int r=0,b=0,v=0;
        for (int j=0;j<3;j++) for (int k=0;k<3;k++) {
            int u=(6*x+2*k+1)*w/(6*nx),t=(6*y+2*j+1)*h/(6*ny);
            const uint8_t *p=rgb+3*(t*w+u);
            r+=p[0]; v+=p[1]; b+=p[2];
        }
        int i=y*192+x;
        int intensity=(r+2*v+b)/36;
        if (x && y && x<nx-1 && y<ny-1 && r>v+36 && r>b+54 &&
            v>b-90 && intensity>36 && r-v<900)
            d[i]=1;
    }
    memcpy(ws->fg,d,sizeof ws->dist);
    for (int y=2;y<ny-2;y++) for(int x=2;x<nx-2;x++) {
        int i=y*192+x,sum=0;
        for(int j=-2;j<=2;j++) for(int k=-2;k<=2;k++) sum+=ws->fg[i+192*j+k];
        d[i]=sum>=12?1+vv_photo_min(d[i-1],d[i-192]):0;
    }
    int best=0,cx=0,cy=0;
    for (int y=ny-2;y>0;y--) for (int x=nx-2;x>0;x--) {
        int i=y*192+x;
        d[i]=vv_photo_min(d[i],1+vv_photo_min(d[i+1],d[i+192]));
        if (d[i]>best) {best=d[i];cx=x;cy=y;}
    }
    out->x=cx;out->y=cy;out->radius=best;
    if (best<12) return VV_PV_RETAKE;
    int high=0,second=0;
    for(int turn=0;turn<4;turn++){
        int dx=(turn==1)-(turn==3),dy=(turn==2)-(turn==0),score=0;
        for(int z=best*13/10;z<best*26/10;z++){
            int prev=0,runs=0,count=0;
            for(int u=-best;u<=best;u++){
                int x=cx+dx*z-dy*u,y=cy+dy*z+dx*u;
                int on=x>=0 && y>=0 && x<nx && y<ny && d[y*192+x]>1;
                count+=on; runs+=on && !prev; prev=on;
            }
            score+=count+(runs>1?best:0);
        }
        if(score>high){second=high;high=score;out->turn=turn;}
        else if(score>second) second=score;
    }
    if (high<best*best/2 || high-second<best) return VV_PV_RETAKE;
    int dx=(out->turn==1)-(out->turn==3),dy=(out->turn==2)-(out->turn==0);
    for (int y=0;y<128;y++) for(int x=0;x<128;x++) {
        int u=(x-64)*(thumb_left?1:-1),v=64-y;
        int sx=(cx*112+56+(dx*v-dy*u)*best*2);
        int sy=(cy*112+56+(dy*v+dx*u)*best*2);
        int sum=0;
        for(int j=-1;j<=1;j++) for(int k=-1;k<=1;k++) {
            int xx=(sx+k*best/2)*scale/(112*192), yy=(sy+j*best/2)*scale/(112*192);
            if (xx>=0 && yy>=0 && xx<w && yy<h) {
                const uint8_t *p=rgb+3*(yy*w+xx);
                sum+=p[0]+2*p[1]+p[2];
            }
        }
        ws->crop[y*128+x]=sum/36;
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
                    if(*p>=32 && val>contrast) contrast=val;
                }
                if(contrast>=(t>=3?6:8)) {
                    hits++; parts|=1<<(k*4/span);
                    total+=vv_photo_min(contrast,24);
                }
            }
            if(parts!=15 || hits*2<span || (overlap>span/2 &&
               (curve!=0 || out->curve[0]<=-6 || out->slope[0]>=10 || hits*100<span*out->support[0]))) continue;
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
#endif
