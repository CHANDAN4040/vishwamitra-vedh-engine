#ifndef VV_PALM_SYMBOL_H
#define VV_PALM_SYMBOL_H
#include <stddef.h>
#include <stdint.h>

/* Local 1-nearest-neighbour classifier for centred, thin crease masks.
 * Labels describe shapes only. Keep exemplars private and caller-owned. */
enum vv_symbol { VV_SYM_REVIEW, VV_SYM_LINE, VV_SYM_FORK, VV_SYM_CROSS, VV_SYM_STAR };
typedef struct {
    uint8_t patch[17*17];
    unsigned group; /* nonzero anonymous hand ID shared by all variants */
    enum vv_symbol label;
} vv_symbol_example;

/* Read a 17x17 window of vv_pv_detect output. Any nonzero byte is ink. */
static inline int vv_symbol_crop(const uint8_t *mask, size_t bytes,
        size_t w, size_t h, size_t x, size_t y, uint8_t out[289]) {
    if (!mask || !out || w<17 || h<17 || h>bytes/w ||
        x<8 || y<8 || x>=w-8 || y>=h-8) return 0;
    for (size_t j=0;j<17;j++)
        for (size_t i=0;i<17;i++)
            out[j*17+i]=mask[(y-8+j)*w+(x-8+i)]!=0;
    return 1;
}

/* Dice similarity in thousandths, maximized over quarter turns. */
static inline int vv_symbol_score(const uint8_t a[289], const uint8_t b[289]) {
    int hits[4]={0,0,0,0}, total=0, best=0;
    for (int y=0;y<17;y++) for (int x=0;x<17;x++) {
        int i=y*17+x;
        total+=(a[i]!=0)+(b[i]!=0);
        if (!a[i]) continue;
        hits[0]+=b[i]!=0;
        hits[1]+=b[x*17+16-y]!=0;
        hits[2]+=b[288-i]!=0;
        hits[3]+=b[(16-x)*17+y]!=0;
    }
    for (int k=0;k<4;k++) if (hits[k]>best) best=hits[k];
    return total ? 2000*best/total : 0;
}

/* Pass the held-out hand ID for evaluation. Zero enables inference. */
static inline enum vv_symbol vv_symbol_predict(const vv_symbol_example *train,
        size_t count, const uint8_t patch[289], unsigned held_out) {
    int score[5]={0,0,0,0,0}, best=0, next=0, ink=0, centre=0;
    if (!train || !patch || !count) return VV_SYM_REVIEW;
    for (int i=0;i<289;i++) {
        ink+=patch[i]!=0;
        if (i/17>=7 && i/17<=9 && i%17>=7 && i%17<=9)
            centre+=patch[i]!=0;
    }
    if (!centre || ink<12 || ink>100) return VV_SYM_REVIEW;
    for (size_t i=0;i<count;i++) {
        int k=train[i].label;
        if (!train[i].group || train[i].group==held_out ||
            k<1 || k>4) return VV_SYM_REVIEW;
        int s=vv_symbol_score(patch,train[i].patch);
        if (s>score[k]) score[k]=s;
    }
    for (int k=1;k<=4;k++) {
        if (score[k]>score[best]) { next=best; best=k; }
        else if (score[k]>score[next]) next=k;
    }
    if (score[best]<800 || score[best]-score[next]<100) return VV_SYM_REVIEW;
    return (enum vv_symbol)best;
}

/* Rows are reference labels, columns are predictions (0 = review).
 * Baseline and model must see identical held-out samples. */
typedef struct { size_t model[5][5], baseline[5][5]; } vv_symbol_report;
static inline int vv_symbol_compare(const vv_symbol_example *train, size_t n,
        const vv_symbol_example *test, const enum vv_symbol *baseline,
        size_t m, vv_symbol_report *out) {
    if (!train || !n || !test || !baseline || !m || !out) return 0;
    vv_symbol_report r={{{0}},{{0}}};
    for (size_t j=0;j<m;j++) {
        int truth=test[j].label, old=baseline[j];
        if (!test[j].group || truth<1 || truth>4 || old<0 || old>4) return 0;
        for (size_t i=0;i<n;i++)
            if (!train[i].group || train[i].group==test[j].group ||
                train[i].label<VV_SYM_LINE || train[i].label>VV_SYM_STAR) return 0;
        int predicted=vv_symbol_predict(train,n,test[j].patch,test[j].group);
        r.model[truth][predicted]++;
        r.baseline[truth][old]++;
    }
    *out=r;
    return 1;
}

/* Enumerate thin-mask junctions in raster order. Return total including
 * overflow, SIZE_MAX on invalid input. Review points retain coordinates. */
typedef struct { size_t x,y; enum vv_symbol label; } vv_junction;
static inline size_t vv_symbol_find(const uint8_t *m,size_t bytes,size_t w,size_t h,
        const vv_symbol_example *train,size_t n,unsigned hold,
        vv_junction *out,size_t cap) {
    if (!m || w<17 || h<17 || h>bytes/w || (!out && cap)) return SIZE_MAX;
    size_t count=0;
    for (size_t y=8;y<h-8;y++) for (size_t x=8;x<w-8;x++) {
        const uint8_t *p=m+y*w+x;
        if (!*p && !p[-1] && !p[1]) continue;
        uint8_t ring[24];
        const uint8_t *q=p-3*w-3;
        for (size_t i=0;i<6;i++) {
            ring[i]=q[i];
            ring[6+i]=q[i*w+6];
            ring[12+i]=q[6*w+6-i];
            ring[18+i]=q[(6-i)*w];
        }
        int arms=0;
        for (int i=0;i<24;i++) arms+=!ring[i] && ring[(i+1)%24];
        if (arms<3) continue;
        /* Require a local junction too, avoiding offsets on straight arms. */
        int neighbours=0;
        for (size_t i=0;i<3;i++) for (size_t j=0;j<3;j++)
            neighbours+=(p-w-1)[i*w+j]!=0;
        if (neighbours<3+(*p!=0)) continue;
        if (count<cap) {
            uint8_t patch[289];
            vv_symbol_crop(m,bytes,w,h,x,y,patch);
            out[count].x=x;
            out[count].y=y;
            out[count].label=vv_symbol_predict(train,n,patch,hold);
            if (out[count].label==VV_SYM_LINE) out[count].label=VV_SYM_REVIEW;
        }
        count++;
    }
    return count;
}

/* Eight horizontal positions along a vertical track, in thousandths
 * of aligned palm width. Label 3 is an explicit negative example. */
enum vv_track_label { VV_TRACK_REVIEW, VV_TRACK_FATE, VV_TRACK_SUN, VV_TRACK_OTHER };
typedef struct {
    unsigned group;
    enum vv_track_label label;
    int x[8];
} vv_track_example;

static inline enum vv_track_label vv_track_predict(const vv_track_example *train,
        size_t n,const int x[8],unsigned hold) {
    int dist[4]={8001,8001,8001,8001};
    if (!train || !x) return VV_TRACK_REVIEW;
    for (size_t i=0;i<n;i++) {
        int k=train[i].label,d=0;
        if (!train[i].group || train[i].group==hold || k<1 || k>3)
            return VV_TRACK_REVIEW;
        for (int j=0;j<8;j++) {
            int v=train[i].x[j];
            if (v<0 || v>1000 || x[j]<0 || x[j]>1000) return VV_TRACK_REVIEW;
            d+=v>x[j]?v-x[j]:x[j]-v;
        }
        if (d<dist[k]) dist[k]=d;
    }
    int best=1;
    for (int k=1;k<=3;k++) {
        if (dist[k]==8001) return VV_TRACK_REVIEW;
        if (dist[k]<dist[best]) best=k;
    }
    if (dist[best]>480) return VV_TRACK_REVIEW;
    for (int k=1;k<=3;k++)
        if (k!=best && dist[k]-dist[best]<160) return VV_TRACK_REVIEW;
    return (enum vv_track_label)best;
}

/* Trace from every ink pixel at top to bottom in an upright, thumb-left
 * palm crop. Only unbroken paths with <=1 pixel lateral step qualify. */
typedef struct { size_t x[8]; enum vv_track_label label; } vv_track;
static inline size_t vv_track_find(const uint8_t *m,size_t bytes,size_t w,size_t h,
        size_t top,size_t bottom,const vv_track_example *train,size_t n,
        unsigned hold,vv_track *out,size_t cap) {
    if (!m || w<17 || w>4096 || h>4096 || h>bytes/w || bottom>=h ||
        bottom<=top || bottom-top<7 || (!out && cap)) return SIZE_MAX;
    size_t count=0;
    for (size_t start=0;start<w;start++) {
        if (!m[top*w+start]) continue;
        vv_track t;
        int feature[8],j=0;
        size_t x=start;
        for (size_t y=top;y<=bottom;y++) {
            const uint8_t *row=m+y*w;
            if (!row[x]) {
                int left=x>0 && row[x-1],right=x+1<w && row[x+1];
                if (left==right) break;
                if (left) x--; else x++;
            }
            if (y==top+(bottom-top)*(size_t)j/7) {
                t.x[j]=x;
                feature[j++]=(int)(1000*x/(w-1));
            }
        }
        if (j!=8) continue;
        if (count<cap) {
            t.label=vv_track_predict(train,n,feature,hold);
            out[count]=t;
        }
        count++;
    }
    return count;
}
/* Per-image blind evaluation. One optional reference per target class.
 * Arrays use index 0 for fate and 1 for sun. Errors in palm thousandths. */
typedef struct {
    size_t hit[2], extra[2], missed[2], review, error_sum[2];
} vv_track_stats;
typedef struct { vv_track_stats model, baseline; } vv_track_report;

static inline int vv_track_score_image(const vv_track_example *truth,size_t nt,
        const vv_track *pred,size_t np,size_t w,unsigned tolerance,
        vv_track_stats *out) {
    vv_track_stats s={{0,0},{0,0},{0,0},0,{0,0}};
    if (!out || w<17 || w>4096 || tolerance>1000 || nt>2 ||
        (nt && !truth) || (np && !pred)) return 0;
    for (size_t i=0;i<nt;i++) {
        int k=truth[i].label;
        if (k<1 || k>2 || s.missed[k-1]) return 0;
        s.missed[k-1]=1;
        for (int j=0;j<8;j++)
            if (truth[i].x[j]<0 || truth[i].x[j]>1000) return 0;
    }
    for (size_t i=0;i<np;i++) {
        int k=pred[i].label;
        if (k<0 || k>3) return 0;
        for (int j=0;j<8;j++) if (pred[i].x[j]>=w) return 0;
        if (!k) { s.review++; continue; }
        if (k==3) continue;
        int c=k-1;
        s.extra[c]++;
        for (size_t a=0;a<nt;a++) {
            if ((int)truth[a].label!=k) continue;
            unsigned d=0;
            for (int j=0;j<8;j++) {
                int diff=(int)(1000*pred[i].x[j]/(w-1))-truth[a].x[j];
                d+=(unsigned)(diff<0?-diff:diff);
            }
            if (d<=8*tolerance && (!s.hit[c] || d<s.error_sum[c])) {
                s.hit[c]=1;
                s.missed[c]=0;
                s.error_sum[c]=d;
            }
        }
    }
    for (int i=0;i<2;i++) s.extra[i]-=s.hit[i];
    *out=s;
    return 1;
}

/* Supply all tracks from the same image for each method, including reviews.
 * Empty truth means both lines were explicitly marked absent. */
static inline int vv_track_compare(const vv_track_example *train,size_t n,
        unsigned hold,const vv_track_example *truth,size_t nt,
        const vv_track *model,size_t nm,const vv_track *baseline,size_t nb,
        size_t w,unsigned tolerance,vv_track_report *out) {
    vv_track_report r;
    if (!train || !n || !hold || !out || nt>2 || (nt && !truth)) return 0;
    unsigned classes=0;
    for (size_t i=0;i<n;i++) {
        int k=train[i].label;
        if (!train[i].group || train[i].group==hold || k<1 || k>3) return 0;
        classes|=1u<<k;
        for (int j=0;j<8;j++) if (train[i].x[j]<0 || train[i].x[j]>1000) return 0;
    }
    if (classes!=14) return 0;
    for (size_t i=0;i<nt;i++) if (truth[i].group!=hold) return 0;
    if (!vv_track_score_image(truth,nt,model,nm,w,tolerance,&r.model) ||
        !vv_track_score_image(truth,nt,baseline,nb,w,tolerance,&r.baseline)) return 0;
    *out=r;
    return 1;
}
#endif
