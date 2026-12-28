/* Own synthetic 4-byte tensor, no model and no Metal. */
#include "../../h3_safetensors.h"
#include "h3_still_trace.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv) {
    assert(argc==2);
    const char json[]="{\"tiny\":{\"dtype\":\"U8\",\"shape\":[4],\"data_offsets\":[0,4]}}";
    unsigned char length[8]={sizeof(json)-1,0,0,0,0,0,0,0};
    const unsigned char values[4]={3,7,19,251};
    FILE *f=fopen(argv[1],"wb");assert(f);
    assert(fwrite(length,1,sizeof(length),f)==sizeof(length));
    assert(fwrite(json,1,sizeof(json)-1,f)==sizeof(json)-1);
    assert(fwrite(values,1,4,f)==4);assert(fclose(f)==0);
    h3_still_counters a,b,c;
    h3_still_trace_snapshot(&a);
    h3_st_header header={0};char error[256]={0};
    assert(h3_st_read_header(argv[1],&header,error,sizeof(error)));
    h3_still_trace_snapshot(&b);
    for(unsigned i=0;i<H3_TRACE_COUNT;i++){
        uint64_t want=(i==H3_TRACE_HEADER_READ || i==H3_TRACE_FILE_OPEN)?1:
                      i==H3_TRACE_PREAD?2:0;
        assert(b.v[i]-a.v[i]==want);
    }
    const h3_st_tensor *t=h3_st_find(&header,"tiny");assert(t);
    unsigned char data[4]={0};
    assert(h3_st_read_data(&header,t,data,4,error,sizeof(error)));
    assert(!memcmp(data,values,4));
    h3_still_trace_snapshot(&c);
    for(unsigned i=0;i<H3_TRACE_COUNT;i++) {
        uint64_t want=(i==H3_TRACE_HOST_PAYLOAD || i==H3_TRACE_FILE_OPEN ||
                       i==H3_TRACE_PREAD)?1:0;
        assert(c.v[i]-b.v[i]==want);
    }
    h3_st_free_header(&header);
    puts("native synthetic safetensors header/payload counter deltas exact");
    return 0;
}
