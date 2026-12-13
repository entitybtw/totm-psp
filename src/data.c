#include "data.h"
#include <pspiofilemgr.h>
#include <malloc.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#if defined(TOTM_BOOT_TEST) || defined(COLOR_BOOT_TEST)
#include <pspiofilemgr.h>
static void note(const char *m) { sceIoDevctl("emulator:", 2, (void *)m, strlen(m), 0, 0); }
#else
#define note(m) ((void)0)
#endif

typedef struct { char name[24]; uint32_t offset, size; } Entry;

static uint8_t *blob;
static uint32_t blob_size;
static char save_dev[4] = "ms0";   /* the EBOOT's device: ef0 or ms0 */

/* size bytes at offset of path into a fresh 64-aligned buffer */
static int load_range(const char *path, uint32_t offset, uint32_t size)
{
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    uint32_t done = 0;
    if (fd < 0) return 0;
    blob = memalign(64, size ? size : 1);
    if (blob && sceIoLseek(fd, offset, PSP_SEEK_SET) == (SceOff)offset)
        while (done < size) {
            int n = sceIoRead(fd, blob + done, size - done > 0x40000 ? 0x40000 : size - done);
            if (n <= 0) break;
            done += (uint32_t)n;
        }
    sceIoClose(fd);
    if (!blob || done != size) { free(blob); blob = 0; return 0; }
    blob_size = size;
    return 1;
}

static int valid(void)
{
    uint32_t count, i;
    const Entry *e;
    if (blob_size < 12 || memcmp(blob, "TOTMDAT1", 8)) return 0;
    memcpy(&count, blob + 8, 4);
    if (count > 256 || 12 + count * sizeof(Entry) > blob_size) return 0;
    e = (const Entry *)(blob + 12);
    for (i = 0; i < count; ++i)
        if (e[i].offset > blob_size || e[i].size > blob_size - e[i].offset || (e[i].offset & 63)) return 0;
    return 1;
}

int data_load(const char *argv0, const char *file)
{
    char path[256];
    char *slash;
    if (argv0 && (argv0[0] == 'e' || argv0[0] == 'E') && (argv0[1] == 'f' || argv0[1] == 'F') && argv0[2] == '0' &&
        argv0[3] == ':')
        memcpy(save_dev, "ef0", 3);
    if (argv0) {
        SceUID fd = sceIoOpen(argv0, PSP_O_RDONLY, 0);
        if (fd >= 0) {
            uint32_t head[10];
            SceOff end = sceIoLseek(fd, 0, PSP_SEEK_END);
            int ok = sceIoLseek(fd, 0, PSP_SEEK_SET) == 0 && sceIoRead(fd, head, sizeof head) == sizeof head;
            sceIoClose(fd);
            /* PBP: "\0PBP", version, the offsets of its 8 parts; the last is DATA.PSAR */
            if (ok && !memcmp(head, "\0PBP", 4) && head[9] < (uint32_t)end &&
                load_range(argv0, head[9], (uint32_t)end - head[9]) && valid()) { note("DATA from EBOOT.PBP\n"); return 1; }
            free(blob); blob = 0;
        }
    }
    if (strlen(file) > 16) return 0;
    strcpy(path, file);
    if (argv0 && strlen(argv0) < sizeof path - 18 && (slash = strrchr(strcpy(path, argv0), '/')))
        strcpy(slash + 1, file);
    {
        SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
        SceOff end;
        if (fd < 0) return 0;
        end = sceIoLseek(fd, 0, PSP_SEEK_END);
        sceIoClose(fd);
        if (end <= 0 || !load_range(path, 0, (uint32_t)end)) return 0;
    }
    if (valid()) { note("DATA from the .DAT file\n"); return 1; }
    free(blob); blob = 0;
    return 0;
}

DataBlob data_get(const char *name)
{
    DataBlob b = {0, 0};
    uint32_t count, i;
    const Entry *e;
    if (!blob) return b;
    memcpy(&count, blob + 8, 4);
    e = (const Entry *)(blob + 12);
    for (i = 0; i < count; ++i)
        if (!strncmp(e[i].name, name, sizeof e[i].name)) {
            b.ptr = blob + e[i].offset; b.size = e[i].size;
            break;
        }
    return b;
}

/* "<dev>:/PSP/SAVEDATA/<game>/<file><ext>"; file 0: the folder */
static const char *save_path(char *out, unsigned n, const char *game, const char *file, const char *ext)
{
    if (file) snprintf(out, n, "%s:/PSP/SAVEDATA/%s/%s%s", save_dev, game, file, ext);
    else snprintf(out, n, "%s:/PSP/SAVEDATA/%s", save_dev, game);
    return out;
}

int data_save_write(const char *game, const char *file, const void *buf, int len)
{
    char path[96], tmp[96];
    SceUID fd;
    int n;
    if (len <= 0) return 0;
    snprintf(path, sizeof path, "%s:/PSP/SAVEDATA", save_dev);
    sceIoMkdir(path, 0777);
    sceIoMkdir(save_path(path, sizeof path, game, 0, ""), 0777);
    save_path(path, sizeof path, game, file, "");
    save_path(tmp, sizeof tmp, game, file, ".TMP");
    fd = sceIoOpen(tmp, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return 0;
    n = sceIoWrite(fd, buf, len);
    sceIoClose(fd);
    if (n != len) { sceIoRemove(tmp); return 0; }
    sceIoRemove(path);                 /* the rename does not replace an existing file */
    return sceIoRename(tmp, path) >= 0;
}

static int read_file(const char *path, void *buf, int cap)
{
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    int n;
    if (fd < 0) return 0;
    n = sceIoRead(fd, buf, cap);
    sceIoClose(fd);
    return n > 0 ? n : 0;
}

int data_save_read(const char *game, const char *file, void *buf, int cap)
{
    char path[96];
    int n = read_file(save_path(path, sizeof path, game, file, ""), buf, cap);
    return n ? n : read_file(save_path(path, sizeof path, game, file, ".TMP"), buf, cap);
}

void data_save_remove(const char *game, const char *file)
{
    char path[96];
    sceIoRemove(save_path(path, sizeof path, game, file, ""));
    sceIoRemove(save_path(path, sizeof path, game, file, ".TMP"));
}
