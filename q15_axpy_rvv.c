#include "q15_axpy.h"
#include <stdint.h>
#include <riscv_vector.h>

/*
 * ============================================================================
 * RVV Q15 AXPY IMPLEMENTATIONS
 * ============================================================================
 * 
 * Computes: y[i] = sat_q15(a[i] + alpha * b[i])
 * 
 * Multiple implementations with different LMUL settings for various use cases:
 * - LMUL=1: Low register pressure, good for complex pipelines
 * - LMUL=2: Balanced approach
 * - LMUL=4: Higher throughput for most cases
 * - LMUL=8: Maximum throughput (default submission)
 * - Widening: Extra precision using 32-bit intermediates
 * 
 * KEY DESIGN DECISIONS:
 * 
 * 1. Saturating Multiply (vsmul):
 *    - Uses vsmul.vx for Q15 saturating multiply
 *    - Automatically handles scaling (>> 15) and saturation
 *    - Critical for maintaining Q15 semantics
 * 
 * 2. Saturating Add (vsadd):
 *    - Uses vsadd.vv for overflow-safe addition
 *    - Ensures final result stays in [-32768, 32767]
 * 
 * 3. Vector-Length Agnostic:
 *    - Uses vsetvl to handle arbitrary vector lengths
 *    - Works on RV32 and RV64
 *    - Automatically adapts to different VLEN implementations
 * 
 * 4. LMUL Trade-offs:
 *    - Higher LMUL = more elements per iteration (better throughput)
 *    - Lower LMUL = less register pressure (better for complex code)
 *    - Default: LMUL=8 for maximum performance on simple workloads
 * 
 * ============================================================================
 */

/* 
 * PRIMARY SUBMISSION: LMUL=8 (Maximum Throughput)
 * 
 * This is the main implementation requested in the challenge.
 * Optimized for highest throughput on machines with sufficient vector registers.
 * 
 * Algorithm:
 * 1. Set vector length for 16-bit elements with LMUL=8
 * 2. Load vectors a and b
 * 3. Compute alpha * b using saturating multiply (vsmul)
 * 4. Add to a using saturating add (vsadd)
 * 5. Store result
 * 6. Advance pointers and repeat
 */
void q15_axpy_rvv(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha) {
    size_t avl = n;  /* Available elements to process */
    
    while (avl > 0) {
        /* Set vector length: as many 16-bit elements as hardware supports */
        size_t vl = __riscv_vsetvl_e16m8(avl);
        
        /* Load input vectors */
        vint16m8_t va = __riscv_vle16_v_i16m8(a, vl);
        vint16m8_t vb = __riscv_vle16_v_i16m8(b, vl);
        
        /* Saturating Q15 multiply: alpha * b[i] with automatic scaling */
        vint16m8_t v_prod = __riscv_vsmul_vx_i16m8(vb, alpha, vl);
        
        /* Saturating add: a[i] + (alpha * b[i]) */
        vint16m8_t v_res = __riscv_vsadd_vv_i16m8(va, v_prod, vl);
        
        /* Store result */
        __riscv_vse16_v_i16m8(y, v_res, vl);
        
        /* Advance pointers */
        a += vl;
        b += vl;
        y += vl;
        avl -= vl;
    }
}

/* 
 * ALTERNATIVE: LMUL=1 (Low Register Pressure)
 * 
 * Best for:
 * - Complex algorithms with many live vector registers
 * - Machines with limited vector register file
 * - When interleaving with other vector operations
 * 
 * Trade-off: Lower throughput per iteration, but more flexible
 */
void q15_axpy_rvv_m1(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha) {
    size_t avl = n;
    
    while (avl > 0) {
        size_t vl = __riscv_vsetvl_e16m1(avl);
        
        vint16m1_t va = __riscv_vle16_v_i16m1(a, vl);
        vint16m1_t vb = __riscv_vle16_v_i16m1(b, vl);
        vint16m1_t v_prod = __riscv_vsmul_vx_i16m1(vb, alpha, vl);
        vint16m1_t v_res = __riscv_vsadd_vv_i16m1(va, v_prod, vl);
        
        __riscv_vse16_v_i16m1(y, v_res, vl);
        
        a += vl; 
        b += vl; 
        y += vl; 
        avl -= vl;
    }
}

/* 
 * ALTERNATIVE: LMUL=2 (Balanced)
 * 
 * Good middle ground between throughput and register pressure
 */
void q15_axpy_rvv_m2(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha) {
    size_t avl = n;
    
    while (avl > 0) {
        size_t vl = __riscv_vsetvl_e16m2(avl);
        
        vint16m2_t va = __riscv_vle16_v_i16m2(a, vl);
        vint16m2_t vb = __riscv_vle16_v_i16m2(b, vl);
        vint16m2_t v_prod = __riscv_vsmul_vx_i16m2(vb, alpha, vl);
        vint16m2_t v_res = __riscv_vsadd_vv_i16m2(va, v_prod, vl);
        
        __riscv_vse16_v_i16m2(y, v_res, vl);
        
        a += vl; 
        b += vl; 
        y += vl; 
        avl -= vl;
    }
}

/* 
 * ALTERNATIVE: LMUL=4 (High Throughput)
 * 
 * Often the sweet spot for many applications
 */
void q15_axpy_rvv_m4(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha) {
    size_t avl = n;
    
    while (avl > 0) {
        size_t vl = __riscv_vsetvl_e16m4(avl);
        
        vint16m4_t va = __riscv_vle16_v_i16m4(a, vl);
        vint16m4_t vb = __riscv_vle16_v_i16m4(b, vl);
        vint16m4_t v_prod = __riscv_vsmul_vx_i16m4(vb, alpha, vl);
        vint16m4_t v_res = __riscv_vsadd_vv_i16m4(va, v_prod, vl);
        
        __riscv_vse16_v_i16m4(y, v_res, vl);
        
        a += vl; 
        b += vl; 
        y += vl; 
        avl -= vl;
    }
}

/* 
 * ALTERNATIVE: Widening Multiply (Extra Precision)
 * 
 * Uses widening multiply (16-bit × 16-bit → 32-bit) for intermediate results.
 * This can provide better precision in some edge cases.
 * 
 * Algorithm:
 * 1. Widening multiply: vwmul produces 32-bit result
 * 2. Narrowing clip: vnclip scales back to 16-bit with saturation
 * 3. Saturating add as before
 * 
 * Trade-off: More instructions, but potentially better numerical properties
 */
void q15_axpy_rvv_widening(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha) {
    size_t avl = n;
    
    while (avl > 0) {
        /* Use LMUL=4 for 16-bit, which becomes LMUL=8 for 32-bit widened result */
        size_t vl = __riscv_vsetvl_e16m4(avl);
        
        vint16m4_t va = __riscv_vle16_v_i16m4(a, vl);
        vint16m4_t vb = __riscv_vle16_v_i16m4(b, vl);
        
        /* Widening multiply: 16-bit × 16-bit → 32-bit */
        vint32m8_t v_prod_wide = __riscv_vwmul_vx_i32m8(vb, alpha, vl);
        
        /* Narrowing clip: 32-bit >> 15 → 16-bit with saturation */
        vint16m4_t v_prod = __riscv_vnclip_wx_i16m4(v_prod_wide, 15, vl);
        
        /* Saturating add */
        vint16m4_t v_res = __riscv_vsadd_vv_i16m4(va, v_prod, vl);
        
        __riscv_vse16_v_i16m4(y, v_res, vl);
        
        a += vl; 
        b += vl; 
        y += vl; 
        avl -= vl;
    }
}