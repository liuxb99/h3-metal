/* Actual host layout test; native Mac Accelerate link required.
 * No GPU/weights/model/service. Candidate not run in this stage. */
#include "../../h3_host.h"
#include <stdio.h>
#define R(x) do{if(!(x)){fprintf(stderr,"host layout failure %d\n",__LINE__);return 1;}}while(0)
int main(void){
    h3_temporal_shape a=h3_temporal(22),b=h3_temporal(124);
    R(a.frame_count==22 && a.video_t==7 && a.audio_t==37);
    R(b.frame_count==124 && b.video_t==37 && b.audio_t==207);
    h3_temporal_shape still=h3_temporal(1);
    h3_layout_spec s={0};h3_layout l={0};char error[256]={0};
    s.text_len=33;s.latent_t=1;s.latent_h=48;s.latent_w=84;s.frame_count=1;
#if defined(H3_EXPERIMENTAL_STILL_TASK_LOAN)
    R(still.frame_count==1 && still.video_t==1 && still.audio_t==0);
    R(h3_layout_build(&s,&l,error,sizeof(error)));
    R(l.segment_count==2 && l.seq_len==1041 && l.img_target_rows==1008 &&
      !l.audio_cond_rows && !l.audio_target_rows && !l.img_cond_rows);
    R(l.segments[0].kind==H3_SEG_TEXT && l.segments[0].start==0 &&
      l.segments[0].stop==33 && l.segments[1].kind==H3_SEG_VIDEO &&
      l.segments[1].start==33 && l.segments[1].stop==1041);
    R(l.positions[33].t==33.0 && l.positions[1040].t==33.0);
    h3_layout_free(&l);
    s.audio_t=1;
    R(!h3_layout_build(&s,&l,error,sizeof(error)) && !l.seq_len);
    s.audio_t=0;s.latent_t=2;
    R(!h3_layout_build(&s,&l,error,sizeof(error)) && !l.seq_len);
    s.latent_t=1;int key=0;s.keyframes=&key;s.keyframe_count=1;
    R(!h3_layout_build(&s,&l,error,sizeof(error)) && !l.seq_len);
#else
    R(still.frame_count==5 && still.video_t==2);
    R(!h3_layout_build(&s,&l,error,sizeof(error)));
#endif
    puts("host geometry/layout only; no GPU or model");
    return 0;
}
