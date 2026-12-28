/* Future Director-admitted real model trial. NEVER part of make test.
 * Compile-only is allowed; explicit model/GPU authorization required.
 * Native decoded RGB video arms, no MP4 or PCM output. */
#include "../../h3_internal.h"
#include "h3_still_trace.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifndef H3_STILL_TRACE
#error "This harness requires all three experimental macros"
#endif
enum { W=512,H=288,FRAME_BYTES=W*H*3,VIDEO_FRAMES=22,VIDEO_BYTES=FRAME_BYTES*VIDEO_FRAMES };
typedef struct {
    unsigned frames,mode,mismatch,cancel_seen;
    int fd;
    unsigned char *baseline;
    int compare;
} witness;
static int write_all(int fd,const unsigned char *p,size_t n) {
    while(n) {
        ssize_t k=write(fd,p,n);
        if(k<0 && errno==EINTR) continue;
        if(k<=0) return 0;
        p+=(size_t)k;n-=(size_t)k;
    }
    return 1;
}
static int frame(const h3_frame *f,void *opaque) {
    witness *w=opaque;
    if(!f || f->width!=W || f->height!=H || f->stride!=W*3 ||
       !f->rgb || f->denoise_step!=-1 || f->frame_index!=(int)w->frames ||
       f->frame_count!=(int)w->mode || w->frames>=w->mode) return 1;
    size_t off=(size_t)w->frames*FRAME_BYTES;
    if(w->baseline) {
        if(w->compare) { if(memcmp(w->baseline+off,f->rgb,FRAME_BYTES))w->mismatch=1; }
        else memcpy(w->baseline+off,f->rgb,FRAME_BYTES);
    }
    if(!write_all(w->fd,f->rgb,FRAME_BYTES))return 1;
    ++w->frames;return 0;
}
static int progress(const char *phase,int completed,int total,void *opaque) {
    (void)opaque;fprintf(stderr,"%s %d/%d\n",phase,completed,total);return 0;
}
static int cancel_prepare(const char *phase,int completed,int total,void *opaque) {
    (void)completed;(void)total;witness *w=opaque;
    if(strcmp(phase,"resident still prepare"))return 0;
    w->cancel_seen++;return 1;
}
typedef struct {h3_still_owner_identity dit,vae;} owners;
static int owner(h3_ctx *c,owners *o) {
    return !c->pending_still_task && h3_still_dit_identity(c->dit,&o->dit) &&
           h3_still_decoder_identity(c->video_decoder,&o->vae);
}
static int owner_same(h3_ctx *c,const owners *expected) {
    owners actual={0};
    return owner(c,&actual) && !memcmp(&actual,expected,sizeof(actual));
}
static int noexist(const char *p) {struct stat st;return lstat(p,&st)!=0 && errno==ENOENT;}
static int newfile(const char *p) {return open(p,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);}
static int seal_file(int *fd,size_t n) {
    struct stat st;
    int ok=*fd>=0 && !fstat(*fd,&st) && S_ISREG(st.st_mode) &&
        (uint64_t)st.st_size==n && !fsync(*fd);
    if(*fd>=0 && close(*fd)!=0)ok=0;
    *fd=-1;return ok;
}
static unsigned char *read_png(const char *p,size_t *n) {
    *n=0;int fd=open(p,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return NULL;
    struct stat st;
    if(fstat(fd,&st)!=0 || !S_ISREG(st.st_mode) || st.st_size<8 ||
       st.st_size>4*(FRAME_BYTES+H)) {close(fd);return NULL;}
    size_t count=(size_t)st.st_size,off=0;
    unsigned char *b=malloc(count);
    if(!b){close(fd);return NULL;}
    while(off<count) {
        ssize_t k=read(fd,b+off,count-off);
        if(k<0 && errno==EINTR)continue;
        if(k<=0)break;
        off+=(size_t)k;
    }
    unsigned char end;ssize_t eof=read(fd,&end,1);
    int closed=close(fd);
    if(off!=count || eof!=0 || closed!=0){free(b);return NULL;}
    *n=count;return b;
}
static double now(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)!=0)return -1;
    return (double)t.tv_sec+(double)t.tv_nsec/1.0e9;
}
static int result_ok(const h3_result *r,int frames,int fps,int rate) {
    return r && r->width==W && r->height==H && r->frames==frames &&
           r->fps==fps && r->sample_rate==rate && r->seed==42;
}
static void counters(const char *name,const h3_still_counters *a,const h3_still_counters *b) {
    printf("%s checkpoints",name);
    for(unsigned i=0;i<H3_TRACE_COUNT;++i)
        printf(" %u:%llu",i,(unsigned long long)(b->v[i]-a->v[i]));
    putchar('\n');fflush(stdout);
}
static int zero_delta(const h3_still_counters *a,const h3_still_counters *b) {
    return !memcmp(a,b,sizeof(*a));
}
extern char **environ;
int main(int argc,char **argv) {
    if(argc!=3 || !getenv("H3_VAE_TILE_PIXELS") || strcmp(getenv("H3_VAE_TILE_PIXELS"),"256")) {
        fprintf(stderr,"usage: admitted-trial EXISTING_MODEL_ROOT NEW_PRIVATE_DIR; H3_VAE_TILE_PIXELS=256 required\n");return 2;
    }
    for(char **e=environ;*e;++e) if(!strncmp(*e,"H3_",3) &&
        strcmp(*e,"H3_VAE_TILE_PIXELS=256")) {
        fprintf(stderr,"unexpected H3 environment override\n");return 2;
    }
    struct stat dir;
    if(lstat(argv[2],&dir)!=0 || !S_ISDIR(dir.st_mode) || (dir.st_mode&077)!=0 ||
        dir.st_uid!=geteuid() || strlen(argv[2])>3000)return 2;
    char paths[4][4096];
    const char *names[]={"before.rgb","still.rgb","after.rgb","still.png"};
    for(unsigned i=0;i<4;++i) {
        if(snprintf(paths[i],sizeof(paths[i]),"%s/%s",argv[2],names[i])<0 ||
           !noexist(paths[i]))return 2;
    }
    unsigned char *baseline=malloc(VIDEO_BYTES),*png_before=NULL,*png_after=NULL;
    if(!baseline)return 1;
    size_t pn=0,qn=0;int rc=1;
    h3_ctx *c=NULL;h3_result *r=NULL;
    witness a={0,VIDEO_FRAMES,0,0,-1,baseline,0};
    witness b={0,1,0,0,-1,NULL,0};
    witness z={0,VIDEO_FRAMES,0,0,-1,baseline,1};
    h3_still_counters initial,after_first,after_cancel,after_still,after_collision,after_last;
    owners held={0};
    /* Existing model path only, metadata first. The first video lazy-loads. */
    const char *prompt="A small amber paper lantern on a dark wooden table, rain beyond the window, steady camera.";
    c=h3_load_dir(argv[1]);if(!c)goto done;
    h3_cache_set_enabled(c,1);
    h3_params p=H3_PARAMS_DEFAULT;
    p.width=W;p.height=H;p.frames=VIDEO_FRAMES;p.steps=2;p.seed=42;
    p.on_frame=frame;p.on_progress=progress;p.callback_opaque=&a;
    a.fd=newfile(paths[0]);if(a.fd<0)goto done;
    h3_still_trace_snapshot(&initial);
    double t0=now();r=h3_generate(c,prompt,&p);double t1=now();
    h3_still_trace_snapshot(&after_first);counters("video_before",&initial,&after_first);
    if(!r || r->sample_rate<=0)goto done;
    int fps=r->fps,rate=r->sample_rate;
    if(fps!=24 || !result_ok(r,VIDEO_FRAMES,24,rate) || a.frames!=VIDEO_FRAMES ||
       t0<0 || t1<t0 || !seal_file(&a.fd,VIDEO_BYTES) || !owner(c,&held) ||
       after_first.v[H3_TRACE_CORE_LOAD]-initial.v[H3_TRACE_CORE_LOAD]!=1 ||
       after_first.v[H3_TRACE_VIDEO_DEC_LOAD]-initial.v[H3_TRACE_VIDEO_DEC_LOAD]!=1)goto done;
    printf("before frames=%d width=%d height=%d fps=%d sample_rate=%d seed=%llu seconds=%.6f\n",
        r->frames,r->width,r->height,r->fps,r->sample_rate,(unsigned long long)r->seed,t1-t0);
    h3_result_free(r);r=NULL;
    p.frames=1;p.callback_opaque=&b;p.output_path=paths[3];p.on_progress=cancel_prepare;
    r=h3_generate(c,prompt,&p);
    h3_still_trace_snapshot(&after_cancel);
    if(r || b.cancel_seen!=1 || b.frames || !strstr(h3_last_error(c),"generation cancelled during resident still prepare") ||
       !owner_same(c,&held) || !noexist(paths[3]) || !zero_delta(&after_first,&after_cancel))goto done;
    b.fd=newfile(paths[1]);if(b.fd<0)goto done;
    p.on_progress=progress;t0=now();r=h3_generate(c,prompt,&p);t1=now();
    h3_still_trace_snapshot(&after_still);counters("still",&after_cancel,&after_still);
    if(!result_ok(r,1,0,0) || b.frames!=1 || t0<0 || t1<t0 ||
       !seal_file(&b.fd,FRAME_BYTES) || !owner_same(c,&held) ||
       !zero_delta(&after_cancel,&after_still))goto done;
    printf("still frames=%d width=%d height=%d fps=%d sample_rate=%d seed=%llu seconds=%.6f\n",
        r->frames,r->width,r->height,r->fps,r->sample_rate,(unsigned long long)r->seed,t1-t0);
    h3_result_free(r);r=NULL;
    png_before=read_png(paths[3],&pn);if(!png_before)goto done;
    r=h3_generate(c,prompt,&p);h3_still_trace_snapshot(&after_collision);
    png_after=read_png(paths[3],&qn);
    if(r || b.frames!=1 || !strstr(h3_last_error(c),"new .png path") ||
       !owner_same(c,&held) || !zero_delta(&after_still,&after_collision) ||
       !png_after || pn!=qn || memcmp(png_before,png_after,pn))goto done;
    printf("cancel exact phase once; collision unchanged PNG %zu bytes; no callback or checkpoint load\n",pn);
    p.frames=VIDEO_FRAMES;p.output_path=NULL;p.callback_opaque=&z;
    z.fd=newfile(paths[2]);if(z.fd<0)goto done;
    t0=now();r=h3_generate(c,prompt,&p);t1=now();
    h3_still_trace_snapshot(&after_last);counters("video_after",&after_collision,&after_last);
    if(!result_ok(r,VIDEO_FRAMES,fps,rate) || z.frames!=VIDEO_FRAMES ||
       t0<0 || t1<t0 || !seal_file(&z.fd,VIDEO_BYTES) || !owner_same(c,&held) ||
       after_last.v[H3_TRACE_CORE_LOAD]!=after_collision.v[H3_TRACE_CORE_LOAD] ||
       after_last.v[H3_TRACE_VIDEO_DEC_LOAD]!=after_collision.v[H3_TRACE_VIDEO_DEC_LOAD])goto done;
    printf("after frames=%d width=%d height=%d fps=%d sample_rate=%d seed=%llu seconds=%.6f\n",
        r->frames,r->width,r->height,r->fps,r->sample_rate,(unsigned long long)r->seed,t1-t0);
    printf("native owner creation serials DiT=%llu VAE=%llu; terminal idle; raw parity=%s\n",
        (unsigned long long)held.dit.native_load_serial,
        (unsigned long long)held.vae.native_load_serial,z.mismatch?"FAIL":"PASS");
    if(z.mismatch)goto done;
    printf("22/1/22 native RGB receipts ready; independent PNG decode/raw SHA and GPU admission evidence still required; PCM/MP4 NOT_VERIFIED\n");
    rc=0;
done:
    if(rc)fprintf(stderr,"trial failed: %s\n",c?h3_last_error(c):"allocation/model metadata");
    h3_result_free(r);
    if(a.fd>=0)close(a.fd);
    if(b.fd>=0)close(b.fd);
    if(z.fd>=0)close(z.fd);
    free(baseline);free(png_before);free(png_after);
    /* Never force free if pending GPU fence is unresolved. */
    h3_free(c);
    return rc;
}
