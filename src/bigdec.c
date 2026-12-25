/*
 * bigdec.c - 任意精度十进制浮点实现
 *
 * 表示：value = mantissa / 10^scale
 */
#include "bigdec.h"
#include <string.h>

/* ---------- 内部小工具 ---------- */

/* 把 bignum 拷贝进目标（带容量检查） */
static int bn_copy(const bignum_t *src, bignum_t *dst)
{
    size_t i;
    if (src->len > dst->cap) return BIGNUM_ERR_NOSPACE;
    for (i = 0; i < src->len; i++) dst->limbs[i] = src->limbs[i];
    dst->len = src->len;
    dst->sign = src->sign;
    return BIGNUM_OK;
}

/* 生成 bignum = 10^k（k >= 0） */
static int pow10(int k, bignum_t *dst)
{
    bignum_t ten;
    uint32_t tb[4];
    bignum_init(&ten, tb, 4);
    bignum_from_i64(&ten, 10);
    return bignum_pow(&ten, (uint32_t)k, dst);
}

/* dst = a * 10^k（k >= 0） */
static int scale_up(const bignum_t *a, int k, bignum_t *dst)
{
    bignum_t p;
    uint32_t pb[512];
    int rc;

    if (k <= 0) {
        return bn_copy(a, dst);
    }
    bignum_init(&p, pb, 512);
    rc = pow10(k, &p);
    if (rc != BIGNUM_OK) return rc;
    return bignum_mul(a, &p, dst);
}

/* dst = a / 10^k（k >= 0，向零截断） */
static int scale_down(const bignum_t *a, int k, bignum_t *dst)
{
    bignum_t p;
    uint32_t pb[512];
    int rc;

    if (k <= 0) {
        return bn_copy(a, dst);
    }
    bignum_init(&p, pb, 512);
    rc = pow10(k, &p);
    if (rc != BIGNUM_OK) return rc;
    return bignum_div(a, &p, dst);
}

/* 把一个 dec 的 mantissa 对齐到 target_scale */
static int align(const bigdec_t *d, int target_scale, bignum_t *out)
{
    return scale_up(&d->mantissa, target_scale - d->scale, out);
}

/* ---------- 生命周期 ---------- */

int bigdec_init(bigdec_t *d, uint32_t *buf, size_t cap)
{
    if (d == 0) return BIGNUM_ERR_NULL;
    d->scale = 0;
    return bignum_init(&d->mantissa, buf, cap);
}

void bigdec_zero(bigdec_t *d)
{
    if (d == 0) return;
    bignum_zero(&d->mantissa);
    d->scale = 0;
}

/* ---------- 解析 ---------- */

int bigdec_from_str(bigdec_t *d, const char *s)
{
    char digits[512];
    size_t n = 0, i;
    int sign = 1;
    int frac_digits = 0;
    int seen_dot = 0;
    size_t len;

    if (d == 0 || s == 0) return BIGNUM_ERR_NULL;

    if (*s == '-') { sign = -1; s++; }
    else if (*s == '+') { s++; }

    len = strlen(s);
    if (len == 0) return BIGNUM_ERR_PARSE;

    for (i = 0; i < len; i++) {
        char c = s[i];
        if (c == '.') {
            if (seen_dot) return BIGNUM_ERR_PARSE;
            seen_dot = 1;
        } else if (c >= '0' && c <= '9') {
            if (n >= sizeof(digits) - 1) return BIGNUM_ERR_OVERFLOW;
            digits[n++] = c;
            if (seen_dot) frac_digits++;
        } else {
            return BIGNUM_ERR_PARSE;
        }
    }
    if (n == 0) return BIGNUM_ERR_PARSE;
    digits[n] = '\0';

    d->scale = frac_digits;
    {
        int rc = bignum_from_str(&d->mantissa, digits);
        if (rc != BIGNUM_OK) return rc;
    }
    if (sign < 0 && d->mantissa.len > 0) {
        d->mantissa.sign = -1;
    }
    return BIGNUM_OK;
}

/* ---------- 格式化 ---------- */

int bigdec_to_str(const bigdec_t *d, char *out, size_t outlen)
{
    char body[512];
    size_t pos = 0;
    int rc;

    if (d == 0 || out == 0) return BIGNUM_ERR_NULL;

    if (d->scale == 0) {
        rc = bignum_to_str(&d->mantissa, body, sizeof body);
        if (rc < 0) return rc;
        if (outlen < (size_t)rc + 1) return BIGNUM_ERR_NOSPACE;
        memcpy(out, body, (size_t)rc + 1);
        return rc;
    }

    {
        bignum_t am, p, intpart, frac;
        uint32_t amb[512], pb[512], ib[512], fb[512];
        char ibuf[256], fbuf[256];
        int irc, frc, pad;
        size_t i;

        bignum_init(&am, amb, 512);
        bignum_init(&p, pb, 512);
        bignum_init(&intpart, ib, 512);
        bignum_init(&frac, fb, 512);

        rc = bignum_abs(&d->mantissa, &am);
        if (rc != BIGNUM_OK) return rc;
        rc = pow10(d->scale, &p);
        if (rc != BIGNUM_OK) return rc;
        rc = bignum_divmod(&am, &p, &intpart, &frac);
        if (rc != BIGNUM_OK) return rc;

        irc = bignum_to_str(&intpart, ibuf, sizeof ibuf);
        if (irc < 0) return irc;
        frc = bignum_to_str(&frac, fbuf, sizeof fbuf);
        if (frc < 0) return frc;

        if (d->mantissa.sign < 0) body[pos++] = '-';
        for (i = 0; i < (size_t)irc; i++) body[pos++] = ibuf[i];
        body[pos++] = '.';
        pad = d->scale - frc;
        for (i = 0; i < (size_t)pad; i++) body[pos++] = '0';
        for (i = 0; i < (size_t)frc; i++) body[pos++] = fbuf[i];
        body[pos] = '\0';
    }

    if (outlen < pos + 1) return BIGNUM_ERR_NOSPACE;
    /* 去掉小数部分尾随的 0（1.0000 -> 1；3.140 -> 3.14） */
    if (d->scale > 0 && pos > 0) {
        while (pos > 0 && body[pos - 1] == '0') {
            pos--;
        }
        if (pos > 0 && body[pos - 1] == '.') {
            pos--;        /* 小数点也去掉：1.  -> 1 */
        }
        body[pos] = '\0';
    }
    memcpy(out, body, pos + 1);
    return (int)pos;
}

/* ---------- 整数转换 ---------- */

int bigdec_from_i64(bigdec_t *d, int64_t v)
{
    if (d == 0) return BIGNUM_ERR_NULL;
    d->scale = 0;
    return bignum_from_i64(&d->mantissa, v);
}

int bigdec_to_i64(const bigdec_t *d, int64_t *out)
{
    bignum_t t;
    uint32_t tb[512];
    int64_t v = 0;
    size_t i;
    int rc;

    if (d == 0 || out == 0) return BIGNUM_ERR_NULL;
    bignum_init(&t, tb, 512);

    rc = scale_down(&d->mantissa, d->scale, &t);
    if (rc != BIGNUM_OK) return rc;

    if (t.len > 2) return BIGNUM_ERR_OVERFLOW;
    for (i = t.len; i > 0; i--) {
        v = (v << 32) | t.limbs[i - 1];
    }
    if (t.sign < 0) v = -v;
    *out = v;
    return BIGNUM_OK;
}

/* ---------- 比较 ---------- */

int bigdec_cmp(const bigdec_t *a, const bigdec_t *b)
{
    int s;
    bignum_t x, y;
    uint32_t xb[512], yb[512];
    int rc;

    if (a == 0 || b == 0) return 0;

    if (a->mantissa.sign != b->mantissa.sign) {
        return a->mantissa.sign > b->mantissa.sign ? 1 : -1;
    }
    if (a->mantissa.sign == 0) return 0;

    s = a->scale > b->scale ? a->scale : b->scale;
    bignum_init(&x, xb, 512);
    bignum_init(&y, yb, 512);
    rc = align(a, s, &x);
    if (rc != BIGNUM_OK) return 0;
    rc = align(b, s, &y);
    if (rc != BIGNUM_OK) return 0;
    return bignum_cmp(&x, &y);
}

/* ---------- 加减乘除 ---------- */

int bigdec_add(const bigdec_t *a, const bigdec_t *b, bigdec_t *dst)
{
    int s;
    bignum_t x, y, r;
    uint32_t xb[512], yb[512], rb[512];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;

    s = a->scale > b->scale ? a->scale : b->scale;
    bignum_init(&x, xb, 512);
    bignum_init(&y, yb, 512);
    bignum_init(&r, rb, 512);

    rc = align(a, s, &x);
    if (rc != BIGNUM_OK) return rc;
    rc = align(b, s, &y);
    if (rc != BIGNUM_OK) return rc;

    rc = bignum_add(&x, &y, &r);
    if (rc != BIGNUM_OK) return rc;

    rc = bn_copy(&r, &dst->mantissa);
    if (rc != BIGNUM_OK) return rc;
    dst->scale = s;
    return BIGNUM_OK;
}

int bigdec_sub(const bigdec_t *a, const bigdec_t *b, bigdec_t *dst)
{
    int s;
    bignum_t x, y, r;
    uint32_t xb[512], yb[512], rb[512];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;

    s = a->scale > b->scale ? a->scale : b->scale;
    bignum_init(&x, xb, 512);
    bignum_init(&y, yb, 512);
    bignum_init(&r, rb, 512);

    rc = align(a, s, &x);
    if (rc != BIGNUM_OK) return rc;
    rc = align(b, s, &y);
    if (rc != BIGNUM_OK) return rc;

    rc = bignum_sub(&x, &y, &r);
    if (rc != BIGNUM_OK) return rc;

    rc = bn_copy(&r, &dst->mantissa);
    if (rc != BIGNUM_OK) return rc;
    dst->scale = s;
    return BIGNUM_OK;
}

int bigdec_mul(const bigdec_t *a, const bigdec_t *b, bigdec_t *dst)
{
    bignum_t r;
    uint32_t rb[1024];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    bignum_init(&r, rb, 1024);

    rc = bignum_mul(&a->mantissa, &b->mantissa, &r);
    if (rc != BIGNUM_OK) return rc;

    rc = bn_copy(&r, &dst->mantissa);
    if (rc != BIGNUM_OK) return rc;
    dst->scale = a->scale + b->scale;
    return BIGNUM_OK;
}

int bigdec_div(const bigdec_t *a, const bigdec_t *b, bigdec_t *dst, int digits)
{
    /*
     * a / b = (ma / 10^sa) / (mb / 10^sb)
     *       = ma * 10^(sb - sa + digits) / mb  / 10^digits
     * 所以先算 num = ma * 10^(sb - sa + digits)，再三除，scale = digits
     */
    int target = digits < 0 ? 0 : digits;
    int shift;
    bignum_t num, q, rem;
    uint32_t nb[512], qb[512], rmb[512];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (b->mantissa.sign == 0) return BIGNUM_ERR_DIVZERO;

    bignum_init(&num, nb, 512);
    bignum_init(&q, qb, 512);
    bignum_init(&rem, rmb, 512);

    shift = b->scale - a->scale + target;
    if (shift >= 0) {
        rc = scale_up(&a->mantissa, shift, &num);
    } else {
        rc = scale_down(&a->mantissa, -shift, &num);
    }
    if (rc != BIGNUM_OK) return rc;

    rc = bignum_divmod(&num, &b->mantissa, &q, &rem);
    if (rc != BIGNUM_OK) return rc;

    rc = bn_copy(&q, &dst->mantissa);
    if (rc != BIGNUM_OK) return rc;
    dst->scale = target;
    return BIGNUM_OK;
}

int bigdec_abs(const bigdec_t *a, bigdec_t *dst)
{
    int rc;
    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    rc = bn_copy(&a->mantissa, &dst->mantissa);
    if (rc != BIGNUM_OK) return rc;
    if (dst->mantissa.sign < 0) dst->mantissa.sign = 1;
    dst->scale = a->scale;
    return BIGNUM_OK;
}

int bigdec_neg(const bigdec_t *a, bigdec_t *dst)
{
    int rc;
    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    rc = bn_copy(&a->mantissa, &dst->mantissa);
    if (rc != BIGNUM_OK) return rc;
    if (dst->mantissa.sign != 0) dst->mantissa.sign = -dst->mantissa.sign;
    dst->scale = a->scale;
    return BIGNUM_OK;
}

int bigdec_scale(const bigdec_t *d) { return d->scale; }
