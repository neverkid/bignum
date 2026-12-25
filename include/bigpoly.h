/*
 * bigpoly.h - 多项式，系数是 bigdec
 *
 * coefficient 数组是「密集」表示：coeff[i] 是 x^i 的系数。
 * 最高次项的系数不为 0（除非是零多项式）。
 */
#ifndef BIGPOLY_H
#define BIGPOLY_H

#include "bigdec.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BIGPOLY_MAX_TERMS 64

typedef struct {
    bigdec_t coeff[BIGPOLY_MAX_TERMS];
    size_t   n;         /* 项数（degree + 1）；0 表示零多项式 */
} bigpoly_t;

/* 一次性初始化所有系数的内存：buf 需要 BIGPOLY_MAX_TERMS * cap 个 uint32_t */
int  bigpoly_init(bigpoly_t *p, uint32_t *buf, size_t cap);

void bigpoly_zero(bigpoly_t *p);

/* 从字符串 "3x^2+2x-1" / "x^3-1" / "5" */
int  bigpoly_from_str(bigpoly_t *p, const char *s);

/* 转字符串 */
int  bigpoly_to_str(const bigpoly_t *p, char *out, size_t outlen);

/* 次数（零多项式返回 -1） */
int  bigpoly_degree(const bigpoly_t *p);

/* 求值：horner */
int  bigpoly_eval(const bigpoly_t *p, const bigdec_t *x, bigdec_t *dst);

/* 四则 */
int  bigpoly_add(const bigpoly_t *a, const bigpoly_t *b, bigpoly_t *dst);
int  bigpoly_sub(const bigpoly_t *a, const bigpoly_t *b, bigpoly_t *dst);
int  bigpoly_mul(const bigpoly_t *a, const bigpoly_t *b, bigpoly_t *dst);

/* 除法：a = b*q + r，返回 q 和 r（可选） */
int  bigpoly_divmod(const bigpoly_t *a, const bigpoly_t *b,
                    bigpoly_t *q, bigpoly_t *r, int digits);

/* 导数 */
int  bigpoly_deriv(const bigpoly_t *a, bigpoly_t *dst);

#ifdef __cplusplus
}
#endif

#endif /* BIGPOLY_H */
