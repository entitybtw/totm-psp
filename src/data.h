/* The game data: the builder's container, stored as the DATA.PSAR of the
 * EBOOT.PBP that runs (or, for host and emulator tests, a .DAT file next to it:
 * TOTM.DAT for the first game, COLOR.DAT for Color).
 *
 * Layout (little endian, every offset from the start, payloads 64-aligned):
 *   "TOTMDAT1" u32 count, then count x { char name[24]; u32 offset, size; } */
#ifndef TOTM_DATA_H
#define TOTM_DATA_H
typedef struct { const void *ptr; unsigned size; } DataBlob;
/* argv0: the path of the running EBOOT.PBP; file: the .DAT name tried next to it
 * (at most 16 characters); 0 when the data is missing or bad */
int data_load(const char *argv0, const char *file);
/* an entry by name; ptr is 0 when it is missing */
DataBlob data_get(const char *name);
/* "<dev>:/PSP/SAVEDATA/<game>" (file 0) or that folder + "/<file>", on the device the
 * EBOOT runs from (data_load's argv0): ef0 on a PSP Go's internal storage, else ms0.
 * data_save_mkdir makes the folder. */
const char *data_save_path(char *out, unsigned n, const char *game, const char *file);
void data_save_mkdir(const char *game);
#endif
