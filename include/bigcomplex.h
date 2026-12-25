/*
 * bigcomplex.h - 复数，实部/虚部都是 bigdec
 *
 * value = re + i*im
 */
#ifndef BIGCOMPLEX_H
#define BIGCOMPLEX_H

#include "bigdec.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bigdec_t re;
    bigdec_t im;
} bigcomplex_t;

int  bigcomplex_init(bigcomplex_t *z, uint32_t *buf_re, uint32_t *buf_im, size_t cap);
void bigcomplex_zero(bigcomplex_t *z);

/* 从字符串 "a+bi" / "a" / "bi" / "i" / "-a-bi" */
int  bigcomplex_from_str(bigcomplex_t *z, const char *s);

/* 格式化回 "a+bi" */
int  bigcomplex_to_str(const bigcomplex_t *z, char *out, size_t outlen);

/* 四则 */
int  bigcomplex_add(const bigcomplex_t *a, const bigcomplex_t *b, bigcomplex_t *dst);
int  bigcomplex_sub(const bigcomplex_t *a, const bigcomplex_t *b, bigcomplex_t *dst);
int  bigcomplex_mul(const bigcomplex_t *a, const bigcomplex_t *b, bigcomplex_t *dst);
/* 除法：要指定小数位数 digits */
int  bigcomplex_div(const bigcomplex_t *a, const bigcomplex_t *b,
                    bigcomplex_t *dst, int digits);

/* 共轭、模、模的平方 */
int  bigcomplex_conj(const bigcomplex_t *a, bigcomplex_t *dst);
int  bigcomplex_norm(const bigcomplex_t *a, bigdec_t *dst, int digits);

#ifdef __cplusplus
}
#endif

#endif /* BIGCOMPLEX_H */
