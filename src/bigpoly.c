/*
 * bigpoly.c - 多项式实现
 */
#include "bigpoly.h"
#include <string.h>

/* ---------- 内部小工具 ---------- */

static void poly_trim(bigpoly_t *p)
{
    while (p->n > 0 && p->coeff[p->n - 1].mantissa.len == 0) {
        p->n--;
    }
}

static int coeff_copy(const bigdec_t *src, bigdec_t *dst)
{
    size_t i;
    if (src->mantissa.len > dst->mantissa.cap) return BIGNUM_ERR_NOSPACE;
    for (i = 0; i < src->mantissa.len; i++) dst->mantissa.limbs[i] = src->mantissa.limbs[i];
    dst->mantissa.len = src->mantissa.len;
    dst->mantissa.sign = src->mantissa.sign;
    dst->scale = src->scale;
    return BIGNUM_OK;
}

int bigpoly_init(bigpoly_t *p, uint32_t *buf, size_t cap)
{
    size_t i;
    if (p == 0 || buf == 0) return BIGNUM_ERR_NULL;
    p->n = 0;
    for (i = 0; i < BIGPOLY_MAX_TERMS; i++) {
        int rc = bigdec_init(&p->coeff[i], buf + i * cap, cap);
        if (rc != BIGNUM_OK) return rc;
    }
    return BIGNUM_OK;
}

void bigpoly_zero(bigpoly_t *p)
{
    size_t i;
    if (p == 0) return;
    for (i = 0; i < p->n; i++) bigdec_zero(&p->coeff[i]);
    p->n = 0;
}

int bigpoly_degree(const bigpoly_t *p)
{
    if (p == 0 || p->n == 0) return -1;
    return (int)p->n - 1;
}

/* ---------- 解析 ---------- */

/*
 * 支持："3x^2+2x-1" / "-x^4+1" / "5" / "x" / "2x^3"
 *   - 项可用 + / - 分隔
 *   - 系数可省略（x^2 表示 1*x^2）
 *   - 指数可省略（2x 表示 2*x^1）；x 表示 x^1
 *   - 允许空格
 *   - 项的顺序任意
 */
int bigpoly_from_str(bigpoly_t *p, const char *s)
{
    size_t len, i;
    int sign = 1;

    if (p == 0 || s == 0) return BIGNUM_ERR_NULL;
    bigpoly_zero(p);

    len = strlen(s);
    if (len == 0) return BIGNUM_ERR_PARSE;

    i = 0;
    while (i < len) {
        char cbuf[128];
        size_t cn = 0;
        int exp = 0;
        int rc;

        while (i < len && s[i] == ' ') i++;
        if (i >= len) break;

        if (s[i] == '+') { sign = 1; i++; }
        else if (s[i] == '-') { sign = -1; i++; }
        else sign = 1;

        while (i < len && s[i] != 'x' && s[i] != '+' && s[i] != '-') {
            if (s[i] == ' ') { i++; continue; }
            if (cn < sizeof(cbuf) - 1) cbuf[cn++] = s[i];
            i++;
        }
        cbuf[cn] = '\0';

        if (i < len && s[i] == 'x') {
            i++;
            if (i < len && s[i] == '^') {
                i++;
                exp = 0;
                while (i < len && s[i] >= '0' && s[i] <= '9') {
                    exp = exp * 10 + (s[i] - '0');
                    i++;
                }
                if (exp < 0 || exp >= BIGPOLY_MAX_TERMS) return BIGNUM_ERR_OVERFLOW;
            } else {
                exp = 1;
            }
        } else {
            exp = 0;
        }

        if (cn == 0) {
            strcpy(cbuf, "1");
        }

        {
            bigdec_t tmp;
            uint32_t tb[256];
            bigdec_init(&tmp, tb, 256);
            rc = bigdec_from_str(&tmp, cbuf);
            if (rc != BIGNUM_OK) return rc;
            if (sign < 0 && tmp.mantissa.sign > 0) tmp.mantissa.sign = -1;

            if (exp >= (int)p->n) {
                size_t k;
                for (k = p->n; k < (size_t)exp; k++) {
                    p->coeff[k].mantissa.len = 0;
                    p->coeff[k].mantissa.sign = 0;
                    p->coeff[k].scale = 0;
                }
                p->n = (size_t)exp + 1;
            }
            rc = bigdec_add(&p->coeff[exp], &tmp, &p->coeff[exp]);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    poly_trim(p);
    return BIGNUM_OK;
}

/* ---------- 格式化 ---------- */

int bigpoly_to_str(const bigpoly_t *p, char *out, size_t outlen)
{
    size_t pos = 0;
    int first = 1;
    size_t k;

    if (p == 0 || out == 0) return BIGNUM_ERR_NULL;

    if (p->n == 0) {
        if (outlen < 2) return BIGNUM_ERR_NOSPACE;
        out[0] = '0'; out[1] = '\0';
        return 1;
    }

    for (k = p->n; k > 0; k--) {
        size_t i = k - 1;
        char cbuf[256];
        int rc;
        int neg;

        if (p->coeff[i].mantissa.sign == 0) continue;

        rc = bigdec_to_str(&p->coeff[i], cbuf, sizeof cbuf);
        if (rc < 0) return rc;
        neg = cbuf[0] == '-';

        if (!first) {
            if (pos + 1 >= outlen) return BIGNUM_ERR_NOSPACE;
            out[pos++] = neg ? '-' : '+';
        } else if (neg) {
            if (pos + 1 >= outlen) return BIGNUM_ERR_NOSPACE;
            out[pos++] = '-';
        }

        {
            const char *mag = neg ? cbuf + 1 : cbuf;
            int is_one = (strcmp(mag, "1") == 0);

            if (i == 0) {
                size_t l = strlen(mag);
                if (pos + l + 1 >= outlen) return BIGNUM_ERR_NOSPACE;
                memcpy(out + pos, mag, l);
                pos += l;
            } else {
                if (!is_one) {
                    size_t l = strlen(mag);
                    if (pos + l + 2 >= outlen) return BIGNUM_ERR_NOSPACE;
                    memcpy(out + pos, mag, l);
                    pos += l;
                }
                if (pos + 2 >= outlen) return BIGNUM_ERR_NOSPACE;
                out[pos++] = 'x';
                if (i != 1) {
                    char eb[16];
                    int el = 0;
                    size_t t = i;
                    char rev[16];
                    int rl = 0;
                    while (t > 0) { rev[rl++] = (char)('0' + (t % 10)); t /= 10; }
                    eb[el++] = '^';
                    while (rl > 0) eb[el++] = rev[--rl];
                    eb[el] = '\0';
                    if (pos + (size_t)el + 1 >= outlen) return BIGNUM_ERR_NOSPACE;
                    memcpy(out + pos, eb, (size_t)el);
                    pos += (size_t)el;
                }
            }
        }
        first = 0;
    }

    if (first) {
        if (outlen < 2) return BIGNUM_ERR_NOSPACE;
        out[0] = '0'; out[1] = '\0';
        return 1;
    }
    out[pos] = '\0';
    return (int)pos;
}

/* ---------- 求值 ---------- */

int bigpoly_eval(const bigpoly_t *p, const bigdec_t *x, bigdec_t *dst)
{
    /* Horner: 从最高次往下 */
    bigdec_t acc;
    uint32_t ab[512];
    size_t k;
    int rc;

    if (p == 0 || x == 0 || dst == 0) return BIGNUM_ERR_NULL;
    bigdec_init(&acc, ab, 512);
    bigdec_from_i64(&acc, 0);

    for (k = p->n; k > 0; k--) {
        rc = bigdec_mul(&acc, x, &acc);
        if (rc != BIGNUM_OK) return rc;
        rc = bigdec_add(&acc, &p->coeff[k - 1], &acc);
        if (rc != BIGNUM_OK) return rc;
    }
    return coeff_copy(&acc, dst);
}

/* ---------- 加减乘 ---------- */

int bigpoly_add(const bigpoly_t *a, const bigpoly_t *b, bigpoly_t *dst)
{
    size_t n = a->n > b->n ? a->n : b->n;
    size_t i;
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (n > BIGPOLY_MAX_TERMS) return BIGNUM_ERR_OVERFLOW;

    if (n > dst->n) {
        size_t k;
        for (k = dst->n; k < n; k++) {
            dst->coeff[k].mantissa.len = 0;
            dst->coeff[k].mantissa.sign = 0;
            dst->coeff[k].scale = 0;
        }
        dst->n = n;
    }

    for (i = 0; i < n; i++) {
        bigdec_t s;
        uint32_t sb[512];
        bigdec_init(&s, sb, 512);

        if (i < a->n && i < b->n) {
            rc = bigdec_add(&a->coeff[i], &b->coeff[i], &s);
        } else if (i < a->n) {
            rc = coeff_copy(&a->coeff[i], &s);
        } else {
            rc = coeff_copy(&b->coeff[i], &s);
        }
        if (rc != BIGNUM_OK) return rc;

        rc = coeff_copy(&s, &dst->coeff[i]);
        if (rc != BIGNUM_OK) return rc;
    }
    poly_trim(dst);
    return BIGNUM_OK;
}

int bigpoly_sub(const bigpoly_t *a, const bigpoly_t *b, bigpoly_t *dst)
{
    size_t n = a->n > b->n ? a->n : b->n;
    size_t i;
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (n > BIGPOLY_MAX_TERMS) return BIGNUM_ERR_OVERFLOW;

    if (n > dst->n) {
        size_t k;
        for (k = dst->n; k < n; k++) {
            dst->coeff[k].mantissa.len = 0;
            dst->coeff[k].mantissa.sign = 0;
            dst->coeff[k].scale = 0;
        }
        dst->n = n;
    }

    for (i = 0; i < n; i++) {
        bigdec_t d;
        uint32_t db[512];
        bigdec_init(&d, db, 512);

        if (i < a->n && i < b->n) {
            rc = bigdec_sub(&a->coeff[i], &b->coeff[i], &d);
        } else if (i < a->n) {
            rc = coeff_copy(&a->coeff[i], &d);
        } else {
            rc = bigdec_neg(&b->coeff[i], &d);
        }
        if (rc != BIGNUM_OK) return rc;

        rc = coeff_copy(&d, &dst->coeff[i]);
        if (rc != BIGNUM_OK) return rc;
    }
    poly_trim(dst);
    return BIGNUM_OK;
}

int bigpoly_mul(const bigpoly_t *a, const bigpoly_t *b, bigpoly_t *dst)
{
    size_t i, j, n;
    uint32_t accbuf[BIGPOLY_MAX_TERMS][256];
    bigdec_t acc[BIGPOLY_MAX_TERMS];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->n == 0 || b->n == 0) { bigpoly_zero(dst); return BIGNUM_OK; }

    n = a->n + b->n - 1;
    if (n > BIGPOLY_MAX_TERMS) return BIGNUM_ERR_OVERFLOW;

    for (i = 0; i < n; i++) {
        bigdec_init(&acc[i], accbuf[i], 256);
        bigdec_from_i64(&acc[i], 0);
    }

    for (i = 0; i < a->n; i++) {
        for (j = 0; j < b->n; j++) {
            bigdec_t t;
            uint32_t tb[512];
            bigdec_init(&t, tb, 512);
            rc = bigdec_mul(&a->coeff[i], &b->coeff[j], &t);
            if (rc != BIGNUM_OK) return rc;
            rc = bigdec_add(&acc[i + j], &t, &acc[i + j]);
            if (rc != BIGNUM_OK) return rc;
        }
    }

    dst->n = n;
    for (i = 0; i < n; i++) {
        rc = coeff_copy(&acc[i], &dst->coeff[i]);
        if (rc != BIGNUM_OK) return rc;
    }
    poly_trim(dst);
    return BIGNUM_OK;
}

/* ---------- 除法 ---------- */

int bigpoly_divmod(const bigpoly_t *a, const bigpoly_t *b,
                   bigpoly_t *q, bigpoly_t *r, int digits)
{
    bigpoly_t rem, quo;
    uint32_t rbuf[BIGPOLY_MAX_TERMS * 128];
    uint32_t qbuf[BIGPOLY_MAX_TERMS * 128];
    int rc;

    if (a == 0 || b == 0) return BIGNUM_ERR_NULL;
    if (b->n == 0) return BIGNUM_ERR_DIVZERO;

    rc = bigpoly_init(&rem, rbuf, 128);
    if (rc != BIGNUM_OK) return rc;
    rc = bigpoly_init(&quo, qbuf, 128);
    if (rc != BIGNUM_OK) return rc;

    {
        size_t i;
        rem.n = a->n;
        for (i = 0; i < a->n; i++) {
            rc = coeff_copy(&a->coeff[i], &rem.coeff[i]);
            if (rc != BIGNUM_OK) return rc;
        }
    }

    while (rem.n > 0 && rem.n >= b->n) {
        int dega = (int)rem.n - 1;
        int degb = (int)b->n - 1;
        int shift = dega - degb;
        uint32_t lb[512], tb[512];
        bigdec_t lead, t;

        bigdec_init(&lead, lb, 512);
        bigdec_init(&t, tb, 512);

        rc = bigdec_div(&rem.coeff[dega], &b->coeff[degb], &lead, digits);
        if (rc != BIGNUM_OK) return rc;

        if ((size_t)shift >= quo.n) {
            size_t k;
            for (k = quo.n; k <= (size_t)shift && k < BIGPOLY_MAX_TERMS; k++) {
                quo.coeff[k].mantissa.len = 0;
                quo.coeff[k].mantissa.sign = 0;
            }
            quo.n = (size_t)shift + 1;
        }
        rc = bigdec_add(&quo.coeff[shift], &lead, &quo.coeff[shift]);
        if (rc != BIGNUM_OK) return rc;

        /* rem -= lead * b * x^shift */
        {
            size_t j;
            for (j = 0; j < b->n; j++) {
                rc = bigdec_mul(&lead, &b->coeff[j], &t);
                if (rc != BIGNUM_OK) return rc;
                if (j + (size_t)shift >= rem.n) {
                    size_t k;
                    for (k = rem.n; k <= j + (size_t)shift && k < BIGPOLY_MAX_TERMS; k++) {
                        rem.coeff[k].mantissa.len = 0;
                        rem.coeff[k].mantissa.sign = 0;
                    }
                    rem.n = j + (size_t)shift + 1;
                }
                rc = bigdec_sub(&rem.coeff[j + shift], &t, &rem.coeff[j + shift]);
                if (rc != BIGNUM_OK) return rc;
            }
        }
        poly_trim(&rem);
    }

    if (q != 0) {
        size_t i;
        q->n = quo.n;
        for (i = 0; i < quo.n; i++) {
            rc = coeff_copy(&quo.coeff[i], &q->coeff[i]);
            if (rc != BIGNUM_OK) return rc;
        }
        poly_trim(q);
    }
    if (r != 0) {
        size_t i;
        r->n = rem.n;
        for (i = 0; i < rem.n; i++) {
            rc = coeff_copy(&rem.coeff[i], &r->coeff[i]);
            if (rc != BIGNUM_OK) return rc;
        }
        poly_trim(r);
    }
    return BIGNUM_OK;
}

/* ---------- 导数 ---------- */

int bigpoly_deriv(const bigpoly_t *a, bigpoly_t *dst)
{
    size_t i;
    int rc;

    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->n <= 1) {
        bigpoly_zero(dst);
        return BIGNUM_OK;
    }

    dst->n = a->n - 1;
    for (i = 1; i < a->n; i++) {
        bigdec_t t;
        uint32_t tb[512];
        bigdec_init(&t, tb, 512);
        {
            bigdec_t k;
            uint32_t kb[64];
            bigdec_init(&k, kb, 64);
            bigdec_from_i64(&k, (int64_t)i);
            rc = bigdec_mul(&a->coeff[i], &k, &t);
            if (rc != BIGNUM_OK) return rc;
        }
        rc = coeff_copy(&t, &dst->coeff[i - 1]);
        if (rc != BIGNUM_OK) return rc;
    }
    poly_trim(dst);
    return BIGNUM_OK;
}
