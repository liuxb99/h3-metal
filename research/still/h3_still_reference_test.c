#include "h3_still_reference.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"reference failure line %d\n",__LINE__); return 1; } } while(0)

static int all_value(const float *p,size_t n,float value) {
    for(size_t i=0;i<n;++i) if(p[i]!=value) return 0;
    return 1;
}
static void fill(float *p,size_t n,float value) {
    for(size_t i=0;i<n;++i) p[i]=value;
}
int main(void) {
    h3_still_tile_shape s;
    REQUIRE(h3_still_tile_plan(1,2,3,&s));
    REQUIRE(s.input_floats==144 && s.padded_rows==30 && s.padded_floats==720);
    REQUIRE(s.projected_rows==35 && s.projected_floats==107520 && s.output_rgb_floats==4608);
    REQUIRE(!h3_still_tile_plan(7,2,3,&s) && !s.output_rgb_floats);
    REQUIRE(!h3_still_tile_plan(1,INT_MAX,INT_MAX,&s) && !s.projected_floats);
    REQUIRE(!h3_still_tile_plan(1,0,3,&s) && !s.input_floats);
    REQUIRE(h3_still_tile_plan(1,16,16,&s));
    REQUIRE(s.padded_rows==1280 && s.projected_rows==1285 &&
            s.projected_floats==3947520);
    REQUIRE(h3_still_tile_plan(1,2,3,&s));
    float source[144], padded[720];
    for(size_t c=0;c<24;++c) for(size_t p=0;p<6;++p) source[c*6+p]=(float)(100*c+p);
    fill(padded,720,-99);
    REQUIRE(h3_still_pad_reference(1,2,3,source,144,padded,720));
    for(size_t i=0;i<720;++i) REQUIRE(padded[i]==(float)(100*(i%24)+(i/24)%6));
    REQUIRE(source[0]==0 && source[143]==2305);
    fill(padded,720,-99);
    REQUIRE(!h3_still_pad_reference(7,2,3,source,144,padded,720));
    REQUIRE(!h3_still_pad_reference(1,2,3,source,SIZE_MAX,padded,720));
    REQUIRE(!h3_still_pad_reference(1,2,3,source,144,padded,719));
    REQUIRE(!h3_still_pad_reference(1,2,3,NULL,144,padded,720));
    source[143]=NAN;
    REQUIRE(!h3_still_pad_reference(1,2,3,source,144,padded,720) && all_value(padded,720,-99));
    source[143]=2305;
    REQUIRE(!h3_still_pad_reference(1,2,3,padded,144,padded,720) && all_value(padded,720,-99));

    float *proj=malloc(s.projected_floats*sizeof(float));
    float *rgb=malloc(s.output_rgb_floats*sizeof(float));
    REQUIRE(proj && rgb);
    for(size_t i=0;i<s.projected_floats;++i) proj[i]=(float)i;
    fill(rgb,s.output_rgb_floats,-99);
    REQUIRE(h3_still_keep_reference(1,2,3,proj,s.projected_floats,rgb,s.output_rgb_floats));
    /* Independent witness: evaluate corners, channel offsets and each 16px
     * spatial cell. Values encode projection row and column directly. */
    REQUIRE(rgb[0]==768 && rgb[1]==1792 && rgb[2]==2816);
    REQUIRE(rgb[45]==783 && rgb[47]==2831 && rgb[48]==3840);
    REQUIRE(rgb[(16*48)*3]==9984); /* second spatial row, token 3, within3 */
    REQUIRE(rgb[4607]==18431); /* last spatial token 5, blue col3071 */
    for(size_t y=0;y<32;++y) for(size_t x=0;x<48;++x) {
        size_t patch=(y>=16?3:0)+(x>=32?2:x>=16?1:0);
        size_t pixel=16*(y%16)+x%16;
        size_t pos=(y*48+x)*3;
        REQUIRE(rgb[pos]==(float)(3072*patch+768+pixel));
        REQUIRE(rgb[pos+1]==rgb[pos]+1024);
        REQUIRE(rgb[pos+2]==rgb[pos]+2048);
    }
    REQUIRE(proj[0]==0 && proj[s.projected_floats-1]==107519);
    fill(rgb,s.output_rgb_floats,-99);
    REQUIRE(!h3_still_keep_reference(2,2,3,proj,s.projected_floats,rgb,s.output_rgb_floats));
    REQUIRE(!h3_still_keep_reference(1,2,3,proj,s.projected_floats-1,rgb,s.output_rgb_floats));
    REQUIRE(!h3_still_keep_reference(1,2,3,proj,s.projected_floats,proj,s.output_rgb_floats));
    REQUIRE(!h3_still_keep_reference(1,2,3,proj,s.projected_floats,rgb,SIZE_MAX));
    proj[107519]=INFINITY; /* even an invalid suffix is rejected */
    REQUIRE(!h3_still_keep_reference(1,2,3,proj,s.projected_floats,rgb,s.output_rgb_floats));
    REQUIRE(all_value(rgb,s.output_rgb_floats,-99));
    free(proj);free(rgb);

    h3_still_geometry_request r={0}; h3_still_dit_plan d;
    r.width=1344;r.height=768;r.requested_frames=1;
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_EXPLICIT_IMAGE,&r,33,0,0,0,&d)==H3_STILL_ROUTE_IMAGE_HOLD);
    REQUIRE(d.video_target_rows==1008 && d.video_target_start==33 && d.sequence_rows==1041);
    REQUIRE(d.video_latent_elements==96768 && !d.audio_t && !d.audio_condition_rows &&
            !d.audio_target_rows && !d.runtime_available);
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_EXPLICIT_IMAGE,&r,SIZE_MAX,0,0,0,&d)==H3_STILL_ROUTE_REJECT && !d.sequence_rows);
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_EXPLICIT_IMAGE,&r,1,1,0,0,&d)==H3_STILL_ROUTE_REJECT);
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_EXPLICIT_IMAGE,&r,1,0,1,0,&d)==H3_STILL_ROUTE_REJECT);
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_EXPLICIT_IMAGE,&r,1,0,0,1,&d)==H3_STILL_ROUTE_REJECT);
    REQUIRE(!d.sequence_rows && !d.runtime_available);
    r.requested_frames=124;r.requested_audio=1;
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_EXPLICIT_IMAGE,&r,33,0,0,0,&d)==H3_STILL_ROUTE_REJECT);
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_VIDEO,&r,33,2,6,1,&d)==H3_STILL_ROUTE_DELEGATE_VIDEO);
    REQUIRE(!d.runtime_available && !d.sequence_rows); /* no new video validation or execution */
    r.requested_frames=22;
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_VIDEO,&r,33,2,6,1,&d)==H3_STILL_ROUTE_DELEGATE_VIDEO);
    REQUIRE(h3_still_dispatch_reference(H3_STILL_ROUTE_INVALID,&r,33,0,0,0,&d)==H3_STILL_ROUTE_REJECT);
    puts("still reference pad/keep and route contract only; GPU/native NOT_VERIFIED");
    return 0;
}
