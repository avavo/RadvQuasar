/* SPDX-License-Identifier: MIT */
#include "quasar_native.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#define THREADS 8
#define EVENTS_PER_THREAD 1000
static struct quasar_native_context ctx;
static void *producer(void *arg) {
   uintptr_t n=(uintptr_t)arg;
   for (unsigned i=0;i<EVENTS_PER_THREAD;i++)
      quasar_native_resource_alloc(&ctx, n*EVENTS_PER_THREAD+i+1, 4096, 1);
   return NULL;
}
int main(void) {
   struct quasar_native_config bad={.api_version=99,.struct_size=sizeof(bad),.enabled=true};
   assert(quasar_native_init(&ctx,&bad)==QUASAR_NATIVE_INVALID);
   struct quasar_native_config cfg={.api_version=QUASAR_NATIVE_API_VERSION,.struct_size=sizeof(cfg),
      .enabled_modules=QUASAR_NATIVE_MODULE_ARTIFACT|QUASAR_NATIVE_MODULE_SCHEDULER|
                       QUASAR_NATIVE_MODULE_RESOURCE|QUASAR_NATIVE_MODULE_CONTROLLER,
      .event_capacity=QUASAR_NATIVE_EVENT_CAPACITY,.device_id=7,
      .capabilities=QUASAR_NATIVE_CAP_CACHE_OBSERVE|QUASAR_NATIVE_CAP_COMPILE_ADMISSION_OBSERVE|
                    QUASAR_NATIVE_CAP_RESOURCE_CORRELATION|QUASAR_NATIVE_CAP_ADVISORY_CONTROLLER,
      .enabled=true};
   assert(quasar_native_init(&ctx,&cfg)==QUASAR_NATIVE_OK);
   assert(quasar_native_capabilities(&ctx)==cfg.capabilities);
   quasar_native_artifact_lookup(&ctx,true,0x1234);
   quasar_native_artifact_lookup(&ctx,false,0x5678);
   quasar_native_artifact_insert(&ctx,true,0x1234);
   uint64_t task=quasar_native_task_begin(&ctx,1,0);
   assert(task!=0); quasar_native_task_end(&ctx,task,0,99);
   quasar_native_resource_create(&ctx,12,64,32);
   quasar_native_resource_destroy(&ctx,12);
   quasar_native_resource_alloc(&ctx,11,4096,2);
   quasar_native_resource_bind(&ctx,12,11,256,1024);
   quasar_native_resource_free(&ctx,11,4096);
   assert(quasar_native_controller_decision(&ctx,1,QNIL_ACTION_RECOMMENDATION,0,1)==QUASAR_NATIVE_OK);
   assert(quasar_native_controller_decision(&ctx,2,QNIL_ACTION_UNSUPPORTED,0,1)==QUASAR_NATIVE_INCOMPATIBLE);
   struct quasar_native_event ev; unsigned popped=0;
   while (quasar_native_event_pop(&ctx,&ev)==QUASAR_NATIVE_OK) { assert(ev.event_id!=0); assert(ev.timestamp_ns!=0); assert(ev.device_id==7); popped++; }
   assert(popped==12);
   pthread_t th[THREADS];
   for (uintptr_t i=0;i<THREADS;i++) assert(pthread_create(&th[i],NULL,producer,(void *)i)==0);
   for (unsigned i=0;i<THREADS;i++) pthread_join(th[i],NULL);
   unsigned drained=0; while (quasar_native_event_pop(&ctx,&ev)==QUASAR_NATIVE_OK) drained++;
   assert(drained<=QUASAR_NATIVE_EVENT_CAPACITY);
   assert(atomic_load(&ctx.dropped_events)>0);
   quasar_native_finish(&ctx);
   assert(quasar_native_capabilities(&ctx)==0);
   struct quasar_native_context disabled;
   cfg.enabled=false;
   assert(quasar_native_init(&disabled,&cfg)==QUASAR_NATIVE_OK);
   quasar_native_artifact_lookup(&disabled,true,1);
   quasar_native_resource_alloc(&disabled,1,1,1);
   assert(quasar_native_controller_decision(&disabled,1,QNIL_ACTION_RECOMMENDATION,0,0)==QUASAR_NATIVE_DISABLED);
   assert(quasar_native_event_pop(&disabled,&ev)==QUASAR_NATIVE_EMPTY);
   assert(atomic_load(&disabled.cache_hits)==0 && atomic_load(&disabled.resource_allocs)==0);
   quasar_native_finish(&disabled);
   puts("QNIL PASS: init/version/fallback, disable path, event ring, artifact, scheduler lifecycle, resource correlation, advisory controller, bounded concurrent overflow");
   return 0;
}
