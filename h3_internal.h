#ifndef H3_INTERNAL_H
#define H3_INTERNAL_H

#include "h3.h"
#include "h3_host.h"

#include <stdarg.h>
#if defined(H3_EXPERIMENTAL_STILL_TASK_LOAN) && defined(H3_EXPERIMENTAL_STILL_VAE5)
#include <stdatomic.h>
#define H3_STILL_OWNER_GATE 1
#endif

struct h3_dit;
struct h3_video_vae_decoder;

struct h3_ctx {
    char *model_dir;
#ifdef H3_STILL_OWNER_GATE
    _Atomic unsigned resident_task_busy;
    struct h3_dit *pending_still_task;
#endif
    char error[512];
    h3_device_info device;
    h3_model_info model;
    int cache_enabled;
    char *conditioning_key;
    size_t conditioning_tokens;
    size_t conditioning_width;
    uint16_t *conditioning_values;
    uint8_t *conditioning_tags;
    float *conditioning_video_rows;
    size_t conditioning_video_elements;
    float *conditioning_audio_rows;
    size_t conditioning_audio_elements;
    h3_layout_ref *conditioning_references;
    size_t conditioning_reference_count;
    int conditioning_present;
    char *dit_key;
    char *dit_weights_key;
    struct h3_dit *dit;
    char *video_decoder_key;
    struct h3_video_vae_decoder *video_decoder;
};

void h3_set_error(h3_ctx *ctx, const char *format, ...)
    __attribute__((format(printf, 2, 3)));

#endif
