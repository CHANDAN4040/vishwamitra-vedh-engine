#include "vv_palm_angle.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)) {fprintf(stderr,"failed at %d\n",__LINE__);return 1;} } while(0)
static uint8_t frame[400*400*3];
static vv_angle_work work;
static void fixture(int angle) {
    double theta=angle*3.141592653589793/180,c=cos(theta),s=sin(theta);
    for(int y=0;y<400;y++) for(int x=0;x<400;x++) {
        double u=c*(x-200)+s*(y-200),v=-s*(x-200)+c*(y-200);
        int hand=(fabs(u)<=55 && v>=-54 && v<=55) ||
            (v> -151 && v< -48 && fabs(u)<52 && fmod(u+52,26)<20) ||
            (fabs(u)<25 && v>50 && v<86);
        int crease=fabs(u)<45 && (fabs(v+25)<1.6 || fabs(v-12)<1.6);
        int offset=3*(y*400+x);
        for(int k=0;k<3;k++) frame[offset+k]=(uint8_t)(hand?179-17*k-54*crease:21+24*k);
    }
}
static uint8_t layer[400*400*4];
int main(int argc,char **argv) {
    int step=argc==2 && !strcmp(argv[1],"--full")?1:13;
    vv_angle_result result;
    vv_photo_path path;
    CHECK(vv_palm_scan_angle(frame,sizeof frame,400,400,1,NULL,&work,&result)==VV_PV_RETAKE);
    CHECK(vv_palm_angle_trace(&result,VV_PM_HEAD,&path)==VV_SM_NO_REFERENCE);
    CHECK(vv_palm_scan_angle(frame,5,400,400,1,NULL,&work,&result)==VV_PV_INVALID);
    vv_palm_pose manual={360,200,200,1.25};
    fixture(0);
    CHECK(vv_palm_scan_angle(frame,sizeof frame,400,400,1,&manual,&work,&result)==VV_PV_OK);
    CHECK(result.pose.degrees==0);
    manual.degrees=NAN;
    CHECK(vv_palm_scan_angle(frame,sizeof frame,400,400,1,&manual,&work,&result)==VV_PV_INVALID);
    for(int angle=0;angle<360;angle+=step) {
        fixture(angle);
        int rc=vv_palm_scan_angle(frame,sizeof frame,400,400,1,NULL,&work,&result);
        double error=fabs(result.pose.degrees-angle);
        if(error>180) error=360-error;
        CHECK(error<4 && rc==VV_PV_OK);
        CHECK(result.fit.lines.suggested==6u);
        CHECK(vv_palm_angle_overlay(&result,layer,sizeof layer-1)==VV_SM_INVALID);
        CHECK(vv_palm_angle_overlay(&result,layer,sizeof layer)==VV_SM_OK);
        for(int t=1;t<=2;t++) {
            CHECK(vv_palm_angle_trace(&result,t,&path)==VV_SM_OK);
            CHECK(path.count>30);
            double theta=angle*3.141592653589793/180,err=0;
            for(int i=0;i<path.count;i++) {
                int x=path.points[i].x,y=path.points[i].y;
                CHECK(x>=0 && x<400 && y>=0 && y<400);
                CHECK(layer[4*(y*400+x)+3]==255);
                double v=cos(theta)*(y-200)-sin(theta)*(x-200);
                err+=fabs(v-(t==1?12:-25));
            }
            CHECK(err/path.count<4);
        }
    }
    return 0;
}
