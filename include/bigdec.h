/*
 * bigdec.h - 任意精度十进制浮点
 *
 * 表示：value = mantissa / 10^scale
 *   mantissa 是 bignum_t（任意精度整数），scale >= 0 表示小数点后位数。
 *
 * 为什么用十进制而不是二进制：
 *   0.1 + 0.2 == 0.3 成立。二进制浮点做不到。
 *   代价是慢一点，换来的是「和账本能对得上」。
 */
#ifndef BIGDEC_H
#define BIGDEC_H

#include "bignum.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bignum_t mantissa;
    int      scale;      /* 小数点后位数，>= 0 */
} bigdec_t;

/* 绑定内存。buf 给 mantissa 用。 */
int  bigdec_init(bigdec_t *d, uint32_t *buf, size_t cap);

void bigdec_zero(bigdec_t *d);

/* 从字符串，支持 "123", "12.345", "-0.001", "1e5"（不支持，后面可以加） */
int  bigdec_from_str(bigdec_t *d, const char *s);

/* 转为字符串，out 需足够长 */
int  bigdec_to_str(const bigdec_t *d, char *out, size_t outlen);

/* 从整数来，或转回整数（截断） */
int  bigdec_from_i64(bigdec_t *d, int64_t v);
int  bigdec_to_i64(const bigdec_t *d, int64_t *out);

/* 比较 */
int  bigdec_cmp(const bigdec_t *a, const bigdec_t *b);

/* 四则 */
int  bigdec_add(const bigdec_t *a, const bigdec_t *b, bigdec_t *dst);
int  bigdec_sub(const bigdec_t *a, const bigdec_t *b, bigdec_t *dst);
int  bigdec_mul(const bigdec_t *a, const bigdec_t *b, bigdec_t *dst);
int  bigdec_div(const bigdec_t *a, const bigdec_t *b, bigdec_t *dst, int digits);

/* 取绝对值 / 取负 */
int  bigdec_abs(const bigdec_t *a, bigdec_t *dst);
int  bigdec_neg(const bigdec_t *a, bigdec_t *dst);

/* 当前 scale（小数位数）*/
int  bigdec_scale(const bigdec_t *d);

#ifdef __cplusplus
}
#endif

#endif /* BIGDEC_H */
