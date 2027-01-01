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
#endif
