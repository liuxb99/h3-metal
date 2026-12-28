#ifndef H3_STILL_REFERENCE_H
#define H3_STILL_REFERENCE_H
/* Model-free research only. Independent source using the existing MIT
 * h3-metal shape/index contract. No runtime, decoder, GPU or model hooks.
 * Caller provides valid, disjoint, accessible arrays for exact lengths. */
#include "h3_still_contract.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>

enum {
    H3_STILL_TILE_MAX_LATENT=16,
    H3_STILL_PAD_T=5,
    H3_STILL_C=24,
    H3_STILL_KEEP=3,
    H3_STILL_PIXELS_PER_LATENT=16,
    H3_STILL_PROJ=3072,
    H3_STILL_SUFFIX=5
};

typedef struct {
    int latent_h, latent_w;
    size_t input_floats, padded_rows, padded_floats, projected_rows;
    size_t projected_floats, output_rgb_floats;
} h3_still_tile_shape;

/* Explicit T=1 tile. The 16x16 latent cap is the existing 256px
 * spatial tile size; this helper is not a full-image tiler. */
static inline int h3_still_tile_plan(int t, int h, int w, h3_still_tile_shape *out) {
    if (!out) return 0;
    *out=(h3_still_tile_shape){0};
    if (t!=1 || h<1 || w<1 || h>H3_STILL_TILE_MAX_LATENT ||
        w>H3_STILL_TILE_MAX_LATENT) return 0;
    size_t area=(size_t)h*(size_t)w;
    h3_still_tile_shape x={0};
    x.latent_h=h; x.latent_w=w;
    x.input_floats=area*H3_STILL_C;
    x.padded_rows=area*H3_STILL_PAD_T;
    x.padded_floats=x.padded_rows*H3_STILL_C;
    x.projected_rows=x.padded_rows+H3_STILL_SUFFIX;
    x.projected_floats=x.projected_rows*H3_STILL_PROJ;
    x.output_rgb_floats=area*3*H3_STILL_PIXELS_PER_LATENT*H3_STILL_PIXELS_PER_LATENT;
    *out=x;
    return 1;
}
static inline int h3_still_arrays_disjoint(const float *a,size_t an,
                                           const float *b,size_t bn) {
    if (!a || !b || !an || !bn || an>SIZE_MAX/sizeof(float) ||
        bn>SIZE_MAX/sizeof(float)) return 0;
    uintptr_t ap=(uintptr_t)a,bp=(uintptr_t)b;
    size_t ab=an*sizeof(float),bb=bn*sizeof(float);
    if (ab>UINTPTR_MAX-ap || bb>UINTPTR_MAX-bp) return 0;
    return ap+ab<=bp || bp+bb<=ap;
}

/* [C,1,H,W] -> [5,H,W,C] without normalization. All five rows use the
 * same one latent, not five RNG draws. Preflight finite/length/alias
 * before modifying any destination. */
static inline int h3_still_pad_reference(int t,int h,int w,
    const float *src,size_t src_n,float *dst,size_t dst_n) {
    h3_still_tile_shape s;
    if (!h3_still_tile_plan(t,h,w,&s) || src_n!=s.input_floats ||
        dst_n!=s.padded_floats ||
        !h3_still_arrays_disjoint(src,src_n,dst,dst_n)) return 0;
    for (size_t i=0;i<src_n;++i) if (!isfinite(src[i])) return 0;
    const size_t plane=(size_t)h*(size_t)w;
    for (size_t k=0;k<H3_STILL_PAD_T;++k)
        for (size_t p=0;p<plane;++p)
            for (size_t c=0;c<H3_STILL_C;++c)
                dst[(k*plane+p)*H3_STILL_C+c]=src[c*plane+p];
    return 1;
}

/* Exact projected [5*H*W+5,3072] -> packed H*16,W*16,RGB.
 * This extracts the RAW unnormalized projection at keep=3, not a decoded
 * image. It omits every other temporal cell and suffix register. No
 * denorm/clamp/PNG/temporal-stitch or real decode claims. */
static inline int h3_still_keep_reference(int t,int h,int w,
    const float *src,size_t src_n,float *dst,size_t dst_n) {
    h3_still_tile_shape s;
    if (!h3_still_tile_plan(t,h,w,&s) || src_n!=s.projected_floats ||
        dst_n!=s.output_rgb_floats ||
        !h3_still_arrays_disjoint(src,src_n,dst,dst_n)) return 0;
    for (size_t i=0;i<src_n;++i) if (!isfinite(src[i])) return 0;
    const size_t height=(size_t)h*16,width=(size_t)w*16;
    for (size_t y=0;y<height;++y)
        for (size_t x=0;x<width;++x) {
            size_t row=(y/16)*(size_t)w+x/16; /* time patch 0 */
            for (size_t c=0;c<3;++c) {
                size_t col=((c*4+H3_STILL_KEEP)*16+y%16)*16+x%16;
                dst[(y*width+x)*3+c]=src[row*H3_STILL_PROJ+col];
            }
        }
    return 1;
}

/* Future route admission. The existing video path is NOT called or
 * revalidated here; an explicit video route remains delegated unchanged.
 * Still can only produce a shape plan, not dispatch, plus exact audio
 * row count zero. The conservative text cap is research-only. */
typedef enum {
    H3_STILL_ROUTE_INVALID=0,H3_STILL_ROUTE_VIDEO=1,
    H3_STILL_ROUTE_EXPLICIT_IMAGE=2
} h3_still_route_kind;
typedef enum {
    H3_STILL_ROUTE_REJECT=0,H3_STILL_ROUTE_DELEGATE_VIDEO=1,
    H3_STILL_ROUTE_IMAGE_HOLD=2
} h3_still_route_status;
typedef struct {
    h3_still_route_status status;
    uint32_t text_rows,video_target_rows,sequence_rows,video_target_start;
    uint32_t audio_condition_rows,audio_target_rows,audio_t;
    uint64_t video_latent_elements;
    int runtime_available;
} h3_still_dit_plan;
static inline h3_still_route_status h3_still_dispatch_reference(
    h3_still_route_kind route,const h3_still_geometry_request *r,
    size_t text_rows,size_t audio_condition_rows,size_t audio_target_rows,
    int audio_buffer_present,h3_still_dit_plan *out) {
    if (!out) return H3_STILL_ROUTE_REJECT;
    *out=(h3_still_dit_plan){0};
    if (route==H3_STILL_ROUTE_VIDEO) {
        out->status=H3_STILL_ROUTE_DELEGATE_VIDEO;
        return out->status;
    }
    h3_still_geometry g;
    if (route!=H3_STILL_ROUTE_EXPLICIT_IMAGE ||
        !h3_still_plan_geometry(r,&g) || !text_rows || text_rows>4096 ||
        audio_condition_rows || audio_target_rows || audio_buffer_present)
        return H3_STILL_ROUTE_REJECT;
    const uint64_t rows=(uint64_t)(g.latent_h/2)*(uint64_t)(g.latent_w/2);
    if (!rows || rows>UINT32_MAX-text_rows || rows*96!=g.latent_elements)
        return H3_STILL_ROUTE_REJECT;
    out->status=H3_STILL_ROUTE_IMAGE_HOLD;
    out->text_rows=(uint32_t)text_rows;
    out->video_target_start=(uint32_t)text_rows;
    out->video_target_rows=(uint32_t)rows;
    out->sequence_rows=(uint32_t)(text_rows+rows);
    out->video_latent_elements=g.latent_elements;
    return out->status; /* no audio and runtime_available remains zero */
}
#endif
