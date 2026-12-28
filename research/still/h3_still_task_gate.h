#ifndef H3_STILL_TASK_GATE_H
#define H3_STILL_TASK_GATE_H
/* Task-local compatibility, not an inference provider. No new model path
 * or persistent renderer options. Current Metal still runtime absent. */
#include <string.h>
typedef enum {
    H3_STILL_TASK_DEFER_VIDEO=0,
    H3_STILL_TASK_BLOCKED=1,
    H3_STILL_TASK_BAD_OPTION=2
} h3_still_task_status;
static inline h3_still_task_status h3_still_task_check(int frames,
    const char *image_vae_option) {
    if (image_vae_option && strcmp(image_vae_option,"off"))
        return H3_STILL_TASK_BAD_OPTION;
    if (frames==1) return H3_STILL_TASK_BLOCKED;
    return H3_STILL_TASK_DEFER_VIDEO;
}
#endif
