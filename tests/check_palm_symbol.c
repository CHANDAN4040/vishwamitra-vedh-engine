#include "vv_palm_symbol.h"
#include "vv_palm_vision.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static void draw(uint8_t *p,int shape,int length) {
    for (int i=-length;i<=length;i++) {
        p[32*64+32+i]=80;
        if (shape>=3 || (shape==2 && i>0)) p[(32+i)*64+32]=80;
        if (shape==4) p[(32+i)*64+32+i]=80;
    }
}

int main(void) {
    vv_symbol_example train[4];
    uint8_t image[4096],mask[4096],patch[289];
    vv_pv_result result;
    for (int pass=0;pass<2;pass++) for (int k=1;k<=4;k++) {
        memset(image,0,sizeof image);
        for (int y=8;y<56;y++) memset(image+y*64+8,180,48);
        draw(image,k,8-pass);
        CHECK(vv_pv_detect(image,sizeof image,64,64,mask,sizeof mask,&result)==VV_PV_OK);
        CHECK(vv_symbol_crop(mask,sizeof mask,64,64,32,32,patch));
        if (!pass) {
            memcpy(train[k-1].patch,patch,sizeof patch);
            train[k-1].label=(enum vv_symbol)k;
            train[k-1].group=1;
        } else {
            vv_junction hits[32];
            size_t nh=vv_symbol_find(mask,sizeof mask,64,64,train,4,2,hits,32);
            CHECK(nh<=32);
            int found=0;
            for (size_t i=0;i<nh;i++)
                if (hits[i].x==32 && hits[i].y==32 && hits[i].label==(enum vv_symbol)k)
                    found++;
            CHECK(found==(k!=1));
            patch[0]=1;
            CHECK(vv_symbol_predict(train,4,patch,2)==(enum vv_symbol)k);
            CHECK(vv_symbol_predict(train,4,patch,1)==VV_SYM_REVIEW);
        }
    }
    CHECK(!vv_symbol_crop(mask,4095,64,64,32,32,patch));
    CHECK(!vv_symbol_crop(mask,4096,64,64,7,32,patch));
    CHECK(!vv_symbol_crop(mask,4096,64,64,(size_t)-1,32,patch));
    for (int i=0;i<289;i++) patch[i]=train[1].patch[(i%17)*17+16-i/17];
    CHECK(vv_symbol_predict(train,4,patch,0)==VV_SYM_FORK);
    vv_symbol_example sample=train[1];
    vv_symbol_report report;
    enum vv_symbol baseline=VV_SYM_REVIEW;
    CHECK(!vv_symbol_compare(train,4,&sample,&baseline,1,&report));
    sample.group=2;
    memcpy(sample.patch,patch,sizeof patch);
    CHECK(vv_symbol_compare(train,4,&sample,&baseline,1,&report));
    CHECK(report.model[2][2]==1 && report.baseline[2][0]==1);
    train[0]=train[1];
    train[0].label=VV_SYM_LINE;
    CHECK(vv_symbol_predict(train,4,patch,2)==VV_SYM_REVIEW);
    memset(patch,0,sizeof patch);
    CHECK(vv_symbol_predict(train,4,patch,2)==VV_SYM_REVIEW);
    memset(patch,255,sizeof patch);
    CHECK(vv_symbol_predict(train,4,patch,2)==VV_SYM_REVIEW);
    vv_track_example refs[3];
    vv_track paths[2];
    memset(mask,0,sizeof mask);
    for (int i=0;i<3;i++) {
        refs[i].group=1;
        refs[i].label=(enum vv_track_label)(i+1);
        for (int j=0;j<8;j++) refs[i].x[j]=450+i*200;
    }
    for (int y=10;y<=50;y++) {
        mask[y*64+29]=1;
        mask[y*64+40+(y-10)/20]=1;
    }
    CHECK(vv_track_find(mask,sizeof mask,64,64,10,50,refs,3,2,paths,2)==2);
    CHECK(paths[0].label==VV_TRACK_FATE && paths[1].label==VV_TRACK_SUN);
    vv_track_example truth[2]={refs[0],refs[1]};
    truth[0].group=truth[1].group=2;
    vv_track_report report2;
    vv_track candidates[4]={paths[0],paths[1],paths[0],paths[1]};
    candidates[3].label=VV_TRACK_REVIEW;
    CHECK(vv_track_compare(refs,3,2,truth,2,candidates,4,NULL,0,64,25,&report2));
    CHECK(report2.model.hit[0]==1 && report2.model.hit[1]==1);
    CHECK(report2.model.extra[0]==1 && report2.model.review==1);
    CHECK(report2.model.error_sum[0]==80 && report2.baseline.missed[1]==1);
    CHECK(!vv_track_compare(refs,3,1,NULL,0,NULL,0,NULL,0,64,25,&report2));
    CHECK(vv_track_compare(refs,3,2,NULL,0,paths,2,NULL,0,64,25,&report2));
    CHECK(report2.model.extra[1]==1 && !report2.model.hit[1]);
    CHECK(vv_track_compare(refs,3,2,truth,2,paths,2,NULL,0,64,0,&report2));
    CHECK(report2.model.missed[0]==1 && report2.model.extra[0]==1);
    CHECK(paths[1].x[7]==42);
    CHECK(vv_track_find(mask,sizeof mask,64,64,10,50,refs,3,1,paths,1)==2);
    CHECK(paths[0].label==VV_TRACK_REVIEW);
    CHECK(vv_track_find(mask,4095,64,64,10,50,refs,3,2,paths,2)==SIZE_MAX);
    mask[30*64+29]=0;
    CHECK(vv_track_find(mask,sizeof mask,64,64,10,50,refs,3,2,NULL,0)==1);
    puts("Synthetic palm symbol checks passed");
    return 0;
}
