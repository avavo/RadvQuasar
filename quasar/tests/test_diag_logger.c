#include "util/quasar_diag.h"
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void *worker(void *value)
{
    uintptr_t thread=(uintptr_t)value;
    for(unsigned i=0;i<100;i++)quasar_diag_record("selftest.event","worker=%lu index=%u",(unsigned long)thread,i);
    return NULL;
}

int main(int argc, char **argv)
{
    bool disabled=argc==2 && !strcmp(argv[1],"disabled");
    errno=E2BIG;
    if(quasar_diag_enabled()==disabled || errno!=E2BIG)return 1;
    uint64_t start=quasar_diag_begin("selftest.begin","synthetic=1 gpu_tested=0");
    if(errno!=E2BIG)return 2;
    pthread_t threads[4];
    for(uintptr_t i=0;i<4;i++)if(pthread_create(&threads[i],NULL,worker,(void*)i))return 3;
    for(unsigned i=0;i<4;i++)if(pthread_join(threads[i],NULL))return 4;
    errno=E2BIG;
    quasar_diag_end("selftest.end",start,0,errno);
    if(errno!=E2BIG)return 5;
    quasar_diag_fault("selftest.synthetic",-1,EINVAL,"logger_only=1 gpu_tested=0");
    if(errno!=E2BIG)return 6;
    for(unsigned i=0;i<20;i++)quasar_diag_fault("selftest.rate_limit",-1,EINVAL,"index=%u synthetic=1",i);
    if(errno!=E2BIG)return 7;
    printf("diag_logger_selftest=PASS disabled=%u errno_preserved=1 threads=4 gpu_tested=0\n",disabled);
    return 0;
}
