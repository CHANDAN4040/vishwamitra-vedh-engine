#include "vv_palm_review.h"
#include <stdio.h>
#define CHECK(x) do {if (!(x)) {fprintf(stderr,"line %d\n",__LINE__);return 1;}} while(0)
int main(void) {
    const int pairs[][4]={{1,0,1,16},{1,0,2,19},{3,0,0,50},{4,3,0,63},
                            {4,1,0,63},{4,2,0,63},{4,10,0,63}};
    vv_pm_observation a={0,1,3,"palm"},b=a;
    vv_pm_reading r;
    for (int l=0;l<3;++l) {
        for (int i=0;i<VV_PM_COUNT;++i) CHECK(vv_pm_note(i,l) && *vv_pm_note(i,l));
        for (int i=0;i<7;++i) {
            a.topic=pairs[i][0]; b.topic=pairs[i][1];
            CHECK(vv_pm_read_pair(&a,&b,pairs[i][2],l,&r)==VV_SM_OK);
            CHECK(r.chapter && *r.note && r.page==pairs[i][3]);
            CHECK(vv_pm_read_pair(&b,&a,pairs[i][2],l,&r)==VV_SM_NO_REFERENCE && !r.note);
            b.side=2;
            CHECK(vv_pm_read_pair(&a,&b,pairs[i][2],l,&r)==VV_SM_MIXED_HANDS);
            b.side=1; b.state=VV_PM_HIDDEN;
            CHECK(vv_pm_read_pair(&a,&b,pairs[i][2],l,&r)==VV_SM_MISSING);
            b.state=VV_PM_ABSENT;
            CHECK(vv_pm_read_pair(&a,&b,pairs[i][2],l,&r)==VV_SM_CONFLICT);
            b.state=VV_PM_PRESENT;
        }
    }
    CHECK(!vv_pm_note(-1,0) && !vv_pm_note(VV_PM_COUNT,0) && !vv_pm_note(0,3));
    static uint8_t image[128*128], mask[128*128];
    static uint32_t queue[128*128];
    vv_pv_result box;
    vv_pm_candidates c;
    for (int flip=0;flip<2;++flip) for (int light=100;light<=200;light+=50)
    for (int shift=-3;shift<=3;shift+=3) {
        for (int y=0;y<128;++y) for (int x=0;x<128;++x) {
            int u=(flip?127-x:x)-shift, v=y-shift;
            int inside=x>=12 && x<=115 && y>=12 && y<=115;
            int mark=(u>=35 && u<=94 && (v==35 || v==58)) ||
                     (v>=66 && v<=101 && (u==63 || u==85 || u==29+(v-83)*(v-83)/36));
            image[y*128+x]=(uint8_t)(inside ? light-40*mark : 20);
        }
        CHECK(vv_pv_detect(image,sizeof image,128,128,mask,sizeof mask,&box)==VV_PV_OK);
        CHECK(vv_pm_suggest(mask,sizeof mask,128,128,&box,!flip,queue,1,&c)==VV_PV_INVALID);
        CHECK(vv_pm_suggest(mask,sizeof mask,128,128,&box,!flip,queue,sizeof mask,&c)==VV_PV_OK);
        CHECK(c.suggested==31 && !c.ambiguous && !c.unclassified);
        for (int t=0;t<5;++t) {
            CHECK(vv_pm_confirm(&c,t,flip+1,0,&a)==VV_SM_MISSING && !a.location);
            CHECK(vv_pm_confirm(&c,t,flip+1,1,&a)==VV_SM_OK && a.topic==t && a.side==flip+1);
        }
    }
    for (int x=30;x<90;++x) mask[30*128+x]=mask[37*128+x]=255;
    CHECK(vv_pm_suggest(mask,sizeof mask,128,128,&box,1,queue,sizeof mask,&c)==VV_PV_RETAKE);
    CHECK(vv_pm_confirm(&c,VV_PM_HEART,1,1,&a)==VV_SM_CONFLICT);
    for (int x=30;x<90;++x) mask[45*128+x]=mask[x*128+60]=255;
    CHECK(vv_pm_suggest(mask,sizeof mask,128,128,&box,1,queue,sizeof mask,&c)==VV_PV_RETAKE);
    CHECK(c.unclassified==1);
    const char *keys[]={"forehead","temple","throat","arm","leg","back","palm"};
    for (int l=0;l<3;++l) for (int i=0;i<7;++i) {
        const char *site;
        vv_pm_observation o={VV_PM_BIRTHMARK,0,VV_PM_PRESENT,keys[i]};
        CHECK(vv_pm_site(&o,l,&site)==VV_SM_OK && *site);
        o.topic=VV_PM_MOLE;
        CHECK(vv_pm_site(&o,l,&site)==(i<3?VV_SM_OK:VV_SM_NO_REFERENCE));
        o.state=VV_PM_HIDDEN;
        CHECK(vv_pm_site(&o,l,&site)==VV_SM_MISSING && !site);
    }
    for (int t=0;t<5;++t) {
        for (int k=0;k<36;++k) {
            int x=t==0?28+(k-18)*(k-18)/40:t==3?64:t==4?82:40+k;
            int y=t==1?61:t==2?38:64+k;
            mask[y*128+x]=255;
        }
        CHECK(vv_pm_suggest(mask,sizeof mask,128,128,&box,1,queue,sizeof mask,&c)==VV_PV_OK);
        CHECK(c.suggested==(1u<<t));
    }
    return 0;
}
