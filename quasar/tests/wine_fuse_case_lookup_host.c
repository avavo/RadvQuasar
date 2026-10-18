/* SPDX-License-Identifier: MIT.
 * Compile Wine's real find_file_in_dir() chain, extracted from dlls/ntdll/unix/file.c by
 * quasar/scripts/test-wine-fuse-case-host.py, against a mock filesystem that counts the
 * syscalls it makes: ext4, ext4 with casefold, VFAT, a case-sensitive FUSE mount (sshfs)
 * and Android's case-insensitive FUSE shared storage (/storage/emulated, MediaProvider).
 * Prints one JSON line per lookup; the runner compares the original and patched code. */
#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef ENOTTY
#define ENOTTY 25
#endif

/* Wine types and helpers used by the extracted code */
typedef unsigned short WCHAR;
typedef WCHAR *LPWSTR;
typedef const WCHAR *LPCWSTR;
typedef int BOOL;
typedef unsigned char BOOLEAN;
typedef unsigned int ULONG;
typedef unsigned int NTSTATUS;
#define TRUE 1
#define FALSE 0
#define STATUS_SUCCESS 0u
#define STATUS_OBJECT_NAME_NOT_FOUND 0xc0000034u
#define STATUS_OBJECT_PATH_NOT_FOUND 0xc000003au
#define STATUS_ACCESS_DENIED 0xc0000022u
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define TRACE(...) ((void)0)
#define WARN(...) ((void)0)

static const BOOL is_case_sensitive = FALSE;

static WCHAR q_towlower( WCHAR c ) { return (c >= 'A' && c <= 'Z') ? c + 'a' - 'A' : c; }
static WCHAR q_towupper( WCHAR c ) { return (c >= 'a' && c <= 'z') ? c + 'A' - 'a' : c; }

static const WCHAR *q_wcschr( const WCHAR *str, WCHAR ch )
{
    for ( ; *str; str++) if (*str == ch) return str;
    return ch ? NULL : str;
}

static int q_wcsnicmp( const WCHAR *a, const WCHAR *b, int n )
{
    int ret = 0;
    for ( ; n > 0; n--, a++, b++)
        if ((ret = q_towupper( *a ) - q_towupper( *b )) || !*a) break;
    return ret;
}

static int ntdll_wcstoumbs( const WCHAR *src, unsigned int srclen, char *dst, unsigned int dstlen, BOOL strict )
{
    unsigned int i;
    (void)strict;
    if (srclen > dstlen) return -1;
    for (i = 0; i < srclen; i++) dst[i] = (char)src[i];
    return srclen;
}

static int ntdll_umbstowcs( const char *src, unsigned int srclen, WCHAR *dst, unsigned int dstlen )
{
    unsigned int i;
    if (srclen > dstlen) srclen = dstlen;
    for (i = 0; i < srclen; i++) dst[i] = (unsigned char)src[i];
    return srclen;
}

static NTSTATUS errno_to_status( int err )
{
    if (err == ENOENT) return STATUS_OBJECT_NAME_NOT_FOUND;
    if (err == ENOTDIR) return STATUS_OBJECT_PATH_NOT_FOUND;
    return STATUS_ACCESS_DENIED;
}

typedef int pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER 0
static int lock_depth;
static void mutex_lock( pthread_mutex_t *mutex ) { (void)mutex; assert( lock_depth == 0 ); lock_depth++; }
static void mutex_unlock( pthread_mutex_t *mutex ) { (void)mutex; assert( lock_depth == 1 ); lock_depth--; }

/* POSIX layer, renamed so nothing collides with the host C library */
typedef uint64_t q_dev_t;
typedef uint64_t q_ino_t;
struct q_stat { q_dev_t st_dev; q_ino_t st_ino; unsigned int st_mode; };
struct q_statfs { int64_t f_type; };
struct q_dirent { char d_name[256]; };
typedef struct { int node, pos, fd, eof; struct q_dirent de; } q_DIR;
typedef struct { intptr_t d_ino; intptr_t d_off; unsigned short d_reclen; char d_name[256]; } KERNEL_DIRENT;

#define O_RDONLY    0
#define O_NONBLOCK  04000
#define O_DIRECTORY 0200000
#define AT_FDCWD    -100
#define AT_SYMLINK_NOFOLLOW 0x100
#define AT_NO_AUTOMOUNT     0x800
#define VFAT_IOCTL_READDIR_BOTH 0x82187201u
#define EXT2_IOC_GETFLAGS       0x80086601u
#define EXT4_CASEFOLD_FL        0x40000000

/* mock filesystem */
enum fs_kind { FS_EXT4, FS_VFAT, FS_FUSE };
struct device { enum fs_kind kind; BOOL folds; long long magic; };
static const struct device devices[] =
{
    { FS_EXT4, FALSE, 0 },
    { FS_EXT4, FALSE, 0xef53 },      /* 1: / and the Wine prefix (ext4/f2fs, case-sensitive) */
    { FS_FUSE, TRUE,  0x65735546 },  /* 2: /storage/emulated, Android MediaProvider FUSE */
    { FS_FUSE, FALSE, 0x65735546 },  /* 3: /mnt/sshfs, case-sensitive FUSE */
    { FS_VFAT, TRUE,  0x4d44 },      /* 4: /mnt/usb, VFAT */
    { FS_FUSE, TRUE,  0x65735546 },  /* 5: /mnt/num, case-insensitive FUSE with numeric names */
    { FS_FUSE, TRUE,  0x65735546 },  /* 6: /mnt/digits, nothing the probe can use */
};

struct node { const char *name, *short_name, *target; int parent, dev, is_dir, casefold; };
static struct node nodes[64];
static int node_count, cwd_node;

static int add( int parent, const char *name, int is_dir, int dev )
{
    struct node *n = &nodes[node_count];
    n->name = name;
    n->parent = parent;
    n->is_dir = is_dir;
    n->dev = dev ? dev : nodes[parent].dev;
    return node_count++;
}

struct counts { int stat, fstatat, statfs, fstatfs, open, close, ioctl_flags, ioctl_vfat, opendir, getdents, closedir, fuse; };
static struct counts c;
static int fds[64], vfat_pos[64];

static BOOL is_fuse( int node ) { return devices[nodes[node].dev].kind == FS_FUSE; }

static int ascii_casecmp( const char *a, const char *b )
{
    for ( ; *a && q_towlower( *a ) == q_towlower( *b ); a++, b++) ;
    return q_towlower( *a ) - q_towlower( *b );
}

static int lookup_child( int dir, const char *name, size_t len )
{
    BOOL folds = devices[nodes[dir].dev].folds || nodes[dir].casefold;
    char buf[256];
    int i;

    memcpy( buf, name, len );
    buf[len] = 0;
    for (i = 0; i < node_count; i++)
    {
        if (nodes[i].parent != dir || i == dir) continue;
        if (!strcmp( nodes[i].name, buf )) return i;
        if (folds && !ascii_casecmp( nodes[i].name, buf )) return i;
        if (nodes[i].short_name && !ascii_casecmp( nodes[i].short_name, buf )) return i;
    }
    if (is_fuse( dir )) c.fuse++;  /* negative lookups always reach the FUSE daemon */
    return -1;
}

static int resolve( int start, const char *path, BOOL follow_last, int depth )
{
    int node = path[0] == '/' ? 0 : start;
    const char *p = path, *end;

    if (depth > 8) return -ELOOP;
    while (*p)
    {
        while (*p == '/') p++;
        if (!*p) break;
        for (end = p; *end && *end != '/'; end++) ;
        if (end - p == 1 && p[0] == '.') { p = end; continue; }
        if (!nodes[node].is_dir) return -ENOTDIR;
        if (end - p == 2 && p[0] == '.' && p[1] == '.') node = nodes[node].parent < 0 ? 0 : nodes[node].parent;
        else if ((node = lookup_child( node, p, end - p )) == -1) return -ENOENT;
        while (*end == '/') end++;
        if (nodes[node].target && (*end || follow_last))
        {
            node = resolve( 0, nodes[node].target, TRUE, depth + 1 );
            if (node < 0) return node;
        }
        p = end;
    }
    return node;
}

static int fail( int err ) { errno = err; return -1; }

static void fill_stat( int node, struct q_stat *st )
{
    st->st_dev = nodes[node].dev;
    st->st_ino = node + 100;
    st->st_mode = nodes[node].is_dir ? 0040000 : 0100000;
}

static int q_fstatat( int dir_fd, const char *path, struct q_stat *st, int flags )
{
    int node = resolve( dir_fd == AT_FDCWD ? cwd_node : fds[dir_fd], path, !(flags & AT_SYMLINK_NOFOLLOW), 0 );
    c.fstatat++;
    if (node < 0) return fail( -node );
    fill_stat( node, st );
    return 0;
}

static int q_stat( const char *path, struct q_stat *st )
{
    int ret = q_fstatat( AT_FDCWD, path, st, 0 );
    c.fstatat--;
    c.stat++;
    return ret;
}

static int alloc_fd( int node )
{
    int fd;
    for (fd = 3; fd < (int)ARRAY_SIZE( fds ); fd++) if (fds[fd] == -1) break;
    assert( fd < (int)ARRAY_SIZE( fds ) );
    fds[fd] = node;
    vfat_pos[fd] = 0;
    return fd;
}

static int q_open( const char *path, int flags )
{
    int node = resolve( cwd_node, path, TRUE, 0 );
    c.open++;
    if (node < 0) return fail( -node );
    if ((flags & O_DIRECTORY) && !nodes[node].is_dir) return fail( ENOTDIR );
    if (is_fuse( node )) c.fuse++;
    return alloc_fd( node );
}

static int q_close( int fd )
{
    c.close++;
    if (is_fuse( fds[fd] )) c.fuse++;
    fds[fd] = -1;
    return 0;
}

static void set_statfs( int node, struct q_statfs *stfs ) { stfs->f_type = devices[nodes[node].dev].magic; }

static int q_statfs( const char *path, struct q_statfs *stfs )
{
    int node = resolve( cwd_node, path, TRUE, 0 );
    c.statfs++;
    if (node < 0) return fail( -node );
    if (is_fuse( node )) c.fuse++;
    set_statfs( node, stfs );
    return 0;
}

static int q_fstatfs( int fd, struct q_statfs *stfs )
{
    c.fstatfs++;
    if (is_fuse( fds[fd] )) c.fuse++;
    set_statfs( fds[fd], stfs );
    return 0;
}

static int q_ioctl( int fd, unsigned int request, ... )
{
    int node = fds[fd], i, seen = 0;
    intptr_t arg;
    va_list args;

    va_start( args, request );
    arg = va_arg( args, intptr_t );
    va_end( args );
    if (is_fuse( node )) c.fuse++;
    if (request == EXT2_IOC_GETFLAGS)
    {
        c.ioctl_flags++;
        if (devices[nodes[node].dev].kind != FS_EXT4) return fail( ENOTTY );
        *(int *)arg = nodes[node].casefold ? EXT4_CASEFOLD_FL : 0;
        return 0;
    }
    assert( request == VFAT_IOCTL_READDIR_BOTH );
    c.ioctl_vfat++;
    if (devices[nodes[node].dev].kind != FS_VFAT) return fail( ENOTTY );
    {
        KERNEL_DIRENT *kde = (KERNEL_DIRENT *)arg;
        memset( kde, 0, 2 * sizeof(*kde) );
        for (i = 0; i < node_count; i++)
        {
            if (nodes[i].parent != node || i == node) continue;
            if (seen++ < vfat_pos[fd]) continue;
            vfat_pos[fd]++;
            kde[0].d_reclen = 1;
            strcpy( kde[0].d_name, nodes[i].short_name ? nodes[i].short_name : nodes[i].name );
            if (nodes[i].short_name) strcpy( kde[1].d_name, nodes[i].name );
            return 0;
        }
        vfat_pos[fd] = 0;
        return 0;
    }
}

static q_DIR *q_opendir( const char *path )
{
    int node = resolve( cwd_node, path, TRUE, 0 );
    q_DIR *dir;

    c.opendir++;
    if (node < 0) { errno = -node; return NULL; }
    if (!nodes[node].is_dir) { errno = ENOTDIR; return NULL; }
    if (is_fuse( node )) c.fuse++;
    dir = calloc( 1, sizeof(*dir) );
    dir->node = node;
    dir->fd = -1;
    return dir;
}

static struct q_dirent *q_readdir( q_DIR *dir )
{
    int i, seen = 0;

    if (dir->eof) return NULL;
    if (!dir->pos)  /* the whole listing comes back in one getdents64 */
    {
        c.getdents++;
        if (is_fuse( dir->node )) c.fuse++;
    }
    if (dir->pos < 2)
    {
        strcpy( dir->de.d_name, dir->pos++ ? ".." : "." );
        return &dir->de;
    }
    for (i = 0; i < node_count; i++)
    {
        if (nodes[i].parent != dir->node || i == dir->node) continue;
        if (seen++ < dir->pos - 2) continue;
        dir->pos++;
        strcpy( dir->de.d_name, nodes[i].name );
        return &dir->de;
    }
    c.getdents++;  /* and a last one returns 0 */
    if (is_fuse( dir->node )) c.fuse++;
    dir->eof = 1;
    return NULL;
}

static int q_dirfd( q_DIR *dir )
{
    if (dir->fd == -1) dir->fd = alloc_fd( dir->node );
    return dir->fd;
}

static int q_closedir( q_DIR *dir )
{
    c.closedir++;
    if (is_fuse( dir->node )) c.fuse++;
    if (dir->fd != -1) fds[dir->fd] = -1;
    free( dir );
    return 0;
}

#define stat q_stat
#define statfs q_statfs
#define fstatfs q_fstatfs
#define fstatat q_fstatat
#define open q_open
#define close q_close
#define ioctl q_ioctl
#define opendir q_opendir
#define readdir q_readdir
#define closedir q_closedir
#define dirfd q_dirfd
#define DIR q_DIR
#define dirent q_dirent
#define dev_t q_dev_t
#define towlower q_towlower
#define towupper q_towupper
#define wcschr q_wcschr
#define wcsnicmp q_wcsnicmp
#define __linux__ 1
#ifdef TEST_ANDROID
#define __ANDROID__ 1
#endif
#define long intptr_t  /* Wine passes pointers as (long); long is 32-bit on the Windows host */
#include "tested_lookup.inc"
#undef long
#undef stat
#undef statfs
#undef fstatfs
#undef fstatat
#undef open
#undef close
#undef ioctl
#undef opendir
#undef readdir
#undef closedir
#undef dirfd
#undef DIR
#undef dirent
#undef dev_t

static void build_tree(void)
{
    int root, data, prefix, dosdev, drive_c, games, casefold, storage, emulated, zero, download, fgames, re4, mnt, ssh, cio, usb, num, digits;

    memset( nodes, 0, sizeof(nodes) );
    node_count = 0;
    root = add( -1, "", 1, 1 );
    data = add( root, "data", 1, 0 );
    prefix = add( data, "prefix", 1, 0 );
    dosdev = add( prefix, "dosdevices", 1, 0 );
    nodes[add( dosdev, "d:", 0, 0 )].target = "/storage/emulated/0/Download";
    drive_c = add( prefix, "drive_c", 1, 0 );
    games = add( drive_c, "Games", 1, 0 );
    add( games, "RE4.exe", 0, 0 );
    add( games, "Program Files", 1, 0 );
    casefold = add( data, "casefold", 1, 0 );
    nodes[casefold].casefold = 1;
    add( casefold, "Game.exe", 0, 0 );
    storage = add( root, "storage", 1, 0 );
    emulated = add( storage, "emulated", 1, 2 );  /* mount point of the FUSE device */
    zero = add( emulated, "0", 1, 0 );
    download = add( zero, "Download", 1, 0 );
    fgames = add( download, "Games", 1, 0 );
    re4 = add( fgames, "RE4", 1, 0 );
    add( re4, "re4.exe", 0, 0 );
    add( re4, "Re_Chunk_000.pak", 0, 0 );
    add( re4, "dlc", 1, 0 );
    add( download, "Empty", 1, 0 );
    mnt = add( root, "mnt", 1, 0 );
    ssh = add( mnt, "sshfs", 1, 3 );
    add( ssh, "Data", 1, 0 );
    add( ssh, "readme.txt", 0, 0 );
    cio = add( ssh, "withciopfs", 1, 0 );
    add( cio, ".ciopfs", 0, 0 );
    add( cio, "Data2", 1, 0 );
    usb = add( mnt, "usb", 1, 4 );
    nodes[add( usb, "Program Files", 1, 0 )].short_name = "PROGRA~1";
    nodes[add( usb, "LongFileName.txt", 0, 0 )].short_name = "LONGFI~1.TXT";
    add( usb, "AUTORUN.INF", 0, 0 );
    num = add( mnt, "num", 1, 5 );
    add( add( num, "0", 1, 0 ), "Save1", 0, 0 );
    add( num, "1", 1, 0 );
    digits = add( mnt, "digits", 1, 6 );
    add( digits, "1", 0, 0 );
    add( digits, "2", 0, 0 );
    cwd_node = root;
    memset( fds, -1, sizeof(fds) );
}

static int find_node( const char *path ) { return resolve( 0, path, TRUE, 0 ); }

static void lookup( const char *scenario, const char *cwd, const char *dir, const char *name )
{
    char unix_name[1024];
    WCHAR nameW[256];
    int i, len = strlen( name ), pos = strlen( dir ), open_fds = 0;
    NTSTATUS status;

    for (i = 0; i < len; i++) nameW[i] = (unsigned char)name[i];
    strcpy( unix_name, dir );
    cwd_node = cwd ? find_node( cwd ) : 0;
    assert( cwd_node >= 0 );
    memset( &c, 0, sizeof(c) );
    status = find_file_in_dir( unix_name, pos, nameW, len, FALSE );
    assert( lock_depth == 0 );
    for (i = 3; i < (int)ARRAY_SIZE( fds ); i++) open_fds += fds[i] != -1;
    assert( !open_fds );
    printf( "{\"scenario\": \"%s\", \"dir\": \"%s\", \"name\": \"%s\", \"status\": \"%08x\", \"result\": \"%s\", "
            "\"stat\": %d, \"fstatat\": %d, \"statfs\": %d, \"fstatfs\": %d, \"open\": %d, \"close\": %d, "
            "\"ioctl_getflags\": %d, \"ioctl_vfat\": %d, \"opendir\": %d, \"getdents64\": %d, \"closedir\": %d, "
            "\"fuse_requests\": %d}\n",
            scenario, dir, name, status, status ? "" : unix_name, c.stat, c.fstatat, c.statfs, c.fstatfs,
            c.open, c.close, c.ioctl_flags, c.ioctl_vfat, c.opendir, c.getdents, c.closedir, c.fuse );
}

int main(void)
{
    static const char re4[] = "/data/prefix/dosdevices/d:/Games/RE4";
    WCHAR longW[] = { 'R','e','_','C','h','u','n','k','_','0','0','0','.','p','a','k' }, shortW[12];
    char hashed[13];
    int i, len;

    build_tree();
    len = hash_short_file_name( longW, ARRAY_SIZE( longW ), shortW );
    for (i = 0; i < len; i++) hashed[i] = (char)shortW[i];
    hashed[len] = 0;

    lookup( "fuse_ci_83_missing_first", NULL, re4, "natives" );
    lookup( "fuse_ci_83_missing_cached", NULL, re4, "natives" );
    lookup( "fuse_ci_83_missing_cached_upper", NULL, re4, "STM" );
    lookup( "fuse_ci_long_missing", NULL, re4, "_Authoring" );
    lookup( "fuse_ci_wrong_case_exists", NULL, re4, "RE4.EXE" );
    lookup( "fuse_ci_hashed_short_name", NULL, re4, hashed );
    lookup( "fuse_ci_hashed_shape_missing", NULL, re4, "NATI~ABC" );
    lookup( "fuse_ci_relative_dot", re4, ".", "natives" );
    lookup( "fuse_ci_empty_dir", NULL, "/storage/emulated/0/Download/Empty", "natives" );
    lookup( "ext4_wrong_case", NULL, "/data/prefix/drive_c/Games", "re4.EXE" );
    lookup( "ext4_83_missing", NULL, "/data/prefix/drive_c/Games", "natives" );
    lookup( "ext4_long_missing", NULL, "/data/prefix/drive_c/Games", "_Authoring" );
    lookup( "ext4_long_wrong_case", NULL, "/data/prefix/drive_c/Games", "program files" );
    lookup( "ext4_casefold_83_missing", NULL, "/data/casefold", "natives" );
    lookup( "vfat_short_name", NULL, "/mnt/usb", "PROGRA~1" );
    lookup( "vfat_83_missing", NULL, "/mnt/usb", "natives" );
    lookup( "sshfs_first_lookup", NULL, "/mnt/sshfs", "_Authoring" );
    lookup( "sshfs_wrong_case", NULL, "/mnt/sshfs", "data" );
    lookup( "sshfs_83_missing", NULL, "/mnt/sshfs", "natives" );
    lookup( "sshfs_ciopfs_83_missing", NULL, "/mnt/sshfs/withciopfs", "natives" );
    lookup( "fuse_num_root_undetermined", NULL, "/mnt/num", "natives" );
    lookup( "fuse_num_readdir_probe", NULL, "/mnt/num/0", "natives" );
    lookup( "fuse_num_cached", NULL, "/mnt/num/1", "natives" );
    for (i = 0; i <= 16; i++)
    {
        char scenario[64];
        sprintf( scenario, "fuse_digits_undetermined_%02d", i );
        lookup( scenario, NULL, "/mnt/digits", "natives" );
    }
    return 0;
}
