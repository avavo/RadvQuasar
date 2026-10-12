#include <dlfcn.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <pulse/mainloop.h>
#include <pulse/context.h>
#include <pulse/introspect.h>
#include <pulse/error.h>

#define PULSE_SYMBOLS(X) \
    X(pa_mainloop_new) X(pa_mainloop_free) X(pa_mainloop_get_api) \
    X(pa_mainloop_iterate) X(pa_context_new) X(pa_context_connect) \
    X(pa_context_get_state) X(pa_context_errno) X(pa_context_disconnect) \
    X(pa_context_unref) X(pa_context_get_server_info) \
    X(pa_context_get_sink_info_list) X(pa_context_get_sink_input_info_list) \
    X(pa_context_stat) X(pa_operation_unref) X(pa_proplist_gets) \
    X(pa_sample_format_to_string) X(pa_strerror) X(pa_context_load_module) \
    X(pa_context_move_sink_input_by_name) X(pa_context_unload_module)

#define DECLARE(name) static __typeof__(name) *fn_##name;
PULSE_SYMBOLS(DECLARE)

static int pending;
static int failed;
static const char *target_pid;
static uint32_t target_inputs[64];
static unsigned target_count;
static uint32_t loaded_module = PA_INVALID_INDEX;

static const char *str(const char *value)
{
    return value ? value : "-";
}

static void server_info(pa_context *context, const pa_server_info *info, void *userdata)
{
    (void)context;
    (void)userdata;
    if (info)
        printf("server version=%s rate=%u channels=%u format=%s sink=%s\n",
               str(info->server_version), info->sample_spec.rate, info->sample_spec.channels,
               str(fn_pa_sample_format_to_string(info->sample_spec.format)), str(info->default_sink_name));
    else
        failed = 1;
    pending--;
}

static void sink_info(pa_context *context, const pa_sink_info *info, int eol, void *userdata)
{
    (void)context;
    (void)userdata;
    if (eol) {
        if (eol < 0) failed = 1;
        pending--;
        return;
    }
    printf("sink index=%u name=%s rate=%u channels=%u format=%s latency_us=%" PRIu64
           " configured_latency_us=%" PRIu64 " state=%d\n",
           info->index, str(info->name), info->sample_spec.rate, info->sample_spec.channels,
           str(fn_pa_sample_format_to_string(info->sample_spec.format)),
           info->latency, info->configured_latency, info->state);
}

static void input_info(pa_context *context, const pa_sink_input_info *info, int eol, void *userdata)
{
    (void)context;
    (void)userdata;
    if (eol) {
        if (eol < 0) failed = 1;
        pending--;
        return;
    }
    printf("input index=%u name=%s pid=%s rate=%u channels=%u format=%s buffer_us=%" PRIu64
           " sink_us=%" PRIu64 " resample=%s corked=%d\n",
           info->index, str(info->name), str(fn_pa_proplist_gets(info->proplist, "application.process.id")),
           info->sample_spec.rate, info->sample_spec.channels,
           str(fn_pa_sample_format_to_string(info->sample_spec.format)),
           info->buffer_usec, info->sink_usec, str(info->resample_method), info->corked);
    const char *pid = fn_pa_proplist_gets(info->proplist, "application.process.id");
    if (target_pid && pid && !strcmp(pid, target_pid) && target_count < 64)
        target_inputs[target_count++] = info->index;
}

static void module_loaded(pa_context *context, uint32_t index, void *userdata)
{
    (void)context;
    (void)userdata;
    loaded_module = index;
    if (index == PA_INVALID_INDEX) failed = 1;
    printf("load_module index=%u\n", index);
    pending--;
}

static void action_done(pa_context *context, int success, void *userdata)
{
    (void)context;
    (void)userdata;
    if (!success) failed = 1;
    printf("action success=%d\n", success);
    pending--;
}

static void stat_info(pa_context *context, const pa_stat_info *info, void *userdata)
{
    (void)context;
    (void)userdata;
    if (info)
        printf("memory active_bytes=%u blocks=%u sample_cache_bytes=%u\n",
               info->memblock_total_size, info->memblock_total, info->scache_size);
    else
        failed = 1;
    pending--;
}

static int pump(pa_mainloop *loop)
{
    struct timespec pause = {0, 1000000};
    if (fn_pa_mainloop_iterate(loop, 0, NULL) < 0) return -1;
    nanosleep(&pause, NULL);
    return 0;
}

static void finish_operation(pa_mainloop *loop, pa_operation *operation)
{
    if (!operation) { failed = 1; pending = 0; return; }
    for (int i = 0; pending && i < 3000; i++)
        if (pump(loop) < 0) break;
    if (pending) failed = 1;
    fn_pa_operation_unref(operation);
}

int main(int argc, char **argv)
{
    if (argc != 3 && (argc != 5 || strcmp(argv[3], "--test-rate-48000"))) {
        fprintf(stderr, "usage: pulse-inspect libpulse-path server-socket [--test-rate-48000 game-pid]\n");
        return 2;
    }
    if (argc == 5) target_pid = argv[4];
    void *library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        fprintf(stderr, "dlopen: %s\n", dlerror());
        return 2;
    }
#define LOAD(name) do { fn_##name = (__typeof__(name) *)dlsym(library, #name); \
    if (!fn_##name) { fprintf(stderr, "missing %s\n", #name); return 2; } } while (0);
    PULSE_SYMBOLS(LOAD)
    pa_mainloop *loop = fn_pa_mainloop_new();
    pa_context *context = fn_pa_context_new(fn_pa_mainloop_get_api(loop), "Quasar read-only audio inspection");
    if (!context || fn_pa_context_connect(context, argv[2], PA_CONTEXT_NOAUTOSPAWN, NULL) < 0)
        return 2;
    int ready = 0;
    for (int i = 0; i < 3000; i++) {
        pa_context_state_t state = fn_pa_context_get_state(context);
        if (state == PA_CONTEXT_READY) { ready = 1; break; }
        if (!PA_CONTEXT_IS_GOOD(state) || pump(loop) < 0) break;
    }
    if (!ready) {
        fprintf(stderr, "connect: %s\n", fn_pa_strerror(fn_pa_context_errno(context)));
        return 2;
    }
    pending = 4;
    pa_operation *operations[] = {
        fn_pa_context_get_server_info(context, server_info, NULL),
        fn_pa_context_get_sink_info_list(context, sink_info, NULL),
        fn_pa_context_get_sink_input_info_list(context, input_info, NULL),
        fn_pa_context_stat(context, stat_info, NULL)
    };
    for (unsigned i = 0; i < sizeof(operations) / sizeof(operations[0]); i++)
        if (!operations[i]) { pending--; failed = 1; }
    for (int i = 0; pending && i < 3000; i++)
        if (pump(loop) < 0) break;
    for (unsigned i = 0; i < sizeof(operations) / sizeof(operations[0]); i++)
        if (operations[i]) fn_pa_operation_unref(operations[i]);
    if (target_pid && !failed && !pending && target_count) {
        pending = 1;
        finish_operation(loop, fn_pa_context_load_module(context, "module-aaudio-sink",
            "rate=48000 sink_name=QuasarRE248000", module_loaded, NULL));
        if (!failed) {
            for (unsigned i = 0; i < target_count && !failed; i++) {
                pending = 1;
                finish_operation(loop, fn_pa_context_move_sink_input_by_name(context,
                    target_inputs[i], "QuasarRE248000", action_done, NULL));
            }
            printf("rate_test inputs=%u success=%d temporary_until_server_restart=1\n", target_count, !failed);
        }
        if (failed && loaded_module != PA_INVALID_INDEX) {
            for (unsigned i = 0; i < target_count; i++) {
                pending = 1;
                finish_operation(loop, fn_pa_context_move_sink_input_by_name(context,
                    target_inputs[i], "AAudioSink", action_done, NULL));
            }
            pending = 1;
            finish_operation(loop, fn_pa_context_unload_module(context, loaded_module, action_done, NULL));
        }
    } else if (target_pid) {
        failed = 1;
    }
    fn_pa_context_disconnect(context);
    fn_pa_context_unref(context);
    fn_pa_mainloop_free(loop);
    dlclose(library);
    return pending || failed ? 1 : 0;
}
