/* Included only under H3_EXPERIMENTAL_STILL_TASK_LOAN in h3_dit.c.
 * Actual immutable core pointer loan, not a loaded shape activation context.
 * The future serialized task caller must hold the donor and candidate
 * owner lifetimes/pinned checkpoint, and must finish the loan before
 * any existing cache replacement/drop/clear. No old donor transfer,
 * weight-open, allocation, scheduling, denoise, fallback or dispatch. */
#include "h3_still_core_contract.h"

static uint64_t still_loan_mask(const h3_dit *d) {
    uint64_t mask=0;
    for(unsigned i=0;i<H3_DIT_BLOCKS;++i)
        if(d->block_active[i]) mask|=UINT64_C(1)<<i;
    return mask;
}
static uint32_t still_loan_flags(const h3_dit *d) {
    const int flags[]={d->fused_mlp,d->nax_mlp,d->int8_mlp,d->int8_qkv,
        d->int8_attention_out,d->keep_bf16_qkv,d->keep_bf16_attention_out,
        d->keep_bf16_mlp,d->use_int8_row_fc2,d->use_slower_grouped_quantizer,
        d->bf16_final};
    uint32_t bits=0;
    for(unsigned i=0;i<sizeof(flags)/sizeof(flags[0]);++i)
        if(flags[i]) bits|=UINT32_C(1)<<i;
    return bits;
}
static int still_core_empty(const h3_dit *d) {
    h3_dit_block empty={0};
    if(d->gpu || d->weights || d->video_patch_w || d->video_patch_b ||
        d->audio_patch_w || d->audio_patch_b || d->final_norm ||
        d->final_video_w || d->final_video_b || d->final_audio_w ||
        d->final_audio_b) return 0;
    for(unsigned i=0;i<H3_DIT_BLOCKS;++i)
        if(memcmp(&d->blocks[i],&empty,sizeof(empty))) return 0;
    return 1;
}

/* Private future loader seam. Source owner is the actual original immutable
 * store/GPU, supplied from a verified serial native context, never a path
 * guessed from a new request. Requires pre-planned effective flags and
 * full active mask. Candidate task may have its own shape descriptor and
 * no resident/core resources. Return 0 leaves both contexts unchanged. */
int h3_dit_begin_still_core_loan(h3_dit *task,h3_dit *owner,
    const void *expected_store,const void *expected_gpu,
    char *error,size_t error_size) {
    if(error && error_size) error[0]='\0';
    if(!task || !owner || task==owner || H3_DIT_BLOCKS!=50 ||
        task->latent_t!=1 || task->audio_t || task->audio_rows ||
        task->audio_total_rows || task->audio_condition_rows ||
        task->video_condition_rows || !task->video_rows ||
        task->active_block_count!=H3_DIT_BLOCKS ||
        owner->active_block_count!=H3_DIT_BLOCKS ||
        task->resident_loan_owner || owner->resident_loan_owner ||
        task->resident_loan_count || owner->resident_loan_count ||
        !still_core_empty(task) || !core_weights_compatible(task,owner) ||
        owner->weights!=expected_store || owner->gpu!=expected_gpu ||
        !h3_gpu_task_idle(owner->gpu) ||
        !owner->video_patch_w || !owner->video_patch_b || !owner->final_norm ||
        !owner->final_video_w || !owner->final_video_b) {
        fail(error,error_size,"resident still core loan not compatible");
        return 0;
    }
    h3_still_core_contract r={owner->weights,owner->gpu,still_loan_mask(owner),
        still_loan_flags(owner),owner->sequence,owner->ssd_streaming,0};
    h3_still_core_contract t={expected_store,expected_gpu,still_loan_mask(task),
        still_loan_flags(task),task->sequence,task->ssd_streaming,0};
    if(!h3_still_can_loan_core(&r,&t)) {
        fail(error,error_size,"resident still core identity/quant class mismatch");
        return 0;
    }
    /* All checks complete. No ownership moved or donor pointers changed.
     * The task views the original core and still owns its own layout,
     * schedule, maps and activations. This seam has no load_core fallback. */
    task->resident_loan_owner=owner;
    owner->resident_loan_count=1;
    task->gpu=owner->gpu;task->weights=owner->weights;
    memcpy(task->blocks,owner->blocks,sizeof(task->blocks));
#define LOAN(field) task->field=owner->field
    LOAN(video_patch_w);LOAN(video_patch_b);
    LOAN(audio_patch_w);LOAN(audio_patch_b);
    LOAN(final_norm);LOAN(final_video_w);LOAN(final_video_b);
    LOAN(final_audio_w);LOAN(final_audio_b);
#undef LOAN
    return 1;
}

/* On task teardown, remove borrowed owners before existing destructor
 * frees task-local activations. Original owner still has every tensor. */
static void h3_dit_detach_still_core_loan(h3_dit *task) {
    h3_dit *owner=task->resident_loan_owner;
    if(!owner) return;
    memset(task->blocks,0,sizeof(task->blocks));
#define DETACH(field) task->field=NULL
    DETACH(video_patch_w);DETACH(video_patch_b);
    DETACH(audio_patch_w);DETACH(audio_patch_b);DETACH(final_norm);
    DETACH(final_video_w);DETACH(final_video_b);
    DETACH(final_audio_w);DETACH(final_audio_b);
    DETACH(gpu);DETACH(weights);
#undef DETACH
    task->resident_loan_owner=NULL;
    owner->resident_loan_count=0;
}
