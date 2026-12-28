#ifndef H3_STILL_CORE_CONTRACT_H
#define H3_STILL_CORE_CONTRACT_H
#include <stdint.h>
/* Private, model-free compatibility. Owner identities are actual pointers
 * in the serial native request scope, never caller-controlled persistent
 * model IDs. The caller separately pins the immutable checkpoint. */
typedef struct {
    const void *weights,*gpu;
    uint64_t active_mask;
    uint32_t quant_flags,sequence;
    int streaming,loan_live;
} h3_still_core_contract;
static inline int h3_still_can_loan_core(const h3_still_core_contract *resident,
                                         const h3_still_core_contract *task) {
    const uint64_t full=(UINT64_C(1)<<50)-1;
    return resident && task && resident->weights && resident->gpu &&
        resident->weights==task->weights && resident->gpu==task->gpu &&
        resident->active_mask==full && task->active_mask==full &&
        resident->quant_flags==task->quant_flags &&
        resident->sequence && task->sequence &&
        ((resident->sequence>=128)==(task->sequence>=128)) &&
        !resident->streaming && !task->streaming &&
        !resident->loan_live && !task->loan_live;
}
#endif
