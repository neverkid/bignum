/*
 * bigcomplex.c - 复数实现
 * value = re + i*im，re/im 都是 bigdec
 */
#include "bigcomplex.h"
#include <string.h>

/* ---------- 内部小工具 ---------- */

static int dec_copy(const bigdec_t *src, bigdec_t *dst)
{
    size_t i;
    if (src->mantissa.len > dst->mantissa.cap) return BIGNUM_ERR_NOSPACE;
    for (i = 0; i < src->mantissa.len; i++) dst->mantissa.limbs[i] = src->mantissa.limbs[i];
    dst->mantissa.len = src->mantissa.len;
    dst->mantissa.sign = src->mantissa.sign;
    dst->scale = src->scale;
    return BIGNUM_OK;
}

int bigcomplex_init(bigcomplex_t *z, uint32_t *buf_re, uint32_t *buf_im, size_t cap)
{
    int rc;
    if (z == 0) return BIGNUM_ERR_NULL;
    rc = bigdec_init(&z->re, buf_re, cap);
    if (rc != BIGNUM_OK) return rc;
    return bigdec_init(&z->im, buf_im, cap);
}

void bigcomplex_zero(bigcomplex_t *z)
{
    if (z == 0) return;
    bigdec_zero(&z->re);
    bigdec_zero(&z->im);
}

/* ---------- 解析 ---------- */

/*
 * 支持：
 *   "3"       -> 3 + 0i
 *   "1+2i"    -> 1 + 2i
 *   "1-2i"    -> 1 - 2i
 *   "-1-2i"   -> -1 - 2i
 *   "2i"      -> 0 + 2i
 *   "i"       -> 0 + 1i
 *   "-i"      -> 0 - 1i
 *   "1+i"     -> 1 + 1i
 */
int bigcomplex_from_str(bigcomplex_t *z, const char *s)
{
    size_t len, i;
    size_t last_sign = 0;

    if (z == 0 || s == 0) return BIGNUM_ERR_NULL;
    len = strlen(s);
    if (len == 0) return BIGNUM_ERR_PARSE;

    if (s[len - 1] != 'i') {
        bigdec_zero(&z->re);
        bigdec_zero(&z->im);
        return bigdec_from_str(&z->re, s);
    }

    /* 以 i 结尾：找最后一个 +/-（从下标 1 开始，跳过开头符号） */
    for (i = 1; i + 1 < len; i++) {
        if (s[i] == '+' || s[i] == '-') last_sign = i;
    }

    if (last_sign == 0) {
        char imbuf[256];
        size_t k = 0;
        for (i = 0; i + 1 < len; i++) imbuf[k++] = s[i];
        imbuf[k] = '\0';
        if (k == 0) {
            strcpy(imbuf, "1");
        } else if (k == 1 && (imbuf[0] == '+' || imbuf[0] == '-')) {
            imbuf[1] = '1';
            imbuf[2] = '\0';
        }
        bigdec_zero(&z->re);
        bigdec_zero(&z->im);
        return bigdec_from_str(&z->im, imbuf);
    }

    {
        char rebuf[256], imbuf[256];
        size_t k;
        int rc;

        memset(rebuf, 0, sizeof rebuf);
        memset(imbuf, 0, sizeof imbuf);
        memcpy(rebuf, s, last_sign);
        rebuf[last_sign] = '\0';

        k = 0;
        for (i = last_sign + 1; i + 1 < len; i++) imbuf[k++] = s[i];
        imbuf[k] = '\0';
        if (k == 0) {
            strcpy(imbuf, "1");
        }

        bigdec_zero(&z->re);
        bigdec_zero(&z->im);

        rc = bigdec_from_str(&z->re, rebuf);
        if (rc != BIGNUM_OK) return rc;
        rc = bigdec_from_str(&z->im, imbuf);
        if (rc != BIGNUM_OK) return rc;

        if (s[last_sign] == '-' && z->im.mantissa.sign > 0) {
            z->im.mantissa.sign = -1;
        }
        return BIGNUM_OK;
    }
}

/* ---------- 格式化 ---------- */

int bigcomplex_to_str(const bigcomplex_t *z, char *out, size_t outlen)
{
    char re[512], im[512];
    int rr, ir;
    size_t pos;

    if (z == 0 || out == 0) return BIGNUM_ERR_NULL;
    rr = bigdec_to_str(&z->re, re, sizeof re);
    if (rr < 0) return rr;
    ir = bigdec_to_str(&z->im, im, sizeof im);
    if (ir < 0) return ir;

    if (outlen < (size_t)rr + (size_t)ir + 4) return BIGNUM_ERR_NOSPACE;

    memcpy(out, re, (size_t)rr + 1);
    pos = (size_t)rr;

    if (z->im.mantissa.sign == 0) {
        return (int)pos;              /* 虚部为 0：只要实部 */
    }

    if (z->im.mantissa.sign < 0) {
        out[pos++] = '-';
        memcpy(out + pos, im + 1, (size_t)ir);   /* 跳过 im 的前导 '-' */
        pos += (size_t)ir - 1;
    } else {
        out[pos++] = '+';
        memcpy(out + pos, im, (size_t)ir);
        pos += (size_t)ir;
    }
    out[pos++] = 'i';
    out[pos] = '\0';
    return (int)pos;
}

/* ---------- 四则 ---------- */

int bigcomplex_add(const bigcomplex_t *a, const bigcomplex_t *b, bigcomplex_t *dst)
{
    int rc;
    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    rc = bigdec_add(&a->re, &b->re, &dst->re);
    if (rc != BIGNUM_OK) return rc;
    return bigdec_add(&a->im, &b->im, &dst->im);
}

int bigcomplex_sub(const bigcomplex_t *a, const bigcomplex_t *b, bigcomplex_t *dst)
{
    int rc;
    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    rc = bigdec_sub(&a->re, &b->re, &dst->re);
    if (rc != BIGNUM_OK) return rc;
    return bigdec_sub(&a->im, &b->im, &dst->im);
}

int bigcomplex_mul(const bigcomplex_t *a, const bigcomplex_t *b, bigcomplex_t *dst)
{
    /* (a+bi)(c+di) = (ac-bd) + (ad+bc)i */
    bigdec_t ac, bd, ad, bc, re, im;
    uint32_t b1[512], b2[512], b3[512], b4[512], b5[512], b6[512];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;

    bigdec_init(&ac, b1, 512);
    bigdec_init(&bd, b2, 512);
    bigdec_init(&ad, b3, 512);
    bigdec_init(&bc, b4, 512);
    bigdec_init(&re, b5, 512);
    bigdec_init(&im, b6, 512);

    rc = bigdec_mul(&a->re, &b->re, &ac); if (rc != BIGNUM_OK) return rc;
    rc = bigdec_mul(&a->im, &b->im, &bd); if (rc != BIGNUM_OK) return rc;
    rc = bigdec_mul(&a->re, &b->im, &ad); if (rc != BIGNUM_OK) return rc;
    rc = bigdec_mul(&a->im, &b->re, &bc); if (rc != BIGNUM_OK) return rc;

    rc = bigdec_sub(&ac, &bd, &re); if (rc != BIGNUM_OK) return rc;
    rc = bigdec_add(&ad, &bc, &im); if (rc != BIGNUM_OK) return rc;

    rc = dec_copy(&re, &dst->re); if (rc != BIGNUM_OK) return rc;
    return dec_copy(&im, &dst->im);
}

int bigcomplex_div(const bigcomplex_t *a, const bigcomplex_t *b,
                   bigcomplex_t *dst, int digits)
{
    /* a/b = a*conj(b) / |b|^2 */
    bigdec_t denom, t1, t2;
    bigcomplex_t nb, prod;
    uint32_t d1[512], d2[512], d3[512];
    uint32_t z1[512], z2[512], z3[512], z4[512];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (b->re.mantissa.sign == 0 && b->im.mantissa.sign == 0) return BIGNUM_ERR_DIVZERO;

    bigdec_init(&denom, d1, 512);
    bigdec_init(&t1, d2, 512);
    bigdec_init(&t2, d3, 512);
    bigcomplex_init(&nb, z1, z2, 512);
    bigcomplex_init(&prod, z3, z4, 512);

    rc = bigcomplex_conj(b, &nb);
    if (rc != BIGNUM_OK) return rc;

    rc = bigdec_mul(&b->re, &b->re, &t1); if (rc != BIGNUM_OK) return rc;
    rc = bigdec_mul(&b->im, &b->im, &t2); if (rc != BIGNUM_OK) return rc;
    rc = bigdec_add(&t1, &t2, &denom); if (rc != BIGNUM_OK) return rc;

    rc = bigcomplex_mul(a, &nb, &prod);
    if (rc != BIGNUM_OK) return rc;

    rc = bigdec_div(&prod.re, &denom, &dst->re, digits);
    if (rc != BIGNUM_OK) return rc;
    return bigdec_div(&prod.im, &denom, &dst->im, digits);
}

int bigcomplex_conj(const bigcomplex_t *a, bigcomplex_t *dst)
{
    int rc;
    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    rc = bigdec_neg(&a->im, &dst->im);
    if (rc != BIGNUM_OK) return rc;
    return dec_copy(&a->re, &dst->re);
}

int bigcomplex_norm(const bigcomplex_t *a, bigdec_t *dst, int digits)
{
    bigdec_t r2, i2, sum;
    uint32_t r1[512], i1[512], s1[512];
    int rc;

    (void)digits;
    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    bigdec_init(&r2, r1, 512);
    bigdec_init(&i2, i1, 512);
    bigdec_init(&sum, s1, 512);

    rc = bigdec_mul(&a->re, &a->re, &r2); if (rc != BIGNUM_OK) return rc;
    rc = bigdec_mul(&a->im, &a->im, &i2); if (rc != BIGNUM_OK) return rc;
    rc = bigdec_add(&r2, &i2, &sum); if (rc != BIGNUM_OK) return rc;

    return dec_copy(&sum, dst);
}
