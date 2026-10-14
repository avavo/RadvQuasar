/* Validate the Samsung heap and its CPU mapping denial; submit no GPU work. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

struct heap_allocation { uint64_t len; uint32_t fd, fd_flags; uint64_t heap_flags; };
int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int heap = open("/dev/dma_heap/system-secure-gpu_buffer-secure", O_RDONLY | O_CLOEXEC);
    if (heap < 0) { perror("secure heap"); return 1; }
    struct heap_allocation data = {.len=65536, .fd_flags=O_RDWR | O_CLOEXEC};
    int result = ioctl(heap, _IOWR('H', 0, struct heap_allocation), &data);
    close(heap);
    if (result) { perror("secure allocation"); return 1; }
    errno=0;
    void *mapped=mmap(NULL, data.len, PROT_READ | PROT_WRITE, MAP_SHARED, data.fd, 0);
    int mapping_errno=errno;
    printf("secure_allocation=PASS cpu_mapping_denied=%u errno=%d gpu_commands=0\n",
           mapped==MAP_FAILED, mapping_errno);
    if (mapped!=MAP_FAILED) munmap(mapped, data.len);
    close(data.fd);
    return mapped==MAP_FAILED && (mapping_errno==EACCES || mapping_errno==EPERM) ? 0 : 1;
}
