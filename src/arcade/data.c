#include "data.h"
#include <string.h>

tm_map tm_sections[TM_SECTIONS];
uint16_t tm_section_first[15];
uint8_t tm_section_count[15];

int tm_load_sections(const uint8_t *blob, uint32_t len)
{
    uint32_t p = 0;
    int n = 0, t, last = 0;
    memset(tm_section_count, 0, sizeof tm_section_count);
    while (p < len) {
        uint8_t type, size;
        if (p + 2 > len || n >= TM_SECTIONS) return 0;
        type = blob[p]; size = blob[p + 1];
        if (type > 14 || type < last || !size || size % 13 || size / 13 > 16 || p + 2 + size > len) return 0;
        if (!tm_section_count[type]) tm_section_first[type] = (uint16_t)n;
        tm_section_count[type]++;
        tm_sections[n].cells = blob + p + 2;
        tm_sections[n].w = 13;
        tm_sections[n].h = (uint8_t)(size / 13);
        tm_sections[n].extra = type;
        last = type; ++n; p += 2u + size;
    }
    if (n != TM_SECTIONS) return 0;
    for (t = 0; t < 15; ++t) if (!tm_section_count[t]) return 0;
    return 1;
}
