#ifndef H3_STILL_TRACE_H
#define H3_STILL_TRACE_H
#include <stdint.h>
/* Experimental process-local monotonic attempts, not OS physical disk-read
 * measurements. All ordinary checkpoint access goes through these native
 * store/header/payload/Metal loader boundaries. No default instrumentation. */
#if defined(H3_EXPERIMENTAL_STILL_TASK_LOAN) && defined(H3_EXPERIMENTAL_STILL_VAE5) && defined(H3_EXPERIMENTAL_STILL_RESIDENT_ROUTE)
#define H3_STILL_TRACE 1
enum h3_still_counter {
    H3_TRACE_STORE_OPEN,H3_TRACE_HEADER_READ,H3_TRACE_HOST_PAYLOAD,
    H3_TRACE_GPU_FILE_LOAD,H3_TRACE_GPU_FILE_REFRESH,H3_TRACE_CORE_LOAD,
    H3_TRACE_VIDEO_DEC_LOAD,H3_TRACE_GPU_CREATE,H3_TRACE_FILE_OPEN,
    H3_TRACE_PREAD,H3_TRACE_WEIGHT_MATERIALIZE,H3_TRACE_COUNT
};
typedef struct { uint64_t v[H3_TRACE_COUNT]; } h3_still_counters;
uint64_t h3_still_trace_bump(enum h3_still_counter counter);
void h3_still_trace_snapshot(h3_still_counters *out);
typedef struct {
    uintptr_t owner,store,gpu,core_head,core_tail;
    uint64_t native_load_serial;
    unsigned idle;
} h3_still_owner_identity;
struct h3_dit;
struct h3_video_vae_decoder;
int h3_still_dit_identity(const struct h3_dit *d,h3_still_owner_identity *out);
int h3_still_decoder_identity(const struct h3_video_vae_decoder *d,h3_still_owner_identity *out);
#define H3_STILL_COUNT(kind) ((void)h3_still_trace_bump(kind))
#else
#define H3_STILL_COUNT(kind) ((void)0)
#endif
#endif
