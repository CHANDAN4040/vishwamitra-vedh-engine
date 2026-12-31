#include "vv_palm_vision.h"
#include <stdio.h>
#include <time.h>
#define TEST(x) do { if (!(x)) { fprintf(stderr,"failure at %d\n",__LINE__); return 1; } } while(0)
int main(void) {
    unsigned char pixels[128*128]={0}, mask[128*128];
    vv_pv_result r;
    TEST(vv_pv_detect(pixels,sizeof pixels,128,128,mask,sizeof mask,&r)==VV_PV_RETAKE);
    TEST(vv_pv_detect(pixels,sizeof pixels,128,128,mask,1,&r)==VV_PV_INVALID);
    TEST(vv_pv_detect(pixels,sizeof pixels,128,128,pixels,sizeof pixels,&r)==VV_PV_INVALID);
    for (int hold=0;hold<2;++hold) for(int flip=0;flip<2;++flip)
    for(int light=100;light<=200;light+=50) {
        for(int y=0;y<128;++y) for(int x=0;x<128;++x) {
            int u=flip ? 127-x : x;
            int inside=u>=16 && u<112 && y>=12 && y<116;
            int crease=u>=32 && u<96 && y==(hold ? 48+(u-32)*(u-32)/128 : 40+u/4);
            pixels[y*128+x]=(unsigned char)(inside ? light-crease*35 : 20);
        }
        clock_t start=clock();
        for(int k=0;k<50;++k)
            TEST(vv_pv_detect(pixels,sizeof pixels,128,128,mask,sizeof mask,&r)==VV_PV_OK);
        double ms=1000.0*(clock()-start)/CLOCKS_PER_SEC/50;
        int errors=0;
        for(int y=0;y<128;++y) for(int x=0;x<128;++x) {
            int u=flip ? 127-x : x;
            int expected=u>=32 && u<96 && y==(hold ? 48+(u-32)*(u-32)/128 : 40+u/4);
            errors+=expected!=(mask[y*128+x]!=0);
        }
        printf("hold=%d mirror=%d intensity=%d errors=%d cpu_ms=%.3f\n",hold,flip,light,errors,ms);
        TEST(errors==0 && r.candidates==64 && r.left<=16 && r.right>=111);
    }
    /* Low contrast, diffuse crease, blank surface, dense texture. */
    for (int mode=0;mode<4;++mode) {
        for (int y=0;y<128;++y) for (int x=0;x<128;++x) {
            int d=y>64 ? y-64 : 64-y;
            int v=mode==0 ? 32 : 160;
            if (mode==1 && d<8) v-=24-3*d;
            if (mode==3 && (x+y)%4==0) v-=45;
            pixels[y*128+x]=(unsigned char)(x>=16 && x<112 && y>=12 && y<116 ? v : 20);
        }
        TEST(vv_pv_detect(pixels,sizeof pixels,128,128,mask,sizeof mask,&r)==VV_PV_RETAKE);
        TEST(!r.candidates);
        for (size_t j=0;j<sizeof mask;++j) TEST(!mask[j]);
    }
    return 0;
}
