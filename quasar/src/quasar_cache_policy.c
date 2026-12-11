/* SPDX-License-Identifier: MIT */
#include "quasar_cache_policy.h"
#include "quasar_options.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ANDROID__
#include <dlfcn.h>
#include <strings.h>
#include <link.h>
#include <sys/stat.h>
#include <sys/system_properties.h>
#include <unistd.h>
#endif

bool
quasar_module_name_matches(const char *path, const char *name)
{
   if (!path || !name || !*name) return false;
   const char *last = strrchr(path, '/');
   return strcmp(last ? last + 1 : path, name) == 0;
}

#ifdef __ANDROID__
static int
module_named(struct dl_phdr_info *entry, size_t size, void *name)
{
   (void)size;
   return quasar_module_name_matches(entry->dlpi_name, name);
}
#endif

bool
quasar_module_loaded(const char *name)
{
#ifdef __ANDROID__
   return name && *name && dl_iterate_phdr(module_named, (void *)name) != 0;
#else
   (void)name;
   return false;
#endif
}

bool
quasar_cache_platform_fingerprint(bool platform_device, quasar_fingerprint_sink sink, void *context)
{
#ifdef __ANDROID__
   if (platform_device) {
      static const char policies[][36] = {
         "quasar940-alu-delay-default-v1", "quasar940-exp-vm-default-v1", "quasar940-native-astc-ldr-v1",
      };
      for (unsigned i = 0; i < sizeof(policies) / sizeof(policies[0]); ++i)
         sink(context, policies[i], strlen(policies[i]) + 1);
      return quasar_environment_fingerprint(sink, context);
   }
#else
   (void)platform_device; (void)sink; (void)context;
#endif
   return true;
}

void
quasar_cache_platform_path(bool platform_device, const void *module_address)
{
#ifdef __ANDROID__
   if (platform_device) quasar_cache_choose_path(module_address);
#else
   (void)platform_device; (void)module_address;
#endif
}

static int order_records(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }
static void
emit_length(quasar_fingerprint_sink sink, void *context, uint64_t length)
{
   uint8_t bytes[8];
   for (unsigned i = 0; i < 8; ++i) bytes[i] = length >> (8 * i);
   sink(context, bytes, sizeof(bytes));
}

bool
quasar_fingerprint_records(const char *const *records, size_t count, quasar_fingerprint_sink sink, void *context)
{
   if (!sink || (count && !records) || count > SIZE_MAX / sizeof(char *))
      return false;
   const char **sorted = count ? malloc(count * sizeof(*sorted)) : NULL;
   if (count && !sorted)
      return false;
   for (size_t i = 0; i < count; ++i) {
      if (!records[i]) { free(sorted); return false; }
      sorted[i] = records[i];
   }
   if (count) qsort(sorted, count, sizeof(*sorted), order_records);
   static const char domain[] = "Quasar.Options.1";
   sink(context, domain, sizeof(domain));
   emit_length(sink, context, count);
   for (size_t i = 0; i < count; ++i) {
      size_t bytes = strlen(sorted[i]);
      emit_length(sink, context, bytes);
      sink(context, sorted[i], bytes);
   }
   free(sorted);
   return true;
}

struct option_record { struct option_record *next; char text[]; };
struct option_records { struct option_record *head; size_t count; bool failed; };

static void
append_record(struct option_records *records, const char *name, const char *value)
{
   if (records->failed) return;
   size_t left = strlen(name), right = value ? strlen(value) + 1 : 0;
   if (left > SIZE_MAX - right - sizeof(struct option_record) - 1) { records->failed = true; return; }
   struct option_record *entry = malloc(sizeof(*entry) + left + right + 1);
   if (!entry) { records->failed = true; return; }
   memcpy(entry->text, name, left);
   if (value) { entry->text[left] = '='; memcpy(entry->text + left + 1, value, right); }
   else entry->text[left] = 0;
   entry->next = records->head; records->head = entry; ++records->count;
}

#ifdef __ANDROID__
static void
collect_property(void *context, const char *name, const char *value, uint32_t serial)
{
   (void)serial;
   const char *prefixes[] = {"debug.radv", "debug.aco", "debug.amd", "debug.nir", "debug.mesa.", "vendor.mesa.", "mesa."};
   for (unsigned i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i) {
      if (!strncmp(name, prefixes[i], strlen(prefixes[i]))) {
         append_record(context, name, value);
         return;
      }
   }
}
static void visit_property(const prop_info *property, void *context) { __system_property_read_callback(property, collect_property, context); }
#endif

bool
quasar_environment_fingerprint(quasar_fingerprint_sink sink, void *context)
{
   struct option_records records = {0};
#ifdef _WIN32
   char **environment = _environ;
#else
   extern char **environ;
   char **environment = environ;
#endif
   const char *prefixes[] = {"RADV_", "ACO_", "AMD_", "NIR_"};
   for (char **item = environment; item && *item; ++item) {
      for (unsigned i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i) {
         if (!strncmp(*item, prefixes[i], strlen(prefixes[i]))) {
            append_record(&records, *item, NULL);
            break;
         }
      }
   }
#ifdef __ANDROID__
   if (__system_property_foreach(visit_property, &records)) records.failed = true;
#endif
   const char **entries = records.count ? malloc(records.count * sizeof(*entries)) : NULL;
   if (records.count && !entries) records.failed = true;
   size_t index = 0;
   if (!records.failed)
      for (struct option_record *entry = records.head; entry; entry = entry->next) entries[index++] = entry->text;
   bool valid = !records.failed && quasar_fingerprint_records(entries, records.count, sink, context);
   free(entries);
   while (records.head) { struct option_record *entry = records.head; records.head = entry->next; free(entry); }
   return valid;
}

#ifdef __ANDROID__
static bool
cache_directory(const char *root, const char *suffix, bool create, char result[512])
{
   if (!root || strncmp(root, "/data/", 6)) return false;
   int bytes = snprintf(result, 512, "%s%s", root, suffix);
   if (bytes < 0 || bytes >= 512) return false;
   struct stat status;
   if (stat(result, &status) && create) mkdir(result, 0700);
   return stat(result, &status) == 0 && S_ISDIR(status.st_mode) && access(result, W_OK) == 0;
}
static bool
android_application_cache(char result[512])
{
   char process[256];
   FILE *cmdline = fopen("/proc/self/cmdline", "rb");
   if (!cmdline)
      return false;
   const size_t bytes = fread(process, 1, sizeof(process), cmdline);
   fclose(cmdline);

   char *end = memchr(process, 0, bytes);
   if (!end)
      return false;
   char *suffix = strchr(process, ':');
   if (suffix) {
      *suffix = '\0';
      end = suffix;
   }

   if (end == process || !strchr(process, '.') || (end - process >= 4 && !strcasecmp(end - 4, ".exe")))
      return false;

   bool have_component = false;
   for (const char *p = process; p < end; p++) {
      const char c = *p;
      if (c == '.') {
         if (!have_component)
            return false;
         have_component = false;
      } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '_') {
         have_component = true;
      } else {
         return false;
      }
   }

   char root[320];
   snprintf(root, sizeof(root), "/data/user/%u/%s", (unsigned)getuid() / 100000, process);
   return have_component && cache_directory(root, "/cache", false, result);
}
#endif

void
quasar_cache_choose_path(const void *module_address)
{
   const char *selected = NULL;
#ifdef __ANDROID__
   char directory[512];
   if (cache_directory(getenv("XDG_CACHE_HOME"), "", false, directory) ||
       cache_directory(getenv("HOME"), "/.cache", true, directory) ||
       cache_directory(getenv("TMPDIR"), "", false, directory)) {
      selected = directory;
   } else {
      Dl_info module;
      if (dladdr(module_address, &module) && module.dli_fname && strlen(module.dli_fname) < sizeof(directory)) {
         strcpy(directory, module.dli_fname);
         char *separator = strrchr(directory, '/');
         if (separator) {
            *separator = 0;
            char parent[512];
            if (cache_directory(directory, "", false, parent)) { strcpy(directory, parent); selected = directory; }
         }
      }
      if (!selected && android_application_cache(directory))
         selected = directory;
   }
#else
   (void)module_address;
#endif
   quasar_cache_set_path(selected);
}
