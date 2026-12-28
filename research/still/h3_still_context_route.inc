/* Included only in the explicit experimental resident-route build.
 * Caller holds the serial context gate; default executable never enables it.
 * All checkpoint reads/selection are intentionally absent. */
static int h3_still_publish_png(const char *path,const unsigned char *bytes,size_t n) {
    size_t len=strlen(path);
    if(len<4 || len>4000 || strcmp(path+len-4,".png")) return 0;
    char stage[4096];
    if(snprintf(stage,sizeof(stage),"%s.still-XXXXXX",path)<0) return 0;
    int fd=mkstemp(stage);
    if(fd<0) return 0;
    size_t offset=0;
    int ok=1;
    while(offset<n) {
        ssize_t got=write(fd,bytes+offset,n-offset);
        if(got<0 && errno==EINTR) continue;
        if(got<=0){ok=0;break;}
        offset+=(size_t)got;
    }
    if(ok && fsync(fd)!=0) ok=0;
    if(close(fd)!=0) ok=0;
    /* No overwrite, no deletion of a prior artifact. Keep private staging
     * file even on failure; caller can explicitly authorize cleanup. */
    if(ok && link(stage,path)!=0) ok=0;
    return ok;
}

static h3_result *h3_generate_still_owned(h3_ctx *ctx,const char *prompt,
                                         const h3_params *p) {
    ctx->error[0]=0;
    if(!prompt || !*prompt || !p || p->frames!=1 || !ctx->cache_enabled ||
       !ctx->dit || !ctx->video_decoder || !ctx->dit_key ||
       !ctx->dit_weights_key || !ctx->conditioning_key || !ctx->video_decoder_key ||
       ctx->conditioning_present || ctx->conditioning_reference_count ||
       ctx->conditioning_video_elements || ctx->conditioning_audio_elements ||
       !ctx->conditioning_values || !ctx->conditioning_tokens ||
       ctx->conditioning_tokens>2048 || ctx->conditioning_width!=H3_TEXT_HIDDEN_SIZE ||
       p->first_frame || p->last_frame || p->reference_count || p->references ||
       p->render_width || p->render_height || p->dit_layers!=50 || p->core_reuse!=1 ||
       p->token_reduction || p->ssd_streaming || p->fasth3 || p->preview_denoise ||
       p->denoise_reuse!=1 || p->steps<1 || p->steps>H3_MAX_STEPS ||
       p->width<32 || p->height<32 || p->width%32 || p->height%32 ||
       (uint64_t)p->width*p->height>UINT64_C(1344)*768 ||
       (!p->on_frame && (!p->output_path || !*p->output_path))) {
        h3_set_error(ctx,"resident still requires exact cached prompt-only FL2VA video owner and bounded same canvas");
        return NULL;
    }
    if(p->output_path && *p->output_path) {
        size_t n=strlen(p->output_path);
        struct stat st;
        if(n<4 || n>4000 || strcmp(p->output_path+n-4,".png") ||
           lstat(p->output_path,&st)==0 || errno!=ENOENT) {
            h3_set_error(ctx,"resident still output requires new .png path");return NULL;
        }
    }
    h3_result *result=NULL;
    float *latent=NULL;
    uint8_t *rgb=NULL,*png=NULL;
    size_t png_n=0;
    h3_layout layout={0};
    h3_video_frames image={0};
    char detail[512]={0};
    char *condition=h3_conditioning_key(prompt,p,p->width,p->height,0);
    char *prepared=NULL,*weights=NULL,*dit_path=NULL,*vae_path=NULL;
    h3_key decoder={0};
    int old_w=0,old_h=0,old_frames=0;
    int lh=p->height/16,lw=p->width/16;
    h3_generation_progress progress={ctx,p,0};
    h3_text_embedding text={0};
    if(!condition || strcmp(condition,ctx->conditioning_key) ||
       strncmp(ctx->dit_key,condition,strlen(condition)) ||
       sscanf(ctx->dit_key+strlen(condition),"|shape=%dx%dx%d",
              &old_w,&old_h,&old_frames)!=3 ||
       old_w!=p->width || old_h!=p->height || old_frames<5) {
        h3_set_error(ctx,"resident still exact cached conditioning/shape mismatch");goto done;
    }
    h3_params old=*p;old.frames=old_frames;
    prepared=h3_prepared_key(condition,&old,old_w,old_h);
    dit_path=h3_path(ctx->model_dir,"FL2VA/transformer");
    vae_path=h3_path(ctx->model_dir,"FL2VA/video_vae/source");
    if(dit_path) weights=h3_dit_weights_key(dit_path,&old,old_w,old_h);
    if(!prepared || !weights || !vae_path ||
       !h3_key_append(&decoder,"%s|%dx%d",vae_path,lh,lw) ||
       strcmp(prepared,ctx->dit_key) || strcmp(weights,ctx->dit_weights_key) ||
       strcmp(decoder.text,ctx->video_decoder_key)) {
        h3_set_error(ctx,"resident still exact prepared/weights/decoder key mismatch");goto done;
    }
    text.tokens=ctx->conditioning_tokens;text.width=ctx->conditioning_width;
    text.values=ctx->conditioning_values;text.tags=ctx->conditioning_tags;
    h3_layout_spec spec={(int)text.tokens,1,lh,lw,0,1,NULL,0,NULL,0};
    if(!h3_layout_build(&spec,&layout,detail,sizeof(detail))) goto fail;
    h3_progress_emit(&progress,"resident still prepare",0,1);
    if(progress.cancelled) goto done;
    if(!h3_dit_prepare_still_resident_task(ctx->dit,&text,&layout,1,p->steps,
        &ctx->pending_still_task,detail,sizeof(detail))) goto fail;
    size_t count=h3_dit_video_elements(ctx->pending_still_task);
    if(count!=24*(size_t)lh*lw) goto fail;
    latent=malloc(count*sizeof(*latent));
    if(!latent) goto fail;
    h3_rng rng;
    h3_rng_seed(&rng,p->seed);h3_rng_fill_normal(&rng,latent,count);
    for(int step=0;step<p->steps;++step) {
        h3_progress_emit(&progress,"resident still denoise",step,p->steps);
        if(progress.cancelled) goto done;
        if(!h3_dit_still_resident_step(ctx->pending_still_task,step,latent,count,
             detail,sizeof(detail))) goto fail;
    }
    h3_progress_emit(&progress,"resident still denoise",p->steps,p->steps);
    if(progress.cancelled) goto done;
    if(!h3_dit_release_still_resident_task(&ctx->pending_still_task)) goto fail;
    h3_progress_emit(&progress,"resident still video VAE",0,1);
    if(progress.cancelled) goto done;
    if(!h3_still_vae5_decode_resident(ctx->video_decoder,latent,count,
                                    &image,detail,sizeof(detail))) goto fail;
    h3_progress_emit(&progress,"resident still video VAE",1,1);
    if(progress.cancelled) goto done;
    if(image.frames!=1 || image.width!=p->width || image.height!=p->height || !image.rgb)
        goto fail;
    size_t rgb_n=(size_t)p->width*p->height*3;
    rgb=h3_rgb_f32_to_u8(image.rgb,rgb_n);
    if(!rgb) goto fail;
    if(p->on_frame) {
        h3_frame frame={p->width,p->height,p->width*3,rgb,0,1,-1,0};
        if(p->on_frame(&frame,p->callback_opaque)) {
            h3_set_error(ctx,"resident still callback cancelled");goto done;
        }
    }
    result=calloc(1,sizeof(*result));
    if(!result) goto fail;
    if(p->output_path && *p->output_path &&
       (!h3_still_png_rgb8(rgb,rgb_n,p->width,p->height,&png,&png_n) ||
        !h3_still_publish_png(p->output_path,png,png_n))) {
        free(result);result=NULL;goto fail;
    }
    result->width=p->width;result->height=p->height;result->frames=1;
    result->fps=0;result->sample_rate=0;result->seed=p->seed;
    goto done;
fail:
    h3_set_error(ctx,"resident still task failed: %s",detail[0]?detail:"task allocation, shape, fence or publication");
done:
    if(!h3_owner_quiesce(ctx)) {free(result);result=NULL;}
    free(condition);free(prepared);free(weights);free(dit_path);free(vae_path);
    free(decoder.text);h3_layout_free(&layout);
    free(latent);free(rgb);free(png);h3_video_frames_free(&image);
    return result;
}
