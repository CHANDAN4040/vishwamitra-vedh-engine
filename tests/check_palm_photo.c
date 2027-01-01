#include "vv_palm_photo.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) {fprintf(stderr,"failed at %d\n",__LINE__);return 1;} } while(0)
static vv_photo_work work;
static uint8_t rgb[192*192*3];
int main(void) {
    vv_photo_result a;
    CHECK(vv_photo_scan(rgb,sizeof rgb,192,192,1,&work,&a)==VV_PV_RETAKE);
    CHECK(vv_photo_scan(rgb,2,192,192,1,&work,&a)==VV_PV_INVALID);
    CHECK(vv_photo_scan(rgb,sizeof rgb,192,192,-1,&work,&a)==VV_PV_INVALID);
    unsigned seed=1;
    for(int mode=0;mode<4;mode++) for(int turn=0;turn<4;turn++) {
        for(int y=0;y<192;y++) for(int x=0;x<192;x++) {
            int u=x,v=y;
            for(int k=0;k<turn;k++) { int tmp=u; u=191-v; v=tmp; }
            int inside=(u>=46 && u<=146 && v>=61 && v<=161) ||
                (v>=5 && v<61 && u>=48 && u<144 && u%24<17);
            int valley=u>=64 && u<=137 && (v==80 || v==81 || v==106 || v==107);
            if(mode==3 && u>90 && u<95) valley=0;
            seed=seed*1664525u+1013904223u;
            int b=mode==1?65+(int)(seed>>25):135+u/8-(mode>=2 && valley?48:0);
            int i=(y*192+x)*3;
            rgb[i]=(uint8_t)(inside?b+26:20);
            rgb[i+1]=(uint8_t)(inside?b:45);
            rgb[i+2]=(uint8_t)(inside?b-12:85);
        }
        int status=vv_photo_scan(rgb,sizeof rgb,192,192,1,&work,&a);
        printf("%d %d %d %d %d %u\n",mode,turn,a.x,a.y,a.turn,a.lines.suggested);
        if(mode<2) CHECK(status==VV_PV_RETAKE && !a.lines.suggested);
        else CHECK(status==VV_PV_OK && a.turn==(4-turn)%4 && a.lines.suggested==6u);
    }
    /* Vertical tracks: both directions, four rotations and independent
     * missing, faint, broken, crossing, slanted and duplicate cases. */
    for(int mode=0;mode<8;mode++) for(int flip=0;flip<2;flip++)
    for(int turn=0;turn<4;turn++) {
        for(int y=0;y<192;y++) for(int x=0;x<192;x++) {
            int u=x,v=y;
            for(int k=0;k<turn;k++) {int tmp=u;u=191-v;v=tmp;}
            if(flip) u=191-u;
            int inside=(u>=46 && u<=146 && v>=61 && v<=161) ||
                (v>=5 && v<61 && u>=48 && u<144 && u%24<17);
            int col=u-(mode==5?(v-110)/6:0);
            int fate=col==96 || col==97;
            int sun=col==117 || col==118;
            int line=(mode!=1 && fate) || (mode!=0 && sun);
            if(mode==6) line=(col==90 || col==91 || col==102 || col==103);
            if(mode==7) line=v<101 && line;
            if(mode==3 && v>=110 && v<=113) line=0;
            if(mode==4 && v==103) line=1;
            int val=145-(line && v>=77 && v<=147?(mode==2?10:35):0);
            int i=(y*192+x)*3;
            rgb[i]=(uint8_t)(inside?val+24:18);
            rgb[i+1]=(uint8_t)(inside?val:42);
            rgb[i+2]=(uint8_t)(inside?val-11:71);
        }
        int status=vv_photo_scan(rgb,sizeof rgb,192,192,!flip,&work,&a);
        unsigned expected=mode==0?8u:mode==1?16u:mode>=6?0u:24u;
        CHECK(a.lines.suggested==(expected | (mode==4?2u:0u)));
        CHECK(status==(expected?VV_PV_OK:VV_PV_RETAKE));
        CHECK(a.lines.ambiguous==(mode==6?8u:0u));
    }
    return 0;
}
