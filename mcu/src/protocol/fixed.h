/*
 * Float to fixed-point conversion for FPGA registers. Rounds to nearest
 * (half away from zero), saturates to the format's range, and returns the
 * value sign-extended to 32 bits.
 */
#ifndef FIXED_H
#define FIXED_H

#include <stdint.h>

int32_t fixed_from_float(float v, unsigned frac_bits, unsigned total_bits);
float fixed_to_float(int32_t v, unsigned frac_bits);

#define Q4_20(x) ((uint32_t)fixed_from_float((x), 20u, 25u)) /* gains */
#define Q2_22(x) ((uint32_t)fixed_from_float((x), 22u, 25u)) /* coefficients */
#define Q5_26(x) ((uint32_t)fixed_from_float((x), 26u, 32u)) /* audio levels */

#endif /* FIXED_H */
