#define _POSIX_C_SOURCE 200809L
/* SPDX-License-Identifier: MIT */
#include "quasar_aco_telemetry.h"
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <inttypes.h>
static atomic_int state;
static atomic_flag lock = ATOMIC_FLAG_INIT;
static _Thread_local unsigned stage;
static _Thread_local uint64_t started;
static bool enabled, csv;
static atomic_bool stopped;
static char path[512];
static uint64_t limit, bytes;
static uint64_t clock_ns(void)
{
 struct timespec t;
 return clock_gettime(CLOCK_MONOTONIC, &t) ? 0 : (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec;
}
static void init(void) {
 int e=0; if (!atomic_compare_exchange_strong(&state,&e,1)) { while(atomic_load(&state)!=2){} return; }
 const char *v=getenv("QUASAR_ACO_TELEMETRY"); enabled=v && (!strcmp(v,"1")||!strcmp(v,"true"));
 v=getenv("QUASAR_ACO_TELEMETRY_FORMAT"); csv=v && !strcmp(v,"csv");
 v=getenv("QUASAR_ACO_TELEMETRY_PATH"); snprintf(path,sizeof(path),"%s",v&&*v?v:(csv?"/data/local/tmp/quasar-aco.csv":"/data/local/tmp/quasar-aco.jsonl"));
 v=getenv("QUASAR_ACO_TELEMETRY_MAX_BYTES"); char *end=NULL; unsigned long long n=v?strtoull(v,&end,10):0; limit=(v&&end&&!*end&&n>=4096)?n:4ull*1024*1024;
 FILE *f=enabled?fopen(path,"ab"):NULL;
 if(f){ if(!fseek(f,0,SEEK_END)) bytes=(uint64_t)ftell(f); fclose(f); }
 if(enabled && csv && bytes==0){ const char *hdr="stage_id,vgpr,sgpr,wave_size,code_bytes,spilled_vgpr,spilled_sgpr,elapsed_until_binary_callback_ns,shader_hash_fnv1a64,driver_version,pipeline_id\n"; FILE *h=fopen(path,"ab"); if(h){size_t z=strlen(hdr);if(fwrite(hdr,1,z,h)==z){bytes+=z;}else atomic_store(&stopped, true);if(fclose(h))atomic_store(&stopped, true);}else atomic_store(&stopped, true); }
 if (bytes >= limit) atomic_store(&stopped, true);
 atomic_store(&state,2);
}
void quasar_aco_telemetry_begin(unsigned s){init();if(enabled){stage=s;started=clock_ns();}}
static uint64_t hash_code(const unsigned char *p,uint64_t n){uint64_t h=1469598103934665603ull;for(uint64_t i=0;i<n;i++){h^=p[i];h*=1099511628211ull;}return h;}
void quasar_aco_telemetry_record(unsigned vg,unsigned sg,unsigned wave,unsigned code_bytes,unsigned spillvg,unsigned spillsg,const void *code,uint64_t n){
 init(); if (!enabled || atomic_load(&stopped) || !code || !n) return; uint64_t end=clock_ns(),ns=end>=started&&started?end-started:0,h=hash_code(code,n); char line[1024]; int len;
 if(csv) len=snprintf(line,sizeof(line),"%u,%u,%u,%u,%u,%u,%u,%" PRIu64 ",%016" PRIx64 ",unknown,unknown\n",stage,vg,sg,wave,code_bytes,spillvg,spillsg,ns,h);
 else len=snprintf(line,sizeof(line),"{\"stage_id\":%u,\"vgpr\":%u,\"sgpr\":%u,\"wave_size\":%u,\"code_bytes\":%u,\"spilled_vgpr\":%u,\"spilled_sgpr\":%u,\"elapsed_until_binary_callback_ns\":%" PRIu64 ",\"shader_hash_fnv1a64\":\"%016" PRIx64 "\",\"instruction_count\":null,\"pipeline_id\":null,\"cache_status\":null,\"driver_version\":null}\n",stage,vg,sg,wave,code_bytes,spillvg,spillsg,ns,h);
 if (len <= 0 || (size_t)len >= sizeof(line))
  return;
 while (atomic_flag_test_and_set_explicit(&lock, memory_order_acquire)) {}
 if(!atomic_load(&stopped)){if(bytes+(uint64_t)len>limit){atomic_store(&stopped, true);fprintf(stderr,"Quasar ACO telemetry: size limit reached (%" PRIu64 " bytes)\n",limit);}else{FILE*f=fopen(path,"ab");if(!f){atomic_store(&stopped, true);fprintf(stderr,"Quasar ACO telemetry: cannot open %s\n",path);}else{if(fwrite(line,1,(size_t)len,f)!=(size_t)len||fflush(f)){atomic_store(&stopped, true);fprintf(stderr,"Quasar ACO telemetry: write failed for %s\n",path);}else bytes+=(uint64_t)len;if(fclose(f))atomic_store(&stopped, true);}}}
 atomic_flag_clear_explicit(&lock,memory_order_release);
}
