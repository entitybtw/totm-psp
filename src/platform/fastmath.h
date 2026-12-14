/* fastmath.h -- floorf / ceilf as single Allegrex FPU instructions.
 *
 * newlib's floorf is a library call of bit fiddling; the draw path snaps every
 * sprite corner to whole pixels with it, a few thousand calls a frame.
 * floor.w.s / ceil.w.s convert to an int in one instruction; floats of 2^23
 * and more are whole numbers already (and NaN / inf pass through), so the
 * result equals floorf / ceilf for every input except the sign of zero: the
 * int round trip gives +0.0 where libm gives -0.0 (fm_ceilf(-0.5f),
 * fm_floorf(-0.0f)).  Nothing here divides by or tests the sign of a snapped
 * pixel.  Host builds use libm. */
#ifndef TOTM_FASTMATH_H
#define TOTM_FASTMATH_H
#include <math.h>

#ifdef __psp__
static inline float fm_floorf(float x)
{
    return __builtin_fabsf(x) < 8388608.0f ? (float)__builtin_allegrex_floor_w_s(x) : x;
}
static inline float fm_ceilf(float x)
{
    return __builtin_fabsf(x) < 8388608.0f ? (float)__builtin_allegrex_ceil_w_s(x) : x;
}
#else
static inline float fm_floorf(float x) { return floorf(x); }
static inline float fm_ceilf(float x) { return ceilf(x); }
#endif

#endif
