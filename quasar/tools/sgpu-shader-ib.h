/* Reference: vendor-capture-03-compute, successful Samsung shader dispatch.
 * No whole-stream replay: construct only compute SH state and dispatch.
 * Register offsets below are SET_SH_REG offsets observed in that capture;
 * names correlate with Samsung gc_10_4_0_offset_m2.h (not an ISA assertion).
 * Only bounded, explicitly selected relocation experiments are supported.
 */
static unsigned shreg(volatile uint32_t *p, unsigned n, uint32_t reg, uint32_t value)
{
    p[n++]=PACKET3(PACKET3_SET_SH_REG,1)|2; p[n++]=reg;p[n++]=value;return n;
}
static int shader_ib(volatile uint32_t *p, uint32_t value, uint64_t descriptor_va, uint64_t program_va, uint64_t metadata_va)
{
    unsigned n=0;
    /* Preamble state: user-data high-address convention, scratch disabled,
     * captured temporary-ring sizing, PGM_HI and per-dispatch accumulators. */
    const uint32_t state[][2]={
        {0x240,0x10000}, {0x210,0}, {0x211,0}, {0x218,0x180},
        {0x216,0xffffffff}, {0x217,0}, {0x219,0}, {0x21a,0},
        {0x20d,0}, {0x27d,0}, {0x224,0}, {0x225,0}, {0x226,0}, {0x227,0}, {0x20b,0},
        /* Thread dimensions, PGM_LO (0x100040000 >> 8), RSRC1/3,
         * user-data1 points into captured program metadata, RSRC2/limits. */
        {0x207,1},{0x208,1},{0x209,1},{0x20c,(uint32_t)(program_va>>8)},
        {0x212,0x002c0000},{0x228,0x80000030},{0x241,(uint32_t)metadata_va},
        {0x213,8},{0x215,0},{0x243,(uint32_t)descriptor_va},
    };
    for(unsigned i=0;i<sizeof(state)/sizeof(state[0]);i++) n=shreg(p,n,state[i][0],state[i][1]);
    n=shreg(p,n,0x242,value); /* Captured push constant; no CP write to output. */
    if (!getenv("SGPU_SKIP_DISPATCH")) {
        p[n++]=PACKET3(PACKET3_DISPATCH_DIRECT,3)|2;
        p[n++]=1;p[n++]=1;p[n++]=1;p[n++]=0xa045;
    } else {
        for(unsigned i=0;i<5;i++) p[n++]=PACKET3(PACKET3_NOP,0x3fff);
    }
    /* Captured compute ACQUIRE_MEM: full range, poll interval 10, GCR=0xc3a0.
     * GPU fence still mandatory; CPU CACHESYNC follows WAIT_CS. */
    p[n++]=PACKET3(PACKET3_ACQUIRE_MEM,6);
    p[n++]=0;p[n++]=0xffffffff;p[n++]=0xff;p[n++]=0;p[n++]=0;p[n++]=10;p[n++]=0xc3a0;
    return n<=IB_DWORDS ? 0:-EOVERFLOW;
}
static int load_reference(const char *variable,volatile uint32_t *dst)
{
    const char *path=getenv(variable);if(!path) return -EINVAL;
    FILE *f=fopen(path,"rb");if(!f) return -errno;
    size_t n=fread((void*)dst,1,BO_BYTES,f);int r=fclose(f);
    printf("reference=%s file=%s bytes=%zu close=%d\n",variable,path,n,r);
    return n==BO_BYTES && !r ? 0:-EIO;
}
