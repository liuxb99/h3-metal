#ifndef H3_STILL_RESIDENT_PREPARE_H
#define H3_STILL_RESIDENT_PREPARE_H
#include "../../h3_dit.h"
#if defined(H3_EXPERIMENTAL_STILL_TASK_LOAN)
int h3_dit_prepare_still_resident_task(h3_dit *owner,
    const h3_text_embedding *same_condition,const h3_layout *layout,
    int exact_conditioning_key_match,int requested_steps,
    h3_dit **out,char *error,size_t error_size);
int h3_dit_release_still_resident_task(h3_dit **task_ptr);
int h3_dit_still_resident_step(h3_dit *task,int step,float *latent,
    size_t count,char *error,size_t error_size);
#endif
#endif
