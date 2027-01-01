/* Private offline evaluation on Android or Linux. One raw RGB8 frame on
 * stdin. Optional label masks explicitly separate unknown from absent. */
#define _POSIX_C_SOURCE 200809L
#include "vv_palm_photo.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/resource.h>

static int number(const char *s,int max) {
    int v=0;
    if(!*s) return -1;
    while(*s) {
        if(*s<'0'||*s>'9') return -1;
        v=v*10+(*s++-'0');
        if(v>max) return -1;
    }
    return v;
}

int main(int argc,char **argv) {
    static vv_photo_work work;
    if(argc!=4 && argc!=6) {
        fprintf(stderr,"usage: bench WIDTH HEIGHT THUMB_LEFT [KNOWN PRESENT] < frame.rgb\n");
        return 2;
    }
    int w=number(argv[1],8192),h=number(argv[2],8192),left=number(argv[3],1);
    int known=argc==6?number(argv[4],31):0;
    int present=argc==6?number(argv[5],31):0;
    if(w<96 || h<96 || left<0 || known<0 || present<0 || (present&~known)) return 2;
    size_t bytes=(size_t)w*h*3;
    unsigned char *pixels=malloc(bytes);
    if(!pixels) return 3;
    if(fread(pixels,1,bytes,stdin)!=bytes || fgetc(stdin)!=EOF || ferror(stdin)) {
        free(pixels);
        return 4;
    }
    vv_photo_result result;
    enum vv_pv_status status=vv_photo_scan(pixels,bytes,w,h,left,&work,&result);
    struct timespec start,end;
    if(status==VV_PV_INVALID || clock_gettime(CLOCK_MONOTONIC,&start)) {
        free(pixels);
        return 5;
    }
    for(int i=0;i<10;i++) {
        if(vv_photo_scan(pixels,bytes,w,h,left,&work,&result)!=status) {
            free(pixels);
            return 6;
        }
    }
    free(pixels);
    struct rusage usage;
    if(clock_gettime(CLOCK_MONOTONIC,&end) || getrusage(RUSAGE_SELF,&usage)) return 5;
    double ms=(end.tv_sec-start.tv_sec)*1000.0+(end.tv_nsec-start.tv_nsec)/1e6;
    printf("retake=%d mean_ms=%.3f workspace_bytes=%zu peak_rss_kib=%ld\n",
           status==VV_PV_RETAKE,ms/10,sizeof work,(long)usage.ru_maxrss);
    if(known && status==VV_PV_OK) {
        unsigned hits=result.lines.suggested & (unsigned)known;
        printf("tp_mask=%u fp_mask=%u fn_mask=%u ambiguous_mask=%u\n",
            hits & (unsigned)present,hits & ~(unsigned)present,
            (unsigned)present & ~hits,result.lines.ambiguous & (unsigned)known);
    }
    return 0;
}
