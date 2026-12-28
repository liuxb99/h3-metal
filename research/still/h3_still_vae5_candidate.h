#ifndef H3_STILL_VAE5_CANDIDATE_H
#define H3_STILL_VAE5_CANDIDATE_H
/* Experimental low-level single spatial tile; not a CLI/API feature.
 * Existing video decoder is never redirected here. */
#include "../../h3_video_vae.h"
#include <stddef.h>
#if defined(H3_EXPERIMENTAL_STILL_VAE5)
int h3_still_vae5_decode_tile_experimental(
    const char *weight_directory,const char *shader_source_path,
    const float *normalized_latent,size_t normalized_count,
    int latent_t,int latent_h,int latent_w,
    h3_video_frames *output,char *error,size_t error_size);
#endif
#endif
