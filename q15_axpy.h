#ifndef Q15_AXPY_H
#define Q15_AXPY_H

#include <stdint.h>
#include <stddef.h>

/* Helper for NO_STDIO environments */
#if defined(NO_STDIO)
void print_str(const char* s);
void print_dec(long n);
#define PRINT_MSG(msg) print_str(msg)
#define PRINT_DEC(val) print_dec(val)
#else
#include <stdio.h>
#define PRINT_MSG(msg) printf("%s", msg)
#define PRINT_DEC(val) printf("%ld", val)
#endif

/* Scalar Reference Implementation */
void q15_axpy_scalar(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha);

/* RVV Implementations */
void q15_axpy_rvv(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha);
void q15_axpy_rvv_m1(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha);
void q15_axpy_rvv_m2(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha);
void q15_axpy_rvv_m4(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha);
void q15_axpy_rvv_widening(const int16_t *a, const int16_t *b, int16_t *y, int n, int16_t alpha);

#endif 