/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "quasar_native_policy.h"
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>

#define POLICY_MAX_FRAME 4096u
#define POLICY_TIMEOUT_MS 250u
static void stat_add(struct quasar_native_policy_server *s, uint64_t *v)
{ pthread_mutex_lock(&s->stats_mutex); ++*v; pthread_mutex_unlock(&s->stats_mutex); }
static uint64_t monotonic_ms(void)
{
   struct timespec ts;
   if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
      return 0;
   return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}
static int wait_io_until(int fd, short events, uint64_t deadline)
{
   struct pollfd p = {.fd = fd, .events = events};
   for (;;) {
      uint64_t now = monotonic_ms();
      if (!now || now >= deadline)
         return -1;
      uint64_t remain = deadline - now;
      int timeout = (int)(remain > 250u ? 250u : remain);
      int r = poll(&p, 1, timeout ? timeout : 1);
      if (r < 0 && errno == EINTR)
         continue;
      if (r < 0)
         return -1;
      if (r == 0)
         continue;
      return (p.revents & (POLLERR | POLLHUP | POLLNVAL)) || !(p.revents & events) ? -1 : 0;
   }
}
static int read_exact(int fd, void *buf, size_t len)
{
   size_t off = 0;
   uint64_t deadline = monotonic_ms() + POLICY_TIMEOUT_MS;
   while (off < len) {
      if (wait_io_until(fd, POLLIN, deadline))
         return -1;
      ssize_t n = recv(fd, (char *)buf + off, len - off, 0);
      if (n <= 0)
         return -1;
      off += (size_t)n;
   }
   return 0;
}
static int write_exact(int fd, const void *buf, size_t len)
{
   size_t off = 0;
   uint64_t deadline = monotonic_ms() + POLICY_TIMEOUT_MS;
   while (off < len) {
      if (wait_io_until(fd, POLLOUT, deadline))
         return -1;
      ssize_t n = send(fd, (const char *)buf + off, len - off, MSG_NOSIGNAL);
      if (n <= 0)
         return -1;
      off += (size_t)n;
   }
   return 0;
}
static const char *skip_ws(const char *p)
{
   while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
      ++p;
   return p;
}
static const char *key_value(const char *json, const char *key)
{
   const char *p = skip_ws(json);
   if (*p++ != '{')
      return NULL;
   const char *found = NULL;
   for (;;) {
      p = skip_ws(p);
      if (*p == '}') {
         ++p;
         return found && *skip_ws(p) == '\0' ? found : NULL;
      }
      if (*p++ != '"')
         return NULL;
      char parsed_key[80];
      size_t key_len = 0;
      while (*p && *p != '"') {
         if (*p == '\\' || (unsigned char)*p < 0x20 || key_len + 1 >= sizeof(parsed_key))
            return NULL;
         parsed_key[key_len++] = *p++;
      }
      if (*p++ != '"')
         return NULL;
      parsed_key[key_len] = '\0';
      p = skip_ws(p);
      if (*p++ != ':')
         return NULL;
      p = skip_ws(p);
      const char *value_start = p;
      if (*p == '"') {
         ++p;
         while (*p && *p != '"') {
            if (*p == '\\') {
               ++p;
               if (!*p)
                  return NULL;
            }
            if ((unsigned char)*p < 0x20)
               return NULL;
            ++p;
         }
         if (*p++ != '"')
            return NULL;
      } else {
         while (*p && *p != ',' && *p != '}' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
            ++p;
         if (p == value_start)
            return NULL;
      }
      if (!strcmp(parsed_key, key)) {
         if (found)
            return NULL; /* duplicate key */
         found = value_start;
      }
      p = skip_ws(p);
      if (*p == ',') {
         ++p;
         continue;
      }
      if (*p == '}') {
         ++p;
         return found && *skip_ws(p) == '\0' ? found : NULL;
      }
      return NULL;
   }
}
static bool json_u64(const char *j, const char *k, uint64_t *out)
{
   const char *p = key_value(j, k);
   if (!p || *p < '0' || *p > '9')
      return false;
   uint64_t value = 0;
   while (*p >= '0' && *p <= '9') {
      unsigned digit = (unsigned)(*p++ - '0');
      if (value > (UINT64_MAX - digit) / 10)
         return false;
      value = value * 10 + digit;
   }
   if (*p != ',' && *p != '}' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
      return false;
   *out = value;
   return true;
}
static bool json_bool(const char *j, const char *k, bool *out)
{
   const char *p = key_value(j, k);
   if (!p)
      return false;
   size_t length = !strncmp(p, "true", 4) ? 4u : (!strncmp(p, "false", 5) ? 5u : 0u);
   if (!length)
      return false;
   p += length;
   if (*p != ',' && *p != '}' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
      return false;
   *out = length == 4u;
   return true;
}
static bool json_string(const char*j,const char*k,char*out,size_t cap)
{const char*p=key_value(j,k);if(!p||*p++!='"')return false;size_t n=0;while(*p&&*p!='"'){if(*p=='\\'||(unsigned char)*p<0x20||n+1>=cap)return false;out[n++]=*p++;}if(*p!='"')return false;out[n]=0;return n>0;}
static bool contains_id(struct quasar_native_policy_server*s,const char*id)
{for(unsigned i=0;i<s->seen_count;i++)if(!strcmp(s->seen_ids[i],id))return true;return false;}
static unsigned remember_id(struct quasar_native_policy_server *s, const char *id)
{
   unsigned slot = s->seen_next;
   snprintf(s->seen_ids[slot], sizeof(s->seen_ids[slot]), "%s", id);
   s->history_valid[slot] = false;
   s->seen_next = (s->seen_next + 1u) % 128u;
   if (s->seen_count < 128u)
      s->seen_count++;
   return slot;
}
static int find_id(const struct quasar_native_policy_server *s, const char *id)
{
   for (unsigned i = 0; i < s->seen_count; ++i)
      if (!strcmp(s->seen_ids[i], id))
         return (int)i;
   return -1;
}
static uint32_t policy_module(const char *id)
{if(!strcmp(id,"QNIL_MODULE_ARTIFACT"))return QUASAR_NATIVE_MODULE_ARTIFACT;
 if(!strcmp(id,"QNIL_MODULE_SCHEDULER"))return QUASAR_NATIVE_MODULE_SCHEDULER;
 if(!strcmp(id,"QNIL_MODULE_RESOURCE"))return QUASAR_NATIVE_MODULE_RESOURCE;
 if(!strcmp(id,"QNIL_MODULE_CONTROLLER"))return QUASAR_NATIVE_MODULE_CONTROLLER;
 return 0;}
static int send_ack(int fd,const char*rid,const char*action,bool applied,uint64_t generation,
                    const char*reason,bool previous,bool current)
{
   char body[1024];int n=snprintf(body,sizeof(body),"{\"protocol_version\":1,\"kind\":\"policy_ack\",\"request_id\":\"%s\",\"action\":\"%s\",\"applied\":%s,\"generation\":%llu,\"reason\":\"%s\",\"previous_value\":%s,\"current_value\":%s}",rid,action,applied?"true":"false",(unsigned long long)generation,reason,previous?"true":"false",current?"true":"false");
   if (n < 0 || (size_t)n >= sizeof(body))
      return -1;
   uint32_t len = (uint32_t)n;
   unsigned char h[4] = {(unsigned char)(len >> 24), (unsigned char)(len >> 16),
                         (unsigned char)(len >> 8), (unsigned char)len};
   return write_exact(fd,h,4)||write_exact(fd,body,(size_t)n)?-1:0;
}
static void handle_client(struct quasar_native_policy_server *s, int fd)
{
   struct ucred cred;
   socklen_t clen = sizeof(cred);
   if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &cred, &clen) || cred.uid != s->allowed_uid) {
      stat_add(s, &s->stats.rejected);
      return;
   }
   unsigned char h[4];
   if (read_exact(fd, h, 4)) {
      stat_add(s, &s->stats.timeouts);
      return;
   }
   uint32_t len = ((uint32_t)h[0] << 24) | ((uint32_t)h[1] << 16) |
                  ((uint32_t)h[2] << 8) | h[3];
   if (len < 2 || len > POLICY_MAX_FRAME) {
      stat_add(s, &s->stats.rejected);
      return;
   }
   char body[POLICY_MAX_FRAME + 1];
   if (read_exact(fd, body, len)) {
      stat_add(s, &s->stats.timeouts);
      return;
   }
   body[len] = 0;
   char kind[32], rid[65], policy[97];
   uint64_t ver = 0, sid = 0, did = 0;
   if (!json_u64(body, "protocol_version", &ver) || ver != 1 ||
       !json_string(body, "kind", kind, sizeof(kind)) ||
       !json_string(body, "request_id", rid, sizeof(rid)) ||
       !json_u64(body, "session_id", &sid) || !json_u64(body, "device_id", &did) ||
       !json_string(body, "policy_id", policy, sizeof(policy))) {
      stat_add(s, &s->stats.rejected);
      return;
   }
   for (const char *p = rid; *p; ++p) {
      if (!( (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
             (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.')) {
         stat_add(s, &s->stats.rejected);
         return;
      }
   }
   if (sid != s->session_id || did != s->context->config.device_id) {
      stat_add(s, &s->stats.rejected);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation,
                     "session_or_device_mismatch", false, false);
      return;
   }
   uint32_t module = policy_module(policy);
   if (!module) {
      stat_add(s, &s->stats.rejected);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation, "unsupported_policy", false, false);
      return;
   }
   uint32_t active = atomic_load_explicit(&s->context->active_modules, memory_order_acquire);
   bool before = (active & module) != 0;
   if (!strcmp(kind, "policy_query")) {
      (void)send_ack(fd, rid, "CONFIGURATION", false, s->generation,
                     "native_owner_state_readback", before, before);
      return;
   }
   if (strcmp(kind, "policy_command")) {
      stat_add(s, &s->stats.rejected);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation, "unsupported_command_kind", before, before);
      return;
   }
   if (contains_id(s, rid)) {
      stat_add(s, &s->stats.duplicates);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation, "duplicate_request", before, before);
      return;
   }
   unsigned history_slot = remember_id(s, rid);
   uint64_t gen = 0, ttl = 0;
   bool value = false, reversible = false;
   char rollback_of[65] = {0};
   if (!json_u64(body, "expected_generation", &gen) ||
       !json_u64(body, "ttl_ms", &ttl) || ttl == 0 || ttl > 30000 ||
       !json_bool(body, "value", &value) || !json_bool(body, "reversible", &reversible)) {
      stat_add(s, &s->stats.rejected);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation, "invalid_policy_fields", before, before);
      return;
   }
   if (gen != s->generation) {
      stat_add(s, &s->stats.rejected);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation, "generation_conflict", before, before);
      return;
   }
   if (!reversible) {
      stat_add(s, &s->stats.rejected);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation,
                     "non_reversible_policy_rejected", before, before);
      return;
   }
   const char *rollback_field = key_value(body, "rollback_of");
   if (rollback_field && strncmp(rollback_field, "null", 4)) {
      if (!json_string(body, "rollback_of", rollback_of, sizeof(rollback_of))) {
         stat_add(s, &s->stats.rejected);
         (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation,
                        "invalid_rollback_reference", before, before);
         return;
      }
      int original = find_id(s, rollback_of);
      if (original < 0 || !s->history_valid[original] ||
          strcmp(s->seen_policy[original], policy) || value != s->seen_previous[original] ||
          before != s->seen_current[original]) {
         stat_add(s, &s->stats.rejected);
         (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation,
                        "rollback_reference_or_state_mismatch", before, before);
         return;
      }
   }
   if (quasar_native_set_module_enabled(s->context, module, value) != QUASAR_NATIVE_OK) {
      stat_add(s, &s->stats.rejected);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation, "native_owner_rejected", before, before);
      return;
   }
   active = atomic_load_explicit(&s->context->active_modules, memory_order_acquire);
   bool after = (active & module) != 0;
   if (after != value) {
      stat_add(s, &s->stats.rejected);
      (void)send_ack(fd, rid, "UNSUPPORTED", false, s->generation, "readback_mismatch", before, after);
      return;
   }
   if (before != after)
      ++s->generation;
   snprintf(s->seen_policy[history_slot], sizeof(s->seen_policy[history_slot]), "%s", policy);
   s->seen_previous[history_slot] = before;
   s->seen_current[history_slot] = after;
   s->history_valid[history_slot] = true;
   stat_add(s, &s->stats.applied);
   stat_add(s, &s->stats.accepted);
   (void)send_ack(fd, rid, "APPLIED", true, s->generation,
                  "native_owner_readback_confirmed", before, after);
}
static void *policy_worker(void*arg)
{
   struct quasar_native_policy_server*s=arg;
   while(!atomic_load_explicit(&s->stop,memory_order_acquire)){
      struct pollfd p={.fd=s->fd,.events=POLLIN};int r=poll(&p,1,100);if(r<0&&errno==EINTR)continue;if(r<=0)continue;
      if(p.revents&(POLLERR|POLLHUP|POLLNVAL))break;
      int c=accept(s->fd,NULL,NULL);if(c<0){if(errno==EINTR||errno==EAGAIN||errno==EWOULDBLOCK)continue;stat_add(s,&s->stats.io_errors);continue;}
      handle_client(s,c);close(c);
   }return NULL;
}
int quasar_native_policy_start(struct quasar_native_policy_server*s,struct quasar_native_context*ctx,const char*path,uint64_t session)
{
   if(!s||!ctx||!path||!*path||strlen(path)>QUASAR_NATIVE_POLICY_PATH_MAX||!session||!atomic_load_explicit(&ctx->initialized,memory_order_acquire))return QUASAR_NATIVE_INVALID;
   memset(s,0,sizeof(*s));s->fd=-1;s->context=ctx;s->session_id=session;s->allowed_uid=geteuid();strcpy(s->socket_path,path);
   if (pthread_mutex_init(&s->stats_mutex, NULL))
      return QUASAR_NATIVE_INVALID;
   atomic_init(&s->stop, false);
   s->fd=socket(AF_UNIX,SOCK_STREAM|SOCK_NONBLOCK,0);if(s->fd<0)goto fail;
   struct sockaddr_un a={.sun_family=AF_UNIX};strcpy(a.sun_path,path);socklen_t alen=(socklen_t)(offsetof(struct sockaddr_un,sun_path)+strlen(path)+1);
   /* Do not change the process-wide umask in a multithreaded application. */
   if(bind(s->fd,(struct sockaddr*)&a,alen))goto fail;
   if(chmod(path,0600)||listen(s->fd,8))goto fail_unlink;
   if(pthread_create(&s->thread,NULL,policy_worker,s))goto fail_unlink;
   s->thread_started=true;s->initialized=true;return QUASAR_NATIVE_OK;
fail_unlink:unlink(path);
fail:if(s->fd>=0)close(s->fd);pthread_mutex_destroy(&s->stats_mutex);s->fd=-1;s->context=NULL;return QUASAR_NATIVE_INVALID;
}
void quasar_native_policy_stop(struct quasar_native_policy_server*s)
{if(!s||!s->initialized)return;atomic_store_explicit(&s->stop,true,memory_order_release);if(s->thread_started)pthread_join(s->thread,NULL);if(s->fd>=0)close(s->fd);unlink(s->socket_path);pthread_mutex_destroy(&s->stats_mutex);s->initialized=false;s->thread_started=false;s->context=NULL;}
void quasar_native_policy_get_stats(struct quasar_native_policy_server*s,struct quasar_native_policy_stats*out)
{if(!s||!out||!s->initialized)return;pthread_mutex_lock(&s->stats_mutex);*out=s->stats;pthread_mutex_unlock(&s->stats_mutex);}
