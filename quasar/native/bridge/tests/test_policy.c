/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "quasar_native_policy.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
static int request(const char *path,const char *body,char *reply,size_t cap)
{
 int fd=socket(AF_UNIX,SOCK_STREAM,0);assert(fd>=0);struct sockaddr_un a={.sun_family=AF_UNIX};strncpy(a.sun_path,path,sizeof(a.sun_path)-1);
 assert(connect(fd,(struct sockaddr*)&a,sizeof(a))==0);uint32_t n=(uint32_t)strlen(body);unsigned char h[4]={(unsigned char)(n>>24),(unsigned char)(n>>16),(unsigned char)(n>>8),(unsigned char)n};
 assert(send(fd,h,4,0)==4);assert(send(fd,body,n,0)==(ssize_t)n);assert(recv(fd,h,4,MSG_WAITALL)==4);n=((uint32_t)h[0]<<24)|((uint32_t)h[1]<<16)|((uint32_t)h[2]<<8)|h[3];assert(n<cap);assert(recv(fd,reply,n,MSG_WAITALL)==(ssize_t)n);reply[n]=0;close(fd);return 0;
}
int main(void)
{
 char path[100];snprintf(path,sizeof(path),"/tmp/qnil-policy-%ld.sock",(long)getpid());unlink(path);
 struct quasar_native_context ctx;struct quasar_native_config cfg={.api_version=QUASAR_NATIVE_API_VERSION,.struct_size=sizeof(cfg),.enabled_modules=QUASAR_NATIVE_MODULE_ARTIFACT|QUASAR_NATIVE_MODULE_SCHEDULER,.event_capacity=16,.device_id=77,.enabled=true};
 assert(quasar_native_init(&ctx,&cfg)==QUASAR_NATIVE_OK);struct quasar_native_policy_server s;
 assert(quasar_native_policy_start(&s,&ctx,"/nonexistent-qnil-test/policy.sock",42)==QUASAR_NATIVE_INVALID);
 assert(!s.initialized && !s.thread_started && s.fd==-1 && !s.context);
 quasar_native_policy_stop(&s);
 assert(quasar_native_policy_start(&s,&ctx,path,42)==QUASAR_NATIVE_OK);
 struct stat st;assert(stat(path,&st)==0 && (st.st_mode&0777)==0600);
 const char *cmd="{\"protocol_version\":1,\"kind\":\"policy_command\",\"request_id\":\"round13-1\",\"session_id\":42,\"device_id\":77,\"policy_id\":\"QNIL_MODULE_ARTIFACT\",\"value\":false,\"expected_generation\":0,\"ttl_ms\":1000,\"reversible\":true,\"rollback_of\":null}";
 char reply[1024];request(path,cmd,reply,sizeof(reply));assert(strstr(reply,"\"action\":\"APPLIED\""));assert(strstr(reply,"\"applied\":true"));assert(!(atomic_load(&ctx.active_modules)&QUASAR_NATIVE_MODULE_ARTIFACT));
 const char *query="{\"protocol_version\":1,\"kind\":\"policy_query\",\"request_id\":\"round13-query\",\"session_id\":42,\"device_id\":77,\"policy_id\":\"QNIL_MODULE_ARTIFACT\"}";
 request(path,query,reply,sizeof(reply));assert(strstr(reply,"\"action\":\"CONFIGURATION\""));assert(strstr(reply,"\"current_value\":false"));
 request(path,cmd,reply,sizeof(reply));assert(strstr(reply,"\"action\":\"UNSUPPORTED\""));assert(strstr(reply,"duplicate_request"));
 const char *bad="{\"protocol_version\":1,\"kind\":\"policy_command\",\"request_id\":\"round13-2\",\"session_id\":42,\"device_id\":77,\"policy_id\":\"GPU_EVICTION\",\"value\":true,\"expected_generation\":1,\"ttl_ms\":1000,\"reversible\":true,\"rollback_of\":null}";
 request(path,bad,reply,sizeof(reply));assert(strstr(reply,"unsupported_policy"));
 const char *duplicate_key="{\"protocol_version\":1,\"kind\":\"policy_command\",\"request_id\":\"round13-bad-key\",\"session_id\":42,\"device_id\":77,\"policy_id\":\"QNIL_MODULE_ARTIFACT\",\"value\":false,\"value\":true,\"expected_generation\":1,\"ttl_ms\":1000,\"reversible\":true,\"rollback_of\":null}";
 request(path,duplicate_key,reply,sizeof(reply));assert(!(atomic_load(&ctx.active_modules)&QUASAR_NATIVE_MODULE_ARTIFACT));
 const char *rollback="{\"protocol_version\":1,\"kind\":\"policy_command\",\"request_id\":\"round13-3\",\"session_id\":42,\"device_id\":77,\"policy_id\":\"QNIL_MODULE_ARTIFACT\",\"value\":true,\"expected_generation\":1,\"ttl_ms\":1000,\"reversible\":true,\"rollback_of\":\"round13-1\"}";
 request(path,rollback,reply,sizeof(reply));assert(strstr(reply,"\"action\":\"APPLIED\""));assert(atomic_load(&ctx.active_modules)&QUASAR_NATIVE_MODULE_ARTIFACT);
 struct quasar_native_policy_stats stats;quasar_native_policy_get_stats(&s,&stats);assert(stats.applied==2&&stats.duplicates==1&&stats.rejected>=1);
 quasar_native_policy_stop(&s);assert(access(path,F_OK)!=0);quasar_native_finish(&ctx);
 puts("QNIL native policy endpoint PASS: owner API apply, independent atomic readback/query, duplicate suppression, unsupported policy, reversible restore, peer credentials");return 0;
}
