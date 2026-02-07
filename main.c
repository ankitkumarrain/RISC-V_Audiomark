#include "q15_axpy.h"
#include <stdint.h>
#include <stddef.h>

#define N_ELEMENTS 1024

/*
 * ============================================================================
 * MINIMAL RUNTIME FOR NO_STDIO ENVIRONMENTS
 * ============================================================================
 * Provides basic I/O and startup for bare-metal RISC-V (QEMU Linux User mode)
 */
#if defined(NO_STDIO)
    
    /* Direct Linux syscall interface */
    static inline long syscall3(long n, long a0, long a1, long a2) {
        register long t0 __asm__("a7") = n;
        register long t1 __asm__("a0") = a0;
        register long t2 __asm__("a1") = a1;
        register long t3 __asm__("a2") = a2;
        __asm__ volatile ("ecall" : "+r"(t1) : "r"(t0), "r"(t2), "r"(t3) : "memory");
        return t1;
    }
    
    /* Exit syscall */
    void _exit(int status) {
        syscall3(93, status, 0, 0);  /* syscall 93 = exit */
        __builtin_unreachable();
    }
    
    /* Write syscall */
    long write(int fd, const void* buf, size_t count) {
        return syscall3(64, fd, (long)buf, (long)count);  /* syscall 64 = write */
    }
    
    /* Print string to stdout */
    void print_str(const char* s) {
        const char* p = s;
        while (*p) p++;
        write(1, s, p - s);
    }
    
    /* Print decimal number */
    void print_dec(long n) {
        char buf[32];
        int i = 0;
        
        if (n == 0) {
            buf[i++] = '0';
        } else {
            if (n < 0) {
                print_str("-");
                n = -n;
            }
            while (n > 0) {
                buf[i++] = '0' + (n % 10);
                n /= 10;
            }
        }
        
        /* Reverse digits */
        for (int j = 0; j < i / 2; j++) {
            char tmp = buf[j];
            buf[j] = buf[i - 1 - j];
            buf[i - 1 - j] = tmp;
        }
        
        write(1, buf, i);
    }
    
    /* Custom entry point */
    void __attribute__((section(".text.init"))) _start(void) {
        extern int main(void);
        int ret = main();
        _exit(ret);
    }
    
#endif

/*
 * ============================================================================
 * CYCLE COUNTER (RISC-V Performance Monitoring)
 * ============================================================================
 */
static inline uint64_t read_cycles(void) {
    uint64_t cycles;
    __asm__ volatile ("rdcycle %0" : "=r" (cycles));
    return cycles;
}

/*
 * ============================================================================
 * MAIN TEST HARNESS
 * ============================================================================
 * 
 * Test Strategy:
 * 1. Normal values: Linear progression to test basic functionality
 * 2. Edge cases: Values near saturation limits
 * 3. Verification: Compare RVV results bit-for-bit with scalar reference
 * 4. Benchmarking: Measure cycle count for performance analysis
 */
int main(void) {
    int n = N_ELEMENTS;
    
    /* Use static allocation to avoid stack overflow (8KB of data) */
    static int16_t a[N_ELEMENTS];
    static int16_t b[N_ELEMENTS];
    static int16_t y_scalar[N_ELEMENTS];
    static int16_t y_rvv[N_ELEMENTS];
    
    /* Q15 alpha value: 0x2000 ≈ 0.25 in Q15 format */
    int16_t alpha = 0x2000;
    
    /*
     * Test Data Initialization
     * - First n-10 elements: Normal linear values
     * - Last 10 elements: Saturation edge cases (values near max Q15)
     */
    for (int i = 0; i < n; i++) {
        a[i] = (int16_t)(i * 10);           /* 0, 10, 20, 30, ... */
        b[i] = (int16_t)(32767 - i * 5);    /* 32767, 32762, 32757, ... */
        
        /* Edge case testing: saturation behavior */
        if (i > n - 10) {
            a[i] = 32700;
            b[i] = 32700;
            alpha = 32700;  /* Will cause saturation */
        }
    }
    
    PRINT_MSG("====================================\n");
    PRINT_MSG("Q15 AXPY RVV Challenge - Test Suite\n");
    PRINT_MSG("====================================\n\n");
    PRINT_MSG("Vector size: ");
    PRINT_DEC(n);
    PRINT_MSG(" elements\n\n");
    
    /* ===================================================================== */
    /* SCALAR REFERENCE (Golden Output)                                     */
    /* ===================================================================== */
    PRINT_MSG("Running scalar reference...\n");
    uint64_t start = read_cycles();
    q15_axpy_scalar(a, b, y_scalar, n, alpha);
    uint64_t end = read_cycles();
    uint64_t cycles_scalar = end - start;
    PRINT_MSG("  [DONE] Cycles: ");
    PRINT_DEC(cycles_scalar);
    PRINT_MSG("\n\n");
    
    /* ===================================================================== */
    /* RVV LMUL=8 (PRIMARY SUBMISSION)                                      */
    /* ===================================================================== */
    PRINT_MSG("Testing RVV LMUL=8 (primary)...\n");
    start = read_cycles();
    q15_axpy_rvv(a, b, y_rvv, n, alpha);
    end = read_cycles();
    uint64_t cycles_rvv_m8 = end - start;
    
    int errors_m8 = 0;
    for (int i = 0; i < n; i++) {
        if (y_scalar[i] != y_rvv[i]) {
            errors_m8++;
        }
    }
    
    if (errors_m8 == 0) {
        PRINT_MSG("  [PASS] Bit-exact match\n");
    } else {
        PRINT_MSG("  [FAIL] Errors: ");
        PRINT_DEC(errors_m8);
        PRINT_MSG("\n");
    }
    PRINT_MSG("  Cycles: ");
    PRINT_DEC(cycles_rvv_m8);
    PRINT_MSG("\n  Speedup: ");
    if (cycles_rvv_m8 > 0) {
        PRINT_DEC(cycles_scalar / cycles_rvv_m8);
    } else {
        PRINT_MSG("N/A");
    }
    PRINT_MSG("x\n\n");
    
    /* ===================================================================== */
    /* RVV LMUL=1                                                           */
    /* ===================================================================== */
    PRINT_MSG("Testing RVV LMUL=1...\n");
    start = read_cycles();
    q15_axpy_rvv_m1(a, b, y_rvv, n, alpha);
    end = read_cycles();
    uint64_t cycles_rvv_m1 = end - start;
    
    int errors_m1 = 0;
    for (int i = 0; i < n; i++) {
        if (y_scalar[i] != y_rvv[i]) {
            errors_m1++;
        }
    }
    
    if (errors_m1 == 0) {
        PRINT_MSG("  [PASS] Bit-exact match\n");
    } else {
        PRINT_MSG("  [FAIL] Errors: ");
        PRINT_DEC(errors_m1);
        PRINT_MSG("\n");
    }
    PRINT_MSG("  Cycles: ");
    PRINT_DEC(cycles_rvv_m1);
    PRINT_MSG("\n  Speedup: ");
    if (cycles_rvv_m1 > 0) {
        PRINT_DEC(cycles_scalar / cycles_rvv_m1);
    } else {
        PRINT_MSG("N/A");
    }
    PRINT_MSG("x\n\n");
    
    /* ===================================================================== */
    /* RVV LMUL=2                                                           */
    /* ===================================================================== */
    PRINT_MSG("Testing RVV LMUL=2...\n");
    start = read_cycles();
    q15_axpy_rvv_m2(a, b, y_rvv, n, alpha);
    end = read_cycles();
    uint64_t cycles_rvv_m2 = end - start;
    
    int errors_m2 = 0;
    for (int i = 0; i < n; i++) {
        if (y_scalar[i] != y_rvv[i]) {
            errors_m2++;
        }
    }
    
    if (errors_m2 == 0) {
        PRINT_MSG("  [PASS] Bit-exact match\n");
    } else {
        PRINT_MSG("  [FAIL] Errors: ");
        PRINT_DEC(errors_m2);
        PRINT_MSG("\n");
    }
    PRINT_MSG("  Cycles: ");
    PRINT_DEC(cycles_rvv_m2);
    PRINT_MSG("\n  Speedup: ");
    if (cycles_rvv_m2 > 0) {
        PRINT_DEC(cycles_scalar / cycles_rvv_m2);
    } else {
        PRINT_MSG("N/A");
    }
    PRINT_MSG("x\n\n");
    
    /* ===================================================================== */
    /* RVV LMUL=4                                                           */
    /* ===================================================================== */
    PRINT_MSG("Testing RVV LMUL=4...\n");
    start = read_cycles();
    q15_axpy_rvv_m4(a, b, y_rvv, n, alpha);
    end = read_cycles();
    uint64_t cycles_rvv_m4 = end - start;
    
    int errors_m4 = 0;
    for (int i = 0; i < n; i++) {
        if (y_scalar[i] != y_rvv[i]) {
            errors_m4++;
        }
    }
    
    if (errors_m4 == 0) {
        PRINT_MSG("  [PASS] Bit-exact match\n");
    } else {
        PRINT_MSG("  [FAIL] Errors: ");
        PRINT_DEC(errors_m4);
        PRINT_MSG("\n");
    }
    PRINT_MSG("  Cycles: ");
    PRINT_DEC(cycles_rvv_m4);
    PRINT_MSG("\n  Speedup: ");
    if (cycles_rvv_m4 > 0) {
        PRINT_DEC(cycles_scalar / cycles_rvv_m4);
    } else {
        PRINT_MSG("N/A");
    }
    PRINT_MSG("x\n\n");
    
    /* ===================================================================== */
    /* RVV WIDENING                                                         */
    /* ===================================================================== */
    PRINT_MSG("Testing RVV Widening...\n");
    start = read_cycles();
    q15_axpy_rvv_widening(a, b, y_rvv, n, alpha);
    end = read_cycles();
    uint64_t cycles_rvv_wid = end - start;
    
    int errors_wid = 0;
    for (int i = 0; i < n; i++) {
        if (y_scalar[i] != y_rvv[i]) {
            errors_wid++;
        }
    }
    
    if (errors_wid == 0) {
        PRINT_MSG("  [PASS] Bit-exact match\n");
    } else {
        PRINT_MSG("  [FAIL] Errors: ");
        PRINT_DEC(errors_wid);
        PRINT_MSG("\n");
    }
    PRINT_MSG("  Cycles: ");
    PRINT_DEC(cycles_rvv_wid);
    PRINT_MSG("\n  Speedup: ");
    if (cycles_rvv_wid > 0) {
        PRINT_DEC(cycles_scalar / cycles_rvv_wid);
    } else {
        PRINT_MSG("N/A");
    }
    PRINT_MSG("x\n\n");
    
    /* ===================================================================== */
    /* SUMMARY                                                              */
    /* ===================================================================== */
    int total_errors = errors_m8 + errors_m1 + errors_m2 + errors_m4 + errors_wid;
    
    PRINT_MSG("====================================\n");
    PRINT_MSG("SUMMARY\n");
    PRINT_MSG("====================================\n");
    
    if (total_errors == 0) {
        PRINT_MSG("✓ All implementations PASSED\n");
        PRINT_MSG("  All results bit-exact with scalar reference\n\n");
    } else {
        PRINT_MSG("✗ Some implementations FAILED\n");
        PRINT_MSG("  Total errors: ");
        PRINT_DEC(total_errors);
        PRINT_MSG("\n\n");
    }
    
    PRINT_MSG("Performance Summary (cycles):\n");
    PRINT_MSG("  Scalar:       ");
    PRINT_DEC(cycles_scalar);
    PRINT_MSG("\n");
    PRINT_MSG("  RVV LMUL=8:   ");
    PRINT_DEC(cycles_rvv_m8);
    PRINT_MSG("\n");
    PRINT_MSG("  RVV LMUL=4:   ");
    PRINT_DEC(cycles_rvv_m4);
    PRINT_MSG("\n");
    PRINT_MSG("  RVV LMUL=2:   ");
    PRINT_DEC(cycles_rvv_m2);
    PRINT_MSG("\n");
    PRINT_MSG("  RVV LMUL=1:   ");
    PRINT_DEC(cycles_rvv_m1);
    PRINT_MSG("\n");
    PRINT_MSG("  RVV Widening: ");
    PRINT_DEC(cycles_rvv_wid);
    PRINT_MSG("\n\n");
    
    PRINT_MSG("====================================\n");
    
    return total_errors;
}