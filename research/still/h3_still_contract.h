#ifndef H3_STILL_CONTRACT_H
#define H3_STILL_CONTRACT_H

/* Independent, model-free candidate contract. Not included by the existing
 * video engine or CLI. An accepted geometry is NOT an execution permit. */
#include <stdint.h>

typedef struct {
    int width, height;
    int requested_frames; /* explicit 1; never substitute an aligned video */
    int requested_audio;  /* must be 0; audio is not silently discarded */
    int reference_count, has_guide, has_first_frame, has_last_frame;
    int render_width, render_height; /* no hidden resize for the first gate */
} h3_still_geometry_request;

typedef struct {
    int width, height, output_frames;
    int latent_t, latent_h, latent_w, latent_channels, audio_t;
    uint64_t latent_elements, rgb8_bytes;
    int reference_still_repeat_t, reference_keep_frame;
    int runtime_available; /* always 0 in this source-only admission contract */
} h3_still_geometry;

static inline int h3_still_plan_geometry(const h3_still_geometry_request *r,
                                         h3_still_geometry *out) {
    if (!out) return 0;
    *out = (h3_still_geometry){0};
    if (!r || r->requested_frames != 1 || r->requested_audio != 0 ||
        r->reference_count || r->has_guide || r->has_first_frame ||
        r->has_last_frame || r->render_width || r->render_height ||
        r->width < 32 || r->height < 32 ||
        r->width % 32 || r->height % 32 ||
        (uint64_t)r->width * (uint64_t)r->height > UINT64_C(1344)*768)
        return 0;
    h3_still_geometry g = {0};
    g.width = r->width;
    g.height = r->height;
    g.output_frames = 1;
    g.latent_t = 1;
    g.latent_h = r->height/16;
    g.latent_w = r->width/16;
    g.latent_channels = 24;
    g.audio_t = 0;
    g.latent_elements = (uint64_t)24*g.latent_h*g.latent_w;
    g.rgb8_bytes = (uint64_t)3*g.width*g.height;
    /* TELA reference still path uses 5 repeats and keeps pre-padding index
     * 3. Metal's current 7 token video decoder must gain a separately
     * verified geometry; do not conflate the two. */
    g.reference_still_repeat_t = 5;
    g.reference_keep_frame = 3;
    *out = g;
    return 1;
}
#endif
