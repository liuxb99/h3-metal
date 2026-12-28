/* Model-free own RGB checker/ramp; independent PNG readback expected. */
#include "h3_still_png.h"
#include <assert.h>
#include <stdio.h>
int main(int argc,char **argv) {
    assert(argc==2);
    unsigned char rgb[256*128*3];
    for(size_t i=0;i<sizeof(rgb);++i)rgb[i]=(unsigned char)((i*17+i/13)&255);
    unsigned char *png=NULL;size_t n=0;
    assert(!h3_still_png_rgb8(rgb,sizeof(rgb)-1,256,128,&png,&n));
    assert(!png && !n);
    assert(!h3_still_png_rgb8(rgb,sizeof(rgb),255,128,&png,&n));
    assert(!png && !n);
    assert(h3_still_png_rgb8(rgb,sizeof(rgb),256,128,&png,&n));
    assert(n>sizeof(rgb));
    FILE *f=fopen(argv[1],"wb");assert(f);
    assert(fwrite(png,1,n,f)==n);assert(fclose(f)==0);
    free(png);
    puts("model-free PNG encode PASS; independent decode required");
    return 0;
}
