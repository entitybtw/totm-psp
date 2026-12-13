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
/* Save files live in "<dev>:/PSP/SAVEDATA/<game>/<file>", on the device the EBOOT runs
 * from (data_load's argv0): ef0 on a PSP Go's internal storage, else ms0.
 * data_save_write makes the folder and replaces the file whole: it writes <file>.TMP
 * and renames it over <file>, so power lost mid-write keeps the old save (or the new
 * one in .TMP, which data_save_read falls back to). 1 on success.
 * data_save_read: the bytes read (at most cap), 0 when there is no save. */
int data_save_write(const char *game, const char *file, const void *buf, int len);
int data_save_read(const char *game, const char *file, void *buf, int cap);
void data_save_remove(const char *game, const char *file);
#endif
