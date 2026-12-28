/* Included only at the end of h3_video_vae.c under
 * H3_EXPERIMENTAL_STILL_VAE5. This separate 5-token context intentionally
 * reuses the existing MIT Metal tensor/weight helpers in that translation
 * unit, not TELA CUDA source. No caller, no cache, no output publication.
 * CPU/native equivalence and licensed exact weights remain HOLD. */
#include "h3_still_vae5_candidate.h"
#include "h3_still_reference.h"

static int still5_prepare_input(vae_context *v,const h3_still_tile_shape *s,
    const float *normalized,size_t count,const float *mean,const float *std,
    char *error,size_t error_size) {
    float *rows=malloc(s->padded_floats*sizeof(*rows));
    if (!rows) { fail(error,error_size,"still5 input allocation"); return 0; }
    int ok=h3_still_pad_reference(1,s->latent_h,s->latent_w,
                                  normalized,count,rows,s->padded_floats);
    for (size_t c=0;c<H3_STILL_C && ok;++c)
        if (!isfinite(mean[c]) || !isfinite(std[c]) || std[c]<=0.0f) ok=0;
    for (size_t n=0;n<s->padded_floats && ok;++n) {
        size_t c=n%H3_STILL_C;
        rows[n]=rows[n]*std[c]+mean[c];
        if (!isfinite(rows[n])) ok=0;
    }
    if (ok) v->latent=h3_gpu_tensor_from_f32(v->gpu,rows,s->padded_floats);
    free(rows);
    if (!ok || !v->latent) {
        fail(error,error_size,"still5 finite input/normalization/upload failed");
        return 0;
    }
    return 1;
}

/* Independent 5-token temporal coordinate; matches the existing Metal
 * intra-tile spatial/frequency formula with T explicitly 5. Keep suffix
 * identity, not the existing video seven-token RoPE buffer. */
static int still5_prepare_rope(vae_context *v,char *error,size_t error_size) {
    size_t n=(size_t)v->sequence*ROPE_HALF;
    float *cs=malloc(n*sizeof(*cs)),*sn=malloc(n*sizeof(*sn));
    if (!cs || !sn) {
        free(cs);free(sn);fail(error,error_size,"still5 RoPE allocation");return 0;
    }
    for(size_t i=0;i<n;++i){cs[i]=1.0f;sn[i]=0.0f;}
    size_t row=0;
    for(int t=0;t<H3_STILL_PAD_T;++t)
        for(int y=0;y<v->latent_h;++y)
            for(int x=0;x<v->latent_w;++x,++row) {
                float coords[3]={
                    2.0f*((t+0.5f)/H3_STILL_PAD_T)-1.0f,
                    2.0f*((y+0.5f)/v->latent_h)-1.0f,
                    2.0f*((x+0.5f)/v->latent_w)-1.0f};
                for(size_t a=0;a<3;++a)
                    for(size_t f=0;f<8;++f) {
                        float inv=1.0f/powf(100.0f,(float)f*0.125f);
                        float angle=2.0f*3.14159265358979323846f*coords[a]*inv;
                        size_t k=row*ROPE_HALF+a*8+f;
                        cs[k]=cosf(angle);sn[k]=sinf(angle);
                    }
            }
    if (row!=v->patches) {
        free(cs);free(sn);fail(error,error_size,"still5 RoPE shape");return 0;
    }
    v->rope_cos=h3_gpu_tensor_from_f32(v->gpu,cs,n);
    v->rope_sin=h3_gpu_tensor_from_f32(v->gpu,sn,n);
    free(cs);free(sn);
    if (!v->rope_cos || !v->rope_sin) {
        fail(error,error_size,"still5 RoPE upload");return 0;
    }
    return 1;
}

static int still5_keep_output(vae_context *v,const h3_still_tile_shape *s,
    h3_video_frames *out,char *error,size_t error_size) {
    float *rows=malloc(s->projected_floats*sizeof(*rows));
    float *rgb=malloc(s->output_rgb_floats*sizeof(*rgb));
    int ok=rows && rgb && h3_gpu_tensor_read_f32(v->projected,rows,s->projected_floats)
        && h3_still_keep_reference(1,s->latent_h,s->latent_w,
                  rows,s->projected_floats,rgb,s->output_rgb_floats);
    free(rows);
    /* Same explicit RGB denormalization from existing MIT Metal decoder,
     * but only the single retained image. Reject nonfinite before publish. */
    static const float rgb_mean[3]={0.485f,0.456f,0.406f};
    static const float rgb_std[3]={0.229f,0.224f,0.225f};
    for(size_t n=0;n<s->output_rgb_floats && ok;++n) {
        size_t c=n%3;
        float x=rgb[n]*rgb_std[c]+rgb_mean[c];
        if (!isfinite(x)) {ok=0;break;}
        rgb[n]=x<0.0f?0.0f:(x>1.0f?1.0f:x);
    }
    if (!ok) {
        free(rgb);fail(error,error_size,"still5 projected output invalid");return 0;
    }
    out->frames=1;out->height=s->latent_h*SPATIAL_RATIO;
    out->width=s->latent_w*SPATIAL_RATIO;out->rgb=rgb;
    return 1;
}

int h3_still_vae5_decode_tile_experimental(
    const char *weight_directory,const char *shader_source_path,
    const float *normalized_latent,size_t normalized_count,
    int latent_t,int latent_h,int latent_w,
    h3_video_frames *output,char *error,size_t error_size) {
    if (output) memset(output,0,sizeof(*output));
    if (error && error_size) error[0]='\0';
    h3_still_tile_shape s;
    if (!output || !weight_directory || !*weight_directory ||
        !shader_source_path || !*shader_source_path || !normalized_latent ||
        !h3_still_tile_plan(latent_t,latent_h,latent_w,&s) ||
        latent_h<2 || latent_w<2 || latent_h%2 || latent_w%2 ||
        normalized_count!=s.input_floats ||
        LATENT_CHANNELS!=H3_STILL_C || OUTPUT_PATCH!=H3_STILL_PROJ ||
        SUFFIX!=H3_STILL_SUFFIX || ROPE_HALF!=24 || SPATIAL_RATIO!=16) {
        fail(error,error_size,"still5 requires exact T1 single <=256px even latent tile");
        return 0;
    }
    for(size_t i=0;i<normalized_count;++i)
        if (!isfinite(normalized_latent[i])) {
            fail(error,error_size,"still5 nonfinite latent");return 0;
        }
    float mean[LATENT_CHANNELS],std[LATENT_CHANNELS];
    if (!load_latent_normalization(weight_directory,mean,std,error,error_size))
        return 0;
    for(size_t i=0;i<LATENT_CHANNELS;++i)
        if (!isfinite(mean[i]) || !isfinite(std[i]) || std[i]<=0.0f) {
            fail(error,error_size,"still5 nonfinite normalization");return 0;
        }
    /* Existing low-level weight loader: caller must separately verify
     * exact checkpoint SHA, backend admission and authority. No model/DiT
     * selection, cache, fallback, auto-size or environment change here. */
    vae_context v={0};
    v.latent_h=latent_h;v.latent_w=latent_w;
    v.latent_t=1;v.output_frames=1;
    v.patches=(uint32_t)s.padded_rows;v.sequence=(uint32_t)s.projected_rows;
    v.weights=h3_weight_store_open(weight_directory,error,error_size);
    if (v.weights) v.gpu=h3_gpu_create(shader_source_path,error,error_size);
    if (v.gpu) h3_gpu_profile_set_label(v.gpu,"experimental still5 video VAE tile");
    int ok=v.weights && v.gpu &&
        load_input_weights(&v,error,error_size) &&
        still5_prepare_input(&v,&s,normalized_latent,normalized_count,mean,std,error,error_size) &&
        still5_prepare_rope(&v,error,error_size) &&
        allocate_activations(&v,error,error_size) &&
        run_decoder(&v,NULL,NULL,error,error_size) &&
        still5_keep_output(&v,&s,output,error,error_size);
    cleanup(&v);
    if (!ok) h3_video_frames_free(output);
    return ok;
}

#if defined(H3_EXPERIMENTAL_STILL_TASK_LOAN)
/* Full canvas still decode from the already resident video decoder. No
 * h3_weight_store_open, h3_gpu_create or load_* weights; cache owner retains
 * its original seven-token buffers and every immutable native weight. */
int h3_still_vae5_release_pending(h3_video_vae_decoder *decoder) {
    if(!decoder || !decoder->pending_still) return 1;
    vae_context *v=decoder->pending_still;
    if(!h3_gpu_task_quiesce(v->gpu)) return 0;
    memset(v->blocks,0,sizeof(v->blocks));
#define DETACH(field) v->field=NULL
    DETACH(post_w);DETACH(post_b);DETACH(embed_w);DETACH(embed_b);
    DETACH(registers);DETACH(norm_out_w);DETACH(norm_out_b);DETACH(proj_w);DETACH(proj_b);
    DETACH(weights);DETACH(gpu);
#undef DETACH
    cleanup(v);free(v);
    decoder->pending_still=NULL;
    return 1;
}

int h3_still_vae5_decode_resident(h3_video_vae_decoder *decoder,
    const float *normalized_latent,size_t normalized_count,
    h3_video_frames *output,char *error,size_t error_size) {
    if(output) memset(output,0,sizeof(*output));
    if(error && error_size) error[0]='\0';
    if(!decoder || decoder->pending_still || !normalized_latent || !output) {
        fail(error,error_size,"resident still5 decoder unavailable");return 0;
    }
    vae_context *owner=&decoder->vae;
    int lh=decoder->latent_h,lw=decoder->latent_w;
    h3_still_tile_shape shape;
    int ny=decoder->y_axis.count,nx=decoder->x_axis.count;
    const char *bf16_env=getenv("H3_VAE_BF16");
    int bf16=bf16_env && *bf16_env && strcmp(bf16_env,"0")!=0;
    if(lh<2 || lw<2 || lh%2 || lw%2 || (uint64_t)lh*lw>4032 ||
       normalized_count!=(size_t)24*lh*lw ||
       !h3_still_tile_plan(1,owner->latent_h,owner->latent_w,&shape) ||
       owner->latent_t!=CHUNK_LATENT_TIME || owner->output_frames!=FIRST_CHUNK_FRAMES ||
       !owner->weights || !owner->gpu || !owner->post_w || !owner->post_b ||
       !owner->embed_w || !owner->embed_b || !owner->registers || !owner->norm_out_w ||
       !owner->norm_out_b || !owner->proj_w || !owner->proj_b ||
       bf16!=owner->bf16 || !h3_gpu_task_has_headroom(owner->gpu,UINT64_C(4)*1024*1024*1024) ||
       ny<1 || nx<1 || ny>256 || nx>256/ny ||
       !decoder->y_axis.starts || !decoder->x_axis.starts ||
       decoder->y_axis.length!=shape.latent_h*SPATIAL_RATIO ||
       decoder->x_axis.length!=shape.latent_w*SPATIAL_RATIO) {
        fail(error,error_size,"resident still5 exact shape/owner/precision mismatch");
        return 0;
    }
    for(size_t i=0;i<normalized_count;++i)
        if(!isfinite(normalized_latent[i])) {
            fail(error,error_size,"resident still5 nonfinite latent");return 0;
        }
    for(int c=0;c<LATENT_CHANNELS;++c)
        if(!isfinite(decoder->latent_mean[c]) || !isfinite(decoder->latent_std[c]) ||
           decoder->latent_std[c]<=0.0f) {
            fail(error,error_size,"resident still5 nonfinite normalization");return 0;
        }
    /* Validate complete tile bounds; reuse only the exact existing plan. */
    const tile_axis *axes[]={&decoder->y_axis,&decoder->x_axis};
    const int full[]={lh*SPATIAL_RATIO,lw*SPATIAL_RATIO};
    for(int k=0;k<2;++k){
        const tile_axis *a=axes[k];
        if((a->count>1 && !a->overlaps) || a->starts[0]!=0 ||
            a->length>full[k] || a->starts[a->count-1]!=full[k]-a->length){
            fail(error,error_size,"resident still5 tile coverage mismatch");return 0;
        }
        for(int i=0;i<a->count;++i) {
            if(a->starts[i]<0 || a->starts[i]>full[k]-a->length ||
               a->starts[i]%SPATIAL_RATIO || (i>0 &&
                (a->overlaps[i-1]<0 || a->overlaps[i-1]>=a->length ||
                 a->starts[i]!=a->starts[i-1]+a->length-a->overlaps[i-1]))) {
                fail(error,error_size,"resident still5 tile interval mismatch");return 0;
            }
        }
    }
    vae_context *v=calloc(1,sizeof(*v));
    float **tiles=calloc((size_t)ny*nx,sizeof(*tiles));
    if(!v || !tiles) {
        free(v);free(tiles);fail(error,error_size,"resident still5 task allocation");return 0;
    }
    v->latent_h=shape.latent_h;v->latent_w=shape.latent_w;
    v->bf16=owner->bf16;
    v->latent_t=1;v->output_frames=1;
    v->patches=(uint32_t)shape.padded_rows;v->sequence=(uint32_t)shape.projected_rows;
    decoder->pending_still=v;
#define LOAN(field) v->field=owner->field
    LOAN(gpu);LOAN(weights);LOAN(post_w);LOAN(post_b);LOAN(embed_w);LOAN(embed_b);
    LOAN(registers);LOAN(norm_out_w);LOAN(norm_out_b);LOAN(proj_w);LOAN(proj_b);
#undef LOAN
    memcpy(v->blocks,owner->blocks,sizeof(v->blocks));
    int ok=still5_prepare_rope(v,error,error_size) &&
        allocate_activations(v,error,error_size);
    for(int y=0;y<ny && ok;++y) for(int x=0;x<nx && ok;++x) {
        float *tile=extract_latent_tile(normalized_latent,1,lh,lw,0,
            decoder->y_axis.starts[y]/SPATIAL_RATIO,
            decoder->x_axis.starts[x]/SPATIAL_RATIO,
            1,shape.latent_h,shape.latent_w,error,error_size);
        if(!tile) {ok=0;break;}
        free_tensor(&v->latent);
        ok=still5_prepare_input(v,&shape,tile,shape.input_floats,
            decoder->latent_mean,decoder->latent_std,error,error_size);
        free(tile);
        h3_video_frames one={0};
        if(ok) ok=run_resident_tile(v,error,error_size) &&
                  still5_keep_output(v,&shape,&one,error,error_size);
        if(ok) tiles[(size_t)y*nx+x]=one.rgb;
    }
    if(ok) ok=stitch_tiles(tiles,&decoder->y_axis,&decoder->x_axis,1,
                           output,error,error_size);
    if(ok && (output->frames!=1 || output->width!=lw*SPATIAL_RATIO ||
              output->height!=lh*SPATIAL_RATIO)) ok=0;
    if(ok) for(size_t i=0;i<(size_t)output->width*output->height*3;++i)
        if(!isfinite(output->rgb[i])) {ok=0;break;}
    for(int i=0;i<ny*nx;++i) free(tiles[i]);
    free(tiles);
    if(!h3_still_vae5_release_pending(decoder)) {
        fail(error,error_size,"resident still5 command fence unavailable; owner retained");
        ok=0;
    }
    if(!ok) h3_video_frames_free(output);
    return ok;
}
#endif
