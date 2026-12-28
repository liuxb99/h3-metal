/* Future Director-admitted real model trial only. NEVER part of make test.
 * Compile-only is allowed; caller must explicitly authorize model/GPU run.
 * Video arms use existing native decoded-frame callback, not MP4 mux.
 * PNG is newly published by the exact same h3_context. */
#include "../../h3_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifndef H3_STILL_OWNER_GATE
#error "This harness requires the two experimental owner macros"
#endif
#ifndef H3_EXPERIMENTAL_STILL_RESIDENT_ROUTE
#error "This harness requires the experimental route"
#endif
typedef struct { unsigned frames; uint64_t checksum; int mode; } witness;
static int frame(const h3_frame *f,void *opaque) {
    witness *w=opaque;
    if(!f || f->width!=512 || f->height!=288 || f->stride!=512*3 ||
       !f->rgb || f->denoise_step!=-1 || f->frame_index!=(int)w->frames ||
       f->frame_count!=w->mode) return 1;
    for(size_t i=0;i<(size_t)f->stride*f->height;++i) {
        w->checksum^=f->rgb[i];w->checksum*=UINT64_C(1099511628211);
    }
    ++w->frames;
    return 0;
}
static int progress(const char *phase,int completed,int total,void *opaque) {
    (void)opaque;
    fprintf(stderr,"%s %d/%d\n",phase,completed,total);
    return 0;
}
static int cancel_prepare(const char *phase,int completed,int total,void *opaque) {
    (void)completed;(void)total;(void)opaque;
    return !strcmp(phase,"resident still prepare");
}
static int owner_same(h3_ctx *c,struct h3_dit *dit,struct h3_video_vae_decoder *vae) {
    return c->dit==dit && c->video_decoder==vae && !c->pending_still_task;
}
int main(int argc,char **argv) {
    if(argc!=3 || !getenv("H3_VAE_TILE_PIXELS") ||
       strcmp(getenv("H3_VAE_TILE_PIXELS"),"256")) {
        fprintf(stderr,"usage: admitted-trial EXISTING_MODEL_ROOT NEW.png; explicit tile=256 required\n");
        return 2;
    }
    /* Synthetic authored prompt; no user-private input. */
    const char *prompt="A small amber paper lantern on a dark wooden table, rain beyond the window, steady camera.";
    h3_ctx *c=h3_load_dir(argv[1]);
    if(!c){fprintf(stderr,"load metadata failed\n");return 1;}
    h3_cache_set_enabled(c,1);
    h3_params p=H3_PARAMS_DEFAULT;
    p.width=512;p.height=288;p.frames=22;p.steps=2;p.seed=42;
    witness a={0,UINT64_C(1469598103934665603),22};
    p.on_frame=frame;p.on_progress=progress;p.callback_opaque=&a;
    h3_result *r=h3_generate(c,prompt,&p);
    if(!r || r->frames!=22 || a.frames!=22 || !c->dit || !c->video_decoder)goto failed;
    h3_result_free(r);r=NULL;
    struct h3_dit *dit=c->dit;struct h3_video_vae_decoder *vae=c->video_decoder;
    p.frames=1;
    witness b={0,UINT64_C(1469598103934665603),1};
    p.callback_opaque=&b;p.output_path=argv[2];
    p.on_progress=cancel_prepare;
    if((r=h3_generate(c,prompt,&p)) || !owner_same(c,dit,vae))goto failed;
    struct stat st;
    if(stat(argv[2],&st)==0)goto failed;
    p.on_progress=progress;
    r=h3_generate(c,prompt,&p);
    if(!r || r->frames!=1 || r->sample_rate!=0 || b.frames!=1 ||
       !owner_same(c,dit,vae))goto failed;
    h3_result_free(r);r=NULL;
    if(stat(argv[2],&st)!=0 || st.st_size<=0)goto failed;
    if((r=h3_generate(c,prompt,&p)) || !owner_same(c,dit,vae))goto failed;
    p.frames=22;p.output_path=NULL;
    witness z={0,UINT64_C(1469598103934665603),22};
    p.callback_opaque=&z;
    r=h3_generate(c,prompt,&p);
    if(!r || r->frames!=22 || z.frames!=22 || !owner_same(c,dit,vae))goto failed;
    h3_result_free(r);
    printf("video=%u still=%u video=%u exact owner pointers retained; frame checksums %016llx %016llx %016llx\n",
       a.frames,b.frames,z.frames,(unsigned long long)a.checksum,
       (unsigned long long)b.checksum,(unsigned long long)z.checksum);
    h3_free(c);
    return 0;
failed:
    fprintf(stderr,"trial failed: %s\n",h3_last_error(c));
    h3_result_free(r);
    /* Retain owner until native fence succeeds. No forced cleanup. */
    h3_free(c);
    return 1;
}
