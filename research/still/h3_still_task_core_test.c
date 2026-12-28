#include "h3_still_task_gate.h"
#include "h3_still_core_contract.h"
#include <stdio.h>
#define R(x) do {if(!(x)){fprintf(stderr,"gate failure line %d\n",__LINE__);return 1;}}while(0)
int main(void) {
    R(h3_still_task_check(22,"off")==H3_STILL_TASK_DEFER_VIDEO);
    R(h3_still_task_check(124,NULL)==H3_STILL_TASK_DEFER_VIDEO);
    R(h3_still_task_check(56,NULL)==H3_STILL_TASK_DEFER_VIDEO);
    R(h3_still_task_check(1,"off")==H3_STILL_TASK_BLOCKED);
    R(h3_still_task_check(1,NULL)==H3_STILL_TASK_BLOCKED);
    R(h3_still_task_check(1,"on")==H3_STILL_TASK_BAD_OPTION);
    R(h3_still_task_check(22,"auto")==H3_STILL_TASK_BAD_OPTION);
    int store,gpu,other;
    const uint64_t full=(UINT64_C(1)<<50)-1;
    h3_still_core_contract donor={&store,&gpu,full,7,900,0,0};
    h3_still_core_contract task=donor;task.sequence=128;
    R(h3_still_can_loan_core(&donor,&task));
    task.sequence=127;R(!h3_still_can_loan_core(&donor,&task));
    task=donor;task.weights=&other;R(!h3_still_can_loan_core(&donor,&task));
    task=donor;task.gpu=&other;R(!h3_still_can_loan_core(&donor,&task));
    task=donor;task.quant_flags^=1;R(!h3_still_can_loan_core(&donor,&task));
    task=donor;task.active_mask^=1;R(!h3_still_can_loan_core(&donor,&task));
    task=donor;task.sequence=0;R(!h3_still_can_loan_core(&donor,&task));
    task=donor;task.streaming=1;R(!h3_still_can_loan_core(&donor,&task));
    task=donor;task.loan_live=1;R(!h3_still_can_loan_core(&donor,&task));
    task=donor;donor.loan_live=1;R(!h3_still_can_loan_core(&donor,&task));
    donor.loan_live=0;R(h3_still_can_loan_core(&donor,&task));
    R(!h3_still_can_loan_core(NULL,&task));
    puts("task-local compatibility and resident core preflight PASS; still generation BLOCKED");
    return 0;
}
