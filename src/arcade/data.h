/* Arcade section data for the NumPlay arcade port, loaded at run time from the
 * Android game's own "sections" TextAsset (builder/totm_builder/totm_extract.py --sections ->
 * build/TombOfTheMask/sections.bin). Replaces NumPlay's generated data.c: the
 * blob is identical to the one NumPlay packs, so section indices match. */
#ifndef TM_DATA_H
#define TM_DATA_H
#include <stdint.h>

typedef struct { const uint8_t *cells; uint8_t w, h, extra; } tm_map;   /* extra: section type */
#define TM_SECTIONS 517
extern tm_map tm_sections[TM_SECTIONS];
extern uint16_t tm_section_first[15];
extern uint8_t tm_section_count[15];

/* Parses the blob (kept by reference). Returns 1 when it has exactly 517
 * 13-wide sections grouped by type 0..14 and every type is present. */
int tm_load_sections(const uint8_t *blob, uint32_t len);
#endif
