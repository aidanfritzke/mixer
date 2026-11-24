#include "fixed.h"

#include <math.h>

int32_t fixed_from_float(float v, unsigned frac_bits, unsigned total_bits)
{
    const int64_t max = ((int64_t)1 << (total_bits - 1u)) - 1;
    const int64_t min = -((int64_t)1 << (total_bits - 1u));

    if (isnan(v)) {
        return 0;
    }
    float scaled = ldexpf(v, (int)frac_bits);
    /* Compare in float before converting: out-of-range float to integer is undefined. */
    if (scaled >= ldexpf(1.0f, (int)(total_bits - 1u))) {
        return (int32_t)max;
    }
    if (scaled <= -ldexpf(1.0f, (int)(total_bits - 1u))) {
        return (int32_t)min;
    }
    float r = (scaled >= 0.0f) ? floorf(scaled + 0.5f) : ceilf(scaled - 0.5f);
    int64_t q = (int64_t)r;
    if (q > max) {
        q = max;
    }
    if (q < min) {
        q = min;
    }
    return (int32_t)q;
}

float fixed_to_float(int32_t v, unsigned frac_bits)
{
    return ldexpf((float)v, -(int)frac_bits);
}
