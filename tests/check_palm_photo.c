#include "vv_palm_photo.h"
#include <stdio.h>
#include <string.h>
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
    /* Rectangular images with a plateau of possible palm centres.
     * Generate rotations independently of the production index helper. */
    static uint8_t rotated[303*384*3];
    static int reference[128*128];
    static uint8_t overlay[303*384*4],upright[303*384*4];
    for(int width=302;width<=303;width++) {
        int height=384;
        vv_photo_result ref=a;
        for(int turn=0;turn<4;turn++) {
            int w=turn%2?height:width,h=turn%2?width:height;
            for(int y=0;y<height;y++) for(int x=0;x<width;x++) {
                int u=x,v=y,limit=height;
                for(int k=0;k<turn;k++) {
                    int old=u;
                    u=limit-1-v;
                    v=old;
                    limit=k%2?height:width;
                }
                int inside=(x>=50 && x<252 && y>=121 && y<337) ||
                    (y>=14 && y<121 && x>=52 && x<244 && (x-52)%48<36);
                int dark=x>=87 && x<=225 &&
                    ((y>=167 && y<172) || (y>=213 && y<218));
                int val=138+(x*3+y*7)%9-46*dark;
                int i=3*(v*w+u);
                rotated[i]=(uint8_t)(inside?val+24:30);
                rotated[i+1]=(uint8_t)(inside?val:60);
                rotated[i+2]=(uint8_t)(inside?val-12:84);
            }
            CHECK(vv_photo_scan(rotated,(size_t)w*h*3,w,h,1,&work,&a)==VV_PV_OK);
            CHECK(a.turn==turn && a.lines.suggested==6u);
            size_t bytes=(size_t)w*h*4;
            CHECK(vv_photo_overlay(&a,w,h,1,overlay,bytes-1)==VV_SM_INVALID);
            CHECK(vv_photo_overlay(&a,w,h,1,overlay,bytes)==VV_SM_OK);
            if(!turn) memcpy(upright,overlay,bytes);
            int painted=0;
            for(int y=0;y<height;y++) for(int x=0;x<width;x++) {
                int u=x,v=y,limit=height;
                for(int k=0;k<turn;k++) {
                    int old=u;
                    u=limit-1-v; v=old; limit=k%2?height:width;
                }
                CHECK(!memcmp(overlay+4*(v*w+u),upright+4*(y*width+x),4));
                painted+=overlay[4*(v*w+u)+3]!=0;
            }
            CHECK(painted>100 && painted<2*width);
            if(!turn) {
                ref=a;
                memcpy(reference,work.crop,sizeof reference);
            }
            int gx=ref.x,gy=ref.y;
            for(int k=0;k<turn;k++) {
                int old=gx;
                gx=(k%2?width*192/height:192)-1-gy;
                gy=old;
            }
            CHECK(a.x==gx && a.y==gy && a.radius==ref.radius);
            CHECK(!memcmp(reference,work.crop,sizeof reference));
            CHECK(a.lines.ambiguous==ref.lines.ambiguous);
            for(int t=0;t<5;t++) {
                CHECK(a.support[t]==ref.support[t] && a.mid[t]==ref.mid[t]);
                CHECK(a.slope[t]==ref.slope[t] && a.curve[t]==ref.curve[t]);
            }
        }
    }
    /* Different proportions and illumination from the development set.
     * Labels are set by construction, before scanning. */
    for(int flip=0;flip<2;flip++) for(int light=40;light<=140;light+=20)
    for(int pattern=0;pattern<4;pattern++) {
        for(int y=0;y<216;y++) for(int x=0;x<174;x++) {
            int u=flip?173-x:x;
            int palm=u>=39 && u<=135 && y>=79 && y<=185;
            int finger=u>=40 && u<136 && (u-40)%24<16 && y>10 && y<80;
            int trace=y>=99 && y<=163 &&
                (((pattern&1) && u>=86 && u<=87) ||
                 ((pattern&2) && u>=106 && u<=107));
            int shade=130+u/12+y/18-(trace?14:0);
            int channels[3]={shade+22,shade,shade-14};
            for(int c=0;c<3;c++) {
                int v=(palm||finger)?channels[c]:25+22*c;
                rotated[3*(y*174+x)+c]=(uint8_t)((v*light+50)/100);
            }
        }
        int status=vv_photo_scan(rotated,174*216*3,174,216,!flip,&work,&a);
        unsigned expected=(unsigned)pattern<<3;
        CHECK(status==(expected?VV_PV_OK:VV_PV_RETAKE));
        CHECK(a.lines.suggested==expected && !a.lines.ambiguous);
        for(int t=VV_PM_FATE;t<=VV_PM_SUN;t++) {
            vv_pm_observation mark;
            int side=flip?VV_SM_LEFT:VV_SM_RIGHT;
            CHECK(vv_pm_confirm(&a.lines,t,side,0,&mark)==VV_SM_MISSING);
            CHECK(mark.state==VV_PM_UNSET);
            int rc=vv_pm_confirm(&a.lines,t,side,1,&mark);
            CHECK(rc==((expected&(1u<<t))?VV_SM_OK:VV_SM_NO_REFERENCE));
            if(rc==VV_SM_OK) CHECK(mark.topic==t && mark.side==side);
        }
    }
    /* Broad curved crease with a flat centre, plus a one-sided shadow
     * control. A shadow alone must never qualify as a valley. */
    for(int flip=0;flip<2;flip++) for(int shadow=0;shadow<2;shadow++)
    for(int light=60;light<=120;light+=20) {
        for(int y=0;y<216;y++) for(int x=0;x<174;x++) {
            int u=flip?173-x:x;
            int inside=(u>=39 && u<=135 && y>=79 && y<=185) ||
                (u>=40 && u<136 && (u-40)%24<16 && y>10 && y<80);
            int offset=y-132;
            int axis=83+offset/2-offset*offset/64;
            int dark=y>=102 && y<=165 && u>=axis-3 && (shadow || u<=axis+3);
            int base=145-(dark?34:0);
            int i=3*(174*y+x);
            for(int c=0;c<3;c++) {
                int v=inside?base+20-17*c:25+22*c;
                rotated[i+c]=(uint8_t)((v*light+50)/100);
            }
        }
        int status=vv_photo_scan(rotated,174*216*3,174,216,!flip,&work,&a);
        CHECK(a.lines.suggested==(shadow?0u:1u));
        CHECK(status==(shadow?VV_PV_RETAKE:VV_PV_OK));
    }
    /* The palm extends beyond the creases toward the wrist. Compare two
     * genuine transverse tracks with a single-track negative control. */
    for(int pair=0;pair<2;pair++) for(int light=70;light<=130;light+=30) {
        for(int y=0;y<216;y++) for(int x=0;x<174;x++) {
            int palm=x>=39 && x<=135 && y>=79 && y<=200;
            int finger=x>=40 && x<136 && (x-40)%24<16 && y>10 && y<80;
            int line=x>=51 && x<128 && (y==117 || y==118 ||
                     (pair && (y==165 || y==166)));
            int shade=142-(line?38:0);
            for(int c=0;c<3;c++) {
                int v=(palm||finger)?shade+20-17*c:25+22*c;
                rotated[3*(y*174+x)+c]=(uint8_t)((v*light+50)/100);
            }
        }
        int status=vv_photo_scan(rotated,174*216*3,174,216,1,&work,&a);
        CHECK(status==VV_PV_OK);
        CHECK(a.lines.suggested==(pair?6u:4u));
        CHECK(!a.lines.ambiguous);
    }
    memset(&a,0,sizeof a);
    a.x=a.y=96; a.radius=56;
    a.lines.suggested=31;
    vv_photo_path left,right;
    for(int t=0;t<5;t++) {
        a.mid[t]=30+12*t;
        CHECK(vv_photo_trace(&a,192,192,1,t,&left)==VV_SM_OK);
        CHECK(vv_photo_trace(&a,192,192,0,t,&right)==VV_SM_OK);
        CHECK(left.count==right.count && left.count>=43 && left.points[0].move);
        for(int i=0;i<left.count;i++) {
            CHECK(left.points[i].x+right.points[i].x==192);
            CHECK(left.points[i].y==right.points[i].y);
        }
    }
    CHECK(vv_photo_overlay(&a,192,192,1,overlay,sizeof overlay)==VV_SM_OK);
    for(int t=0;t<5;t++) {
        CHECK(vv_photo_trace(&a,192,192,1,t,&left)==VV_SM_OK);
        int found=0;
        for(int i=0;i<left.count;i++) {
            uint8_t *p=overlay+4*(left.points[i].y*192+left.points[i].x);
            CHECK(p[3]==255);
            found+=((unsigned)p[0]<<16 | (unsigned)p[1]<<8 | p[2])==left.rgb;
        }
        CHECK(found>0);
    }
    a.lines.ambiguous=31;
    CHECK(vv_photo_trace(&a,192,192,1,0,&left)==VV_SM_CONFLICT && !left.count);
    CHECK(vv_photo_overlay(&a,192,192,1,overlay,sizeof overlay)==VV_SM_NO_REFERENCE);
    for(int i=0;i<192*192*4;i++) CHECK(!overlay[i]);
    a.lines.ambiguous=0;
    a.x=-1;
    CHECK(vv_photo_overlay(&a,192,192,1,overlay,sizeof overlay)==VV_SM_INVALID);
    vv_photo_quality quality;
    CHECK(vv_photo_scan_checked(rgb,1,192,192,1,&work,&a,&quality)==VV_PV_INVALID);
    CHECK(!quality.flags);
    CHECK(vv_photo_scan_checked(rgb,sizeof rgb,192,192,1,&work,&a,NULL)==VV_PV_INVALID);
    for(int mode=0;mode<6;mode++) for(int turn=0;turn<4;turn++) {
        for(int y=0;y<192;y++) for(int x=0;x<192;x++) {
            int u=x,v=y;
            for(int k=0;k<turn;k++) {int tmp=u;u=191-v;v=tmp;}
            int inside=(u>=46 && u<=146 && v>=61 && v<=161) ||
                (v>=5 && v<61 && u>=48 && u<144 && u%24<17);
            int d=v>106?v-106:106-v;
            int valley=mode==1?(d<10?4*(10-d):0):(d<=1?42:0);
            if(mode==4) valley=0;
            seed=seed*1664525u+1013904223u;
            int val=mode==5?62+(int)(seed>>25):145-valley;
            int i=(y*192+x)*3;
            for(int c=0;c<3;c++) {
                int v0=inside?val+24-18*c:24+25*c;
                rgb[i+c]=(uint8_t)(mode==2?12:mode==3?255:v0);
            }
        }
        int status=vv_photo_scan_checked(rgb,sizeof rgb,192,192,1,&work,&a,&quality);
        static const unsigned reasons[]={0,VV_PHOTO_BLUR,VV_PHOTO_DARK|VV_PHOTO_FRAME,
            VV_PHOTO_BRIGHT|VV_PHOTO_FRAME,VV_PHOTO_LOW_DETAIL,VV_PHOTO_NOISY};
        CHECK(quality.flags==reasons[mode]);
        CHECK(quality.p10<=quality.p90 && quality.p90<=255);
        CHECK(status==(mode?VV_PV_RETAKE:VV_PV_OK));
        if(mode) CHECK(!a.lines.suggested && !a.radius);
        else CHECK(quality.palm_region && a.lines.suggested);
    }
    return 0;
}
