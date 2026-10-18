#include <pthread.h>
#include <stdatomic.h>

static atomic_bool memory_stop;
static uint64_t sampled_gpu_peak,memory_samples;

static uint64_t process_gpu_bytes(void)
{
    FILE *file=fopen("/sys/kernel/gpu/mem_info","r");
    uint64_t sum=0;
    if (file) {
        char line[256];int pid;unsigned long long bytes;
        while (fgets(line,sizeof(line),file))
            if (sscanf(line,"pid: %d %llu",&pid,&bytes)==2&&pid==getpid()) sum+=bytes;
        fclose(file);
    }
    return sum;
}

static void *memory_watch(void *unused)
{
    (void)unused;
    do {
        uint64_t bytes=process_gpu_bytes();if (bytes>sampled_gpu_peak) sampled_gpu_peak=bytes;
        memory_samples++;usleep(5000);
    } while (!atomic_load(&memory_stop));
    return NULL;
}
