#include "h3_still_contract.h"
#include <stdio.h>

#define REQUIRE(x) do { if (!(x)) { \
    fprintf(stderr, "still contract failure at line %d\n", __LINE__); \
    return 1; } } while (0)
static int rejected(h3_still_geometry_request r) {
    h3_still_geometry g = {0};
    g.runtime_available = 1;
    return !h3_still_plan_geometry(&r,&g) && !g.runtime_available &&
        !g.output_frames && !g.latent_elements && !g.rgb8_bytes;
}
int main(void) {
    h3_still_geometry_request r={0};
    h3_still_geometry g={0};
    r.width=1344; r.height=768; r.requested_frames=1;
    REQUIRE(h3_still_plan_geometry(&r,&g));
    REQUIRE(g.width==1344 && g.height==768 && g.output_frames==1);
    REQUIRE(g.latent_t==1 && g.latent_w==84 && g.latent_h==48);
    REQUIRE(g.latent_channels==24 && g.audio_t==0);
    REQUIRE(g.latent_elements==96768 && g.rgb8_bytes==3096576);
    REQUIRE(g.reference_still_repeat_t==5 && g.reference_keep_frame==3);
    REQUIRE(!g.runtime_available);
    r.width=512; r.height=288;
    REQUIRE(h3_still_plan_geometry(&r,&g));
    REQUIRE(g.latent_elements==13824 && g.rgb8_bytes==442368);
    const int frames[]={0,2,5,22,124};
    for (unsigned i=0;i<sizeof(frames)/sizeof(frames[0]);++i) {
        r.requested_frames=frames[i]; REQUIRE(rejected(r));
    }
    r.requested_frames=1;
    r.requested_audio=1; REQUIRE(rejected(r)); r.requested_audio=0;
    r.reference_count=1; REQUIRE(rejected(r)); r.reference_count=0;
    r.has_guide=1; REQUIRE(rejected(r)); r.has_guide=0;
    r.has_first_frame=1; REQUIRE(rejected(r)); r.has_first_frame=0;
    r.has_last_frame=1; REQUIRE(rejected(r)); r.has_last_frame=0;
    r.render_width=256; r.render_height=144; REQUIRE(rejected(r));
    r.render_width=0; r.render_height=0;
    r.width=513; REQUIRE(rejected(r)); r.width=-32; REQUIRE(rejected(r));
    r.width=4096; r.height=4096; REQUIRE(rejected(r));
    REQUIRE(!h3_still_plan_geometry(NULL,&g) && !g.output_frames);
    REQUIRE(!h3_still_plan_geometry(&r,NULL));
    puts("pure still geometry contract only; runtime NOT_VERIFIED");
    return 0;
}
