#define _POSIX_C_SOURCE 200809L
#include "quasar_aco_telemetry.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static void *worker(void *arg) {
 uintptr_t id=(uintptr_t)arg; uint32_t code[8]={(uint32_t)id,1,2,3,4,5,6,7};
 for(unsigned i=0;i<100;i++){quasar_aco_telemetry_begin((unsigned)(id%16));quasar_aco_telemetry_record(32,64,32,sizeof(code),0,0,code,sizeof(code));}
 return NULL;
}
int main(void){pthread_t t[8];for(uintptr_t i=0;i<8;i++)if(pthread_create(&t[i],NULL,worker,(void*)i))return 2;for(unsigned i=0;i<8;i++)pthread_join(t[i],NULL);return 0;}
