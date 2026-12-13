/* Host stand-ins for the PSP file calls src/common/pak.c uses (host tests only). */
#ifndef TEST_PSPIOFILEMGR_H
#define TEST_PSPIOFILEMGR_H
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
typedef int SceUID;
typedef struct { long long st_size; } SceIoStat;
#define PSP_O_RDONLY O_RDONLY
static inline int sceIoGetstat(const char *p, SceIoStat *s)
{
    struct stat st;
    if (stat(p, &st) != 0) return -1;
    s->st_size = st.st_size;
    return 0;
}
static inline SceUID sceIoOpen(const char *p, int f, int m) { (void)m; return open(p, f); }
static inline int sceIoRead(SceUID fd, void *b, unsigned n) { return (int)read(fd, b, n); }
static inline int sceIoClose(SceUID fd) { return close(fd); }
#endif
