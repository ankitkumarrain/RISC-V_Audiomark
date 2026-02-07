#include "q15_axpy.h"
#include <stdint.h>

/*
 * Scalar Reference Implementation
 * Computes: y[i] = sat_q15(a[i] + alpha * b[i])
 * 
 * Q15 Format: Fixed-point with 15 fractional bits
 * Range: [-1.0, 0.999969] mapped to [-32768, 32767]
 * 
 * Saturating arithmetic ensures results stay within Q15 range
 */

/* Saturating Q15 multiply: (a * b) >> 15 with saturation */
static inline int16_t q15_mul_sat(int16_t a, int16_t b) {
    int32_t product = (int32_t)a * (int32_t)b;
    
    /* Q15 multiplication requires right shift by 15 */
    product = (product + (1 << 14)) >> 15;  /* Round and shift */
    
    /* Saturate to Q15 range */
    if (product > 32767) return 32767;
    if (product < -32768) return -32768;
    return (int16_t)product;
}

/* Saturating Q15 add with overflow protection */
static inline int16_t q15_add_sat(int16_t a, int16_t b) {
    int32_t sum = (int32_t)a + (int32_t)b;
    
    /* Saturate to Q15 range */
    if (sum > 32767) return 32767;
    if (sum < -32768) return -32768;
    return (int16_t)sum;
}

void q15_axpy_scalar(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha) {
    for (int i = 0; i < n; i++) {
        int16_t prod = q15_mul_sat(alpha, b[i]);
        y[i] = q15_add_sat(a[i], prod);
    }
}