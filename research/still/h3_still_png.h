#ifndef H3_STILL_PNG_H
#define H3_STILL_PNG_H
/* Independent basic RGB8 PNG writer; no external codec or model. Stored
 * DEFLATE blocks (larger files by design), exact source pixels. No alpha. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static inline uint32_t h3_png_crc32(const unsigned char *p,size_t n) {
    uint32_t crc=UINT32_C(0xffffffff);
    for(size_t i=0;i<n;++i){
        crc^=p[i];
        for(int j=0;j<8;++j) crc=(crc>>1)^((crc&1)?UINT32_C(0xedb88320):0);
    }
    return ~crc;
}
static inline void h3_png_be32(unsigned char *p,uint32_t n) {
    p[0]=(unsigned char)(n>>24);p[1]=(unsigned char)(n>>16);
    p[2]=(unsigned char)(n>>8);p[3]=(unsigned char)n;
}
static inline unsigned char *h3_png_chunk(unsigned char *p,const char type[4],
    const unsigned char *data,size_t n) {
    h3_png_be32(p,(uint32_t)n);memcpy(p+4,type,4);
    if(n)memcpy(p+8,data,n);
    h3_png_be32(p+8+n,h3_png_crc32(p+4,4+n));
    return p+12+n;
}
static inline int h3_still_png_rgb8(const unsigned char *rgb,size_t rgb_n,
    int w,int h,unsigned char **out,size_t *out_n) {
    if(out) *out=NULL;
    if(out_n) *out_n=0;
    if(!out || !out_n || !rgb || w<32 || h<32 || w%32 || h%32 ||
        (uint64_t)w*h>UINT64_C(1344)*768 ||
        rgb_n!=(size_t)w*h*3) return 0;
    size_t stride=(size_t)w*3, raw_n=(stride+1)*(size_t)h;
    size_t blocks=(raw_n+65534)/65535;
    size_t z_n=2+raw_n+5*blocks+4, png_n=8+25+12+z_n+12;
    unsigned char *raw=malloc(raw_n),*z=malloc(z_n),*png=malloc(png_n);
    if(!raw||!z||!png){free(raw);free(z);free(png);return 0;}
    for(int y=0;y<h;++y){
        size_t start=(size_t)y*(stride+1);raw[start]=0; /* filter None */
        memcpy(raw+start+1,rgb+(size_t)y*stride,stride);
    }
    uint32_t a=1,b=0;
    for(size_t i=0;i<raw_n;++i){a=(a+raw[i])%65521;b=(b+a)%65521;}
    unsigned char *p=z;*p++=0x78;*p++=0x01;
    for(size_t off=0;off<raw_n;){
        size_t count=raw_n-off;if(count>65535)count=65535;
        uint16_t len=(uint16_t)count,inv=(uint16_t)~len;
        *p++=(off+count==raw_n)?1:0;
        *p++=(unsigned char)len;*p++=(unsigned char)(len>>8);
        *p++=(unsigned char)inv;*p++=(unsigned char)(inv>>8);
        memcpy(p,raw+off,count);p+=count;off+=count;
    }
    h3_png_be32(p,(b<<16)|a);p+=4;
    free(raw);
    if((size_t)(p-z)!=z_n){free(z);free(png);return 0;}
    static const unsigned char sig[8]={137,80,78,71,13,10,26,10};
    memcpy(png,sig,8);unsigned char ihdr[13]={0};
    h3_png_be32(ihdr,(uint32_t)w);h3_png_be32(ihdr+4,(uint32_t)h);
    ihdr[8]=8;ihdr[9]=2; /* actual RGB8, never assert alpha */
    p=h3_png_chunk(png+8,"IHDR",ihdr,13);
    p=h3_png_chunk(p,"IDAT",z,z_n);free(z);
    p=h3_png_chunk(p,"IEND",NULL,0);
    if((size_t)(p-png)!=png_n){free(png);return 0;}
    *out=png;*out_n=png_n;return 1;
}
#endif
