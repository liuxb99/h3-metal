/* Source-only future negative test; requires explicit opt-in native link.
 * All tested requests reject before lookup of any weights or GPU creation.
 * No positive inference, no model or device test. */
#include "h3_still_vae5_candidate.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#if !defined(H3_EXPERIMENTAL_STILL_VAE5)
#error "test intentionally requires isolated still VAE5 build flag"
#endif
#define REQUIRE(x) do { if (!(x)) {fprintf(stderr,"still5 preflight failed line %d\n",__LINE__);return 1;} } while(0)
static int reject(const float *src,size_t n,int t,int h,int w) {
    h3_video_frames out={0};
    out.frames=99;out.width=99;out.height=99;
    char error[256]={0};
    int got=h3_still_vae5_decode_tile_experimental(
        "UNVERIFIED_NO_WEIGHT_ACCESS","UNVERIFIED_NO_SHADER_ACCESS",
        src,n,t,h,w,&out,error,sizeof(error));
    return !got && !out.frames && !out.width && !out.height &&
        !out.rgb && error[0];
}
int main(void) {
    float latent[96]={0}; /* 24 x 1 x 2 x 2 */
    REQUIRE(reject(latent,96,7,2,2));
    REQUIRE(reject(latent,96,2,2,2));
    REQUIRE(reject(latent,96,1,2,17));
    REQUIRE(reject(latent,96,1,1,4));
    REQUIRE(reject(latent,95,1,2,2));
    REQUIRE(reject(NULL,96,1,2,2));
    latent[95]=NAN;
    REQUIRE(reject(latent,96,1,2,2));
    puts("still5 native preflight negatives only; no model or GPU opened");
    return 0;
}
