/* Experimental task-local shape preparation for the exact same already
 * refined condition and sigma schedule. NO fresh model/refiner/schedule
 * weights are opened here. Caller is the serialized h3_ctx owner and must
 * independently validate conditioning/prepared key and immutable model
 * identity. No caller activated yet; different prompt/schedule is HOLD.
 * If an error cannot be quiesced, return the retained task pointer for the
 * owning context to keep, not a nullptr that would lose the loan. */
int h3_dit_release_still_resident_task(h3_dit **task_ptr) {
    if(!task_ptr || !*task_ptr) return 1;
    h3_dit *task=*task_ptr;
    if(task->resident_loan_count ||
        (task->resident_loan_owner && !h3_gpu_task_quiesce(task->gpu))) return 0;
    h3_dit_free(task);
    *task_ptr=NULL;
    return 1;
}

int h3_dit_prepare_still_resident_task(h3_dit *owner,
    const h3_text_embedding *same_condition,const h3_layout *layout,
    int exact_conditioning_key_match,int requested_steps,
    h3_dit **out,char *error,size_t error_size) {
    if(error && error_size) error[0]='\0';
    if(!out || *out || !owner || !same_condition || !layout ||
        !exact_conditioning_key_match || owner->resident_loan_count ||
        owner->resident_loan_owner || owner->fasth3 || owner->ssd_streaming ||
        owner->token_reduction || owner->core_reuse_interval!=1 ||
        !owner->schedule || !owner->refined_text ||
        requested_steps!=owner->sigmas.steps ||
        requested_steps!=h3_dit_schedule_steps(owner->schedule) ||
        same_condition->tokens!=owner->text_rows ||
        owner->video_condition_rows || owner->audio_condition_rows ||
        layout->signature[1]!=1 || layout->signature[2]!=owner->latent_h ||
        layout->signature[3]!=owner->latent_w || layout->signature[4]!=0 ||
        layout->img_cond_rows || layout->audio_cond_rows || layout->audio_target_rows) {
        fail(error,error_size,"same-resident still condition/shape/schedule unavailable");
        return 0;
    }
    /* Small first-route sequence cap. 4 GiB reserve is an admission floor,
     * not an assertion of Metal allocator or system-wide peak RSS. The
     * previous video DiT and decoder are still resident. */
    if(same_condition->tokens>2048 ||
       (uint64_t)(layout->signature[2]/2)*(uint64_t)(layout->signature[3]/2)
            >2048-same_condition->tokens ||
       !h3_gpu_task_has_headroom(owner->gpu,UINT64_C(4)*1024*1024*1024)) {
        fail(error,error_size,"resident still DiT allocation admission");return 0;
    }
    h3_dit *task=calloc(1,sizeof(*task));
    if(!task) {fail(error,error_size,"still task allocation");return 0;}
    task->sigmas=owner->sigmas;
    task->core_reuse_interval=1;
#define COPY(field) task->field=owner->field
    COPY(active_block_count);COPY(spatial_rope_scale);
    COPY(fused_mlp);COPY(nax_mlp);COPY(int8_mlp);COPY(int8_qkv);
    COPY(int8_attention_out);COPY(keep_bf16_qkv);COPY(keep_bf16_attention_out);
    COPY(keep_bf16_mlp);COPY(use_int8_row_fc2);COPY(bf16_final);
    COPY(use_slower_row_major_attention_output);COPY(use_slower_unfused_int8_inputs);
    COPY(use_slower_unfused_qkv_rope);COPY(use_slower_scalar_qkv_rms);
    COPY(use_slower_uncached_int8_scales);COPY(use_slower_dynamic_fc1_k);
    COPY(use_slower_grouped_quantizer);
#undef COPY
    memcpy(task->block_active,owner->block_active,sizeof(task->block_active));
    if(!copy_layout(task,layout,error,error_size) ||
       !validate_layout(task,same_condition,error,error_size) ||
       !h3_dit_begin_still_core_loan(task,owner,owner->weights,owner->gpu,
                                    error,error_size)) {
        h3_dit_free(task);return 0;
    }
    task->schedule=owner->schedule;
    task->refined_text=owner->refined_text;
    task->still_shared_text_schedule=1;
    /* Every activation/map/position tensor is freshly owned by this shape.
     * No token refiner, schedule precompute, weight store open, load_core or
     * GPU device/pipeline creation. Owner remains cached and untouched. */
    if(!prepare_rope(task,error,error_size) ||
       !prepare_maps(task,same_condition,error,error_size) ||
       !prepare_vsa_tiles(task,error,error_size) ||
       !prepare_projection_maps(task,error,error_size) ||
       !prepare_token_reduction_maps(task,error,error_size) ||
       !allocate_activations(task,error,error_size)) {
        if(!h3_dit_release_still_resident_task(&task)) *out=task;
        return 0;
    }
    *out=task;
    return 1;
}

/* One real video-only Euler transition. The public context checks cancel
 * before and after this call; GPU completion itself is not a timed wait. */
int h3_dit_still_resident_step(h3_dit *task,int step,float *latent,
                               size_t count,char *error,size_t error_size) {
    if(!task || !task->resident_loan_owner || !still_zero_audio(task) ||
       !latent || !count || count!=h3_dit_video_elements(task) ||
       count>SIZE_MAX/sizeof(float) || step<0 || step>=task->sigmas.steps) {
        fail(error,error_size,"invalid resident still step");return 0;
    }
    for(size_t i=0;i<count;i++) if(!isfinite(latent[i])) {
        fail(error,error_size,"nonfinite still input");return 0;
    }
    float *velocity=malloc(count*sizeof(*velocity));
    if(!velocity){fail(error,error_size,"still velocity allocation");return 0;}
    int ok=h3_dit_forward(task,step,latent,NULL,velocity,NULL,error,error_size);
    for(size_t i=0;ok && i<count;i++) if(!isfinite(velocity[i])) ok=0;
    if(ok) ok=h3_euler_velocity_step(latent,velocity,count,
                                      task->sigmas.video[step],
                                      task->sigmas.video[step+1]);
    for(size_t i=0;ok && i<count;i++) if(!isfinite(latent[i])) ok=0;
    free(velocity);
    if(!ok && error && error_size && !error[0])
        fail(error,error_size,"resident still step failed");
    return ok;
}
