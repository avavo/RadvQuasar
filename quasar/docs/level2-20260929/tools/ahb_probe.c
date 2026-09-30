// ahb_probe.c -- Nivel 2, paso 0: prueba de PLATAFORMA (sin Vulkan) del camino de imagen de Winlator/Wrapper.
//
// Reproduce, con los parametros exactos deducidos del Wrapper (libvulkan_wrapper.so) y del fork WinXclipse:
//   A) AHardwareBuffer_allocate(desc) con los descriptores que usa el Wrapper (y el X server Java).
//   B) Traspaso a otro proceso igual que Wrapper -> X server:
//        wrapper : socketpair(AF_UNIX, SOCK_STREAM, 0) + AHardwareBuffer_sendHandleToUnixSocket(ahb, sv[0]),
//                  (el fd sv[1] viaja por DRI3 PixmapFromBuffers con modifier 1255), luego read(sv[0], 1 byte) de ack.
//        server  : write(fd, 1 byte) ; AHardwareBuffer_recvHandleFromUnixSocket(fd,&ahb) ;
//                  AHardwareBuffer_lock(ahb, CPU_WRITE_OFTEN(0x30), -1, NULL, &p) UNA VEZ, sin unlock, y memcpy en cada Present.
//   C) Ruta 'dmaheap' del Wrapper (WRAPPER_RESOURCE_TYPE=auto -> primero dmaheap): /dev/dma_heap/system-uncached
//      (o /dev/dma_heap/system si WRAPPER_DMAHEAP_CACHED!=0), DMA_HEAP_IOCTL_ALLOC con fd_flags=O_RDWR|O_CLOEXEC,
//      lseek(SEEK_END), mmap(MAP_SHARED) y mmap(MAP_FIXED) (memoria "placed").
//
// Compilar (NDK r29):  aarch64-linux-android30-clang -O2 -o ahb_probe ahb_probe.c -lnativewindow -ldl
// Ejecutar:            adb push ahb_probe /data/local/tmp/ ; adb shell /data/local/tmp/ahb_probe
#define _GNU_SOURCE
#include <android/hardware_buffer.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/dma-buf.h>
#include <linux/dma-heap.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/system_properties.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct { int version, numFds, numInts; int data[]; } nh_t;
typedef const nh_t *(*PFN_gnh)(const AHardwareBuffer *);
static PFN_gnh p_getNativeHandle;

static int g_fail = 0, g_pass = 0;
#define PASS(...) do { g_pass++; printf("  [PASS] "); printf(__VA_ARGS__); printf("\n"); } while (0)
#define FAIL(...) do { g_fail++; printf("  [FAIL] "); printf(__VA_ARGS__); printf("\n"); } while (0)

static uint32_t pat(uint32_t x, uint32_t y, uint32_t seed) {
    return 0xFF000000u | (((y + seed) & 0xFF) << 16) | ((x & 0xFF) << 8) | ((x + y + seed) & 0xFF);
}
static void fill(void *base, uint32_t stride_px, uint32_t w, uint32_t h, uint32_t seed) {
    for (uint32_t y = 0; y < h; y++) {
        uint32_t *row = (uint32_t *)base + (size_t)y * stride_px;
        for (uint32_t x = 0; x < w; x++) row[x] = pat(x, y, seed);
    }
}
static uint64_t verify(const void *base, uint32_t stride_px, uint32_t w, uint32_t h, uint32_t seed,
                       uint32_t *fx, uint32_t *fy, uint32_t *got, uint32_t *exp) {
    uint64_t bad = 0;
    for (uint32_t y = 0; y < h; y++) {
        const uint32_t *row = (const uint32_t *)base + (size_t)y * stride_px;
        for (uint32_t x = 0; x < w; x++) {
            uint32_t e = pat(x, y, seed);
            if (row[x] != e) {
                if (!bad) { *fx = x; *fy = y; *got = row[x]; *exp = e; }
                bad++;
            }
        }
    }
    return bad;
}

static void props(void) {
    const char *keys[] = {"ro.product.model", "ro.build.version.sdk", "ro.build.version.release", "ro.hardware.vulkan",
                          "ro.hardware.egl", "ro.board.platform", "ro.soc.model", "ro.boot.hardware.sku"};
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++) {
        char v[PROP_VALUE_MAX] = {0};
        __system_property_get(keys[i], v);
        printf("  %-28s = %s\n", keys[i], v);
    }
    FILE *f = fopen("/proc/self/attr/current", "r");
    if (f) { char c[256] = {0}; if (fgets(c, sizeof c, f)) printf("  selinux context (proceso)    = %s", c); fclose(f); }
    printf("  uid=%d\n", (int)getuid());
}

static void print_handle(const AHardwareBuffer *b) {
    const nh_t *nh = p_getNativeHandle ? p_getNativeHandle(b) : NULL;
    if (!nh) { printf("    getNativeHandle: no disponible\n"); return; }
    printf("    native_handle: numFds=%d numInts=%d ints={", nh->numFds, nh->numInts);
    for (int i = 0; i < nh->numInts && i < 16; i++) printf("%s0x%x", i ? "," : "", nh->data[nh->numFds + i]);
    printf("}\n");
    for (int i = 0; i < nh->numFds; i++) {
        int fd = nh->data[i];
        off_t sz = lseek(fd, 0, SEEK_END);
        lseek(fd, 0, SEEK_SET);
        char link[64], tgt[256] = {0}, info[64];
        snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
        ssize_t n = readlink(link, tgt, sizeof tgt - 1);
        (void)n;
        printf("    fd[%d]=%d lseek(SEEK_END)=%lld link=%s\n", i, fd, (long long)sz, tgt);
        snprintf(info, sizeof info, "/proc/self/fdinfo/%d", fd);
        FILE *f = fopen(info, "r");
        if (f) {
            char line[256];
            while (fgets(line, sizeof line, f))
                if (!strncmp(line, "exp_name", 8) || !strncmp(line, "size", 4) || !strncmp(line, "name", 4)) printf("      %s", line);
            fclose(f);
        }
    }
}

typedef struct { const char *name; uint32_t w, h, fmt; uint64_t usage; } cfg_t;
static const cfg_t CFGS[] = {
    {"wrapper: sonda wsi_get_android_blit_type (BGRA_8888, 500x500)", 500, 500, 5, 0x333},
    {"wrapper: swapchain NO_BLIT  (BGRA_8888 = HAL fmt 5) 1280x720", 1280, 720, 5, 0x333},
    {"wrapper: swapchain IMAGE_BLIT (R8G8B8A8_UNORM = fmt 1) 1280x720", 1280, 720, 1, 0x333},
    {"wrapper: swapchain NO_BLIT 1920x1080 BGRA", 1920, 1080, 5, 0x333},
    {"app Java GPUImage(w,h) (checkIsSupported 8x8, usage 0x130)", 8, 8, 5, 0x130},
};

static int xserver_role(int sock, int cmdfd, int resfd, int relock) {
    uint8_t one = 1;
    if (write(sock, &one, 1) != 1) return 10;                                   // GPUImage.hardwareBufferFromSocket
    AHardwareBuffer *b = NULL;
    int r = AHardwareBuffer_recvHandleFromUnixSocket(sock, &b);
    if (r != 0 || !b) { uint32_t e[4] = {0xDEAD0001u, (uint32_t)r, 0, 0}; write(resfd, e, sizeof e); return 11; }
    AHardwareBuffer_Desc d; AHardwareBuffer_describe(b, &d);
    void *base = NULL;
    r = AHardwareBuffer_lock(b, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, NULL, &base);   // lockHardwareBuffer(): 0x30
    if (r != 0) { uint32_t e[4] = {0xDEAD0002u, (uint32_t)r, 0, 0}; write(resfd, e, sizeof e); return 12; }
    uint32_t hello[4] = {0xC0DE0000u, d.stride, d.width, d.height};
    write(resfd, hello, sizeof hello);
    for (;;) {
        uint32_t seed;
        if (read(cmdfd, &seed, sizeof seed) != sizeof seed || seed == 0xFFFFFFFFu) break;
        if (relock) {
            AHardwareBuffer_unlock(b, NULL);
            AHardwareBuffer_lock(b, AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN, -1, NULL, &base);
        }
        uint32_t fx = 0, fy = 0, got = 0, exp = 0;
        uint64_t bad = verify(base, d.stride, d.width, d.height, seed, &fx, &fy, &got, &exp);
        uint32_t res[4] = {(uint32_t)bad, fx, fy, got};
        write(resfd, res, sizeof res);
    }
    return 0;
}

static void test_ahb(int relock) {
    printf("\n== B) Wrapper -> X server: traspaso de AHardwareBuffer por socketpair + CPU lock (relock=%d)\n", relock);
    AHardwareBuffer_Desc desc = {.width = 1280, .height = 720, .layers = 1, .format = 5, .usage = 0x333};
    AHardwareBuffer *b = NULL;
    if (AHardwareBuffer_allocate(&desc, &b) != 0) { FAIL("AHardwareBuffer_allocate 1280x720 fmt5 usage 0x333"); return; }
    int sv[2], cmd[2], res[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) || pipe(cmd) || pipe(res)) { FAIL("socketpair/pipe"); return; }
    pid_t pid = fork();
    if (pid == 0) { close(sv[0]); close(cmd[1]); close(res[0]); _exit(xserver_role(sv[1], cmd[0], res[1], relock)); }
    close(sv[1]); close(cmd[0]); close(res[1]);
    int r = AHardwareBuffer_sendHandleToUnixSocket(b, sv[0]);                   // wrapper x11_image_init
    if (r != 0) FAIL("AHardwareBuffer_sendHandleToUnixSocket -> %d", r); else PASS("sendHandleToUnixSocket ok");
    uint8_t ack = 0;
    if (read(sv[0], &ack, 1) == 1) PASS("ack de 1 byte recibido del 'X server'"); else FAIL("sin ack (errno=%d)", errno);
    close(sv[0]);
    uint32_t hello[4] = {0};
    if (read(res[0], hello, sizeof hello) != sizeof hello || hello[0] != 0xC0DE0000u) {
        FAIL("el hijo no pudo recibir/bloquear el buffer (codigo 0x%x r=%d)", hello[0], (int)hello[1]);
        kill(pid, 9); waitpid(pid, NULL, 0); AHardwareBuffer_release(b); return;
    }
    AHardwareBuffer_Desc d; AHardwareBuffer_describe(b, &d);
    printf("  hijo: stride=%u (padre stride=%u) %ux%u\n", hello[1], d.stride, hello[2], hello[3]);
    if (hello[1] == d.stride) PASS("stride identico en ambos procesos");
    else FAIL("stride distinto entre procesos");
    for (uint32_t seed = 1; seed <= 5; seed++) {
        void *p = NULL;
        if (AHardwareBuffer_lock(b, AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN | AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, NULL, &p)) { FAIL("lock padre"); break; }
        fill(p, d.stride, d.width, d.height, seed);
        AHardwareBuffer_unlock(b, NULL);
        write(cmd[1], &seed, sizeof seed);
        uint32_t rr[4];
        if (read(res[0], rr, sizeof rr) != sizeof rr) { FAIL("sin resultado del hijo"); break; }
        if (rr[0] == 0) PASS("frame %u: el 'X server' ve el contenido escrito por CPU (0 diferencias)", seed);
        else FAIL("frame %u: %u pixeles distintos, primero en (%u,%u) leyo 0x%08x", seed, rr[0], rr[1], rr[2], rr[3]);
    }
    uint32_t quit = 0xFFFFFFFFu;
    write(cmd[1], &quit, sizeof quit);
    waitpid(pid, NULL, 0);
    AHardwareBuffer_release(b);
}

static void test_dmaheap(const char *path, size_t len) {
    printf("\n== C) dma-heap %s (%zu bytes) -- ruta 'dmaheap' de wrapper_allocate_memory_dmaheap\n", path, len);
    int hfd = open(path, O_RDONLY | O_CLOEXEC);
    if (hfd < 0) { FAIL("open(%s) errno=%d (%s)", path, errno, strerror(errno)); return; }
    struct dma_heap_allocation_data a = {.len = len, .fd = 0, .fd_flags = O_RDWR | O_CLOEXEC, .heap_flags = 0};
    int r;
    do { r = ioctl(hfd, DMA_HEAP_IOCTL_ALLOC, &a); } while (r < 0 && (errno == EAGAIN || errno == EINTR));
    if (r < 0) { FAIL("DMA_HEAP_IOCTL_ALLOC errno=%d (%s)", errno, strerror(errno)); close(hfd); return; }
    PASS("DMA_HEAP_IOCTL_ALLOC -> fd=%u", a.fd);
    off_t sz = lseek(a.fd, 0, SEEK_END);
    if ((size_t)sz == len) PASS("lseek(SEEK_END)=%lld (lo usa MapMemory2KHR)", (long long)sz); else FAIL("lseek(SEEK_END)=%lld != %zu", (long long)sz, len);
    uint32_t *p = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, a.fd, 0);
    if (p == MAP_FAILED) { FAIL("mmap(MAP_SHARED) errno=%d", errno); return; }
    struct dma_buf_sync s = {.flags = DMA_BUF_SYNC_START | DMA_BUF_SYNC_RW};
    int rs = ioctl(a.fd, DMA_BUF_IOCTL_SYNC, &s);
    for (size_t i = 0; i < len / 4; i++) p[i] = (uint32_t)i * 2654435761u;
    s.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_RW;
    ioctl(a.fd, DMA_BUF_IOCTL_SYNC, &s);
    size_t bad = 0;
    for (size_t i = 0; i < len / 4; i++) if (p[i] != (uint32_t)i * 2654435761u) bad++;
    if (!bad) PASS("mmap RW OK (DMA_BUF_IOCTL_SYNC start -> %d)", rs); else FAIL("mmap RW: %zu diferencias", bad);
    void *hole = mmap(NULL, len, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    void *q = mmap(hole, len, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, a.fd, 0);   // MapMemory2KHR 'placed'
    if (q == hole && ((uint32_t *)q)[12345] == 12345u * 2654435761u) PASS("mmap(MAP_FIXED) (memoria 'placed') OK y ve los mismos datos");
    else FAIL("mmap(MAP_FIXED) fallo o datos distintos");
    munmap(p, len); munmap(hole, len);
    close(a.fd); close(hfd);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    p_getNativeHandle = (PFN_gnh)dlsym(RTLD_DEFAULT, "AHardwareBuffer_getNativeHandle");
    printf("== 0) entorno\n");
    props();
    printf("\n== A) AHardwareBuffer_allocate con los descriptores del Wrapper / Winlator\n");
    for (unsigned i = 0; i < sizeof CFGS / sizeof *CFGS; i++) {
        const cfg_t *c = &CFGS[i];
        AHardwareBuffer_Desc d = {.width = c->w, .height = c->h, .layers = 1, .format = c->fmt, .usage = c->usage};
        printf("- %s\n", c->name);
        int sup = AHardwareBuffer_isSupported(&d);
        AHardwareBuffer *b = NULL;
        int r = AHardwareBuffer_allocate(&d, &b);
        if (r != 0 || !b) { FAIL("allocate fmt=%u usage=0x%llx -> %d (isSupported=%d)", c->fmt, (unsigned long long)c->usage, r, sup); continue; }
        AHardwareBuffer_Desc o; AHardwareBuffer_describe(b, &o);
        printf("    describe: %ux%u layers=%u format=%u usage=0x%llx stride(px)=%u  (stride*4=%u B, isSupported=%d)\n",
               o.width, o.height, o.layers, o.format, (unsigned long long)o.usage, o.stride, o.stride * 4, sup);
        print_handle(b);
        void *p = NULL;
        r = AHardwareBuffer_lock(b, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, NULL, &p);
        if (r == 0 && p) {
            fill(p, o.stride, o.width, o.height, 7);
            uint32_t fx, fy, g, e;
            uint64_t bad = verify(p, o.stride, o.width, o.height, 7, &fx, &fy, &g, &e);
            AHardwareBuffer_unlock(b, NULL);
            if (!bad) PASS("lock(CPU_WRITE_OFTEN) + escritura/lectura CPU coherente"); else FAIL("lectura CPU tras escritura CPU: %llu diferencias", (unsigned long long)bad);
        } else FAIL("AHardwareBuffer_lock(0x30) -> %d", r);
        PASS("allocate ok");
        AHardwareBuffer_release(b);
    }
    test_ahb(0);
    test_ahb(1);
    test_dmaheap("/dev/dma_heap/system-uncached", 4u << 20);
    test_dmaheap("/dev/dma_heap/system", 4u << 20);
    int ion = open("/dev/ion", O_RDONLY);
    printf("\n== D) /dev/ion (fallback del Wrapper): open -> %d (errno=%d)\n", ion, ion < 0 ? errno : 0);
    printf("\nRESUMEN: %d PASS, %d FAIL\n", g_pass, g_fail);
    (void)argc; (void)argv;
    return g_fail ? 1 : 0;
}
