/*
 * bignum_embedded.c - 嵌入式适配层实现
 *
 * 全都是薄封装：转发到 bignum.c，不做额外分配、不做重复检查。
 *
 * 这个文件的存在意义是「给嵌入式玩家一个认识的名字前缀」——
 * eg_ 前缀让调用处一眼看出这是嵌入式适配层来的。
 */
#include "bignum_embedded.h"

void eg_zero(bignum_t *n)
{
    if (n) bignum_zero(n);
}

int eg_set_str(bignum_t *n, const char *s)
{
    if (!n || !s) return BIGNUM_ERR_NULL;
    return bignum_from_str(n, s);
}

int eg_set_i(bignum_t *n, long v)
{
    if (!n) return BIGNUM_ERR_NULL;
    return bignum_from_i64(n, (int64_t)v);
}

int eg_to_str(const bignum_t *n, char *out, size_t outlen)
{
    if (!n || !out) return BIGNUM_ERR_NULL;
    return bignum_to_str(n, out, outlen);
}

int eg_add(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    if (!a || !b || !dst) return BIGNUM_ERR_NULL;
    return bignum_add(a, b, dst);
}

int eg_sub(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    if (!a || !b || !dst) return BIGNUM_ERR_NULL;
    return bignum_sub(a, b, dst);
}

int eg_mul(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    if (!a || !b || !dst) return BIGNUM_ERR_NULL;
    return bignum_mul(a, b, dst);
}

int eg_divmod(const bignum_t *a, const bignum_t *b,
              bignum_t *quo, bignum_t *rem)
{
    if (!a || !b || !quo) return BIGNUM_ERR_NULL;
    return bignum_divmod(a, b, quo, rem);
}

int eg_cmp(const bignum_t *a, const bignum_t *b)
{
    if (!a || !b) return 0;
    return bignum_cmp(a, b);
}

int eg_is_zero(const bignum_t *n)
{
    if (!n) return 1;
    return bignum_is_zero(n);
}

int eg_pow(const bignum_t *a, uint32_t exp, bignum_t *dst)
{
    if (!a || !dst) return BIGNUM_ERR_NULL;
    return bignum_pow(a, exp, dst);
}

int eg_gcd(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    if (!a || !b || !dst) return BIGNUM_ERR_NULL;
    return bignum_gcd(a, b, dst);
}

int eg_mod_pos(const bignum_t *a, const bignum_t *m, bignum_t *dst)
{
    if (!a || !m || !dst) return BIGNUM_ERR_NULL;
    return bignum_mod_pos(a, m, dst);
}

int eg_addmod(const bignum_t *a, const bignum_t *b,
              const bignum_t *m, bignum_t *dst)
{
    if (!a || !b || !m || !dst) return BIGNUM_ERR_NULL;
    return bignum_addmod(a, b, m, dst);
}

int eg_submod(const bignum_t *a, const bignum_t *b,
              const bignum_t *m, bignum_t *dst)
{
    if (!a || !b || !m || !dst) return BIGNUM_ERR_NULL;
    return bignum_submod(a, b, m, dst);
}

int eg_mulmod(const bignum_t *a, const bignum_t *b,
              const bignum_t *m, bignum_t *dst)
{
    if (!a || !b || !m || !dst) return BIGNUM_ERR_NULL;
    return bignum_mulmod(a, b, m, dst);
}

int eg_powmod(const bignum_t *a, const bignum_t *exp,
              const bignum_t *m, bignum_t *dst)
{
    if (!a || !exp || !m || !dst) return BIGNUM_ERR_NULL;
    return bignum_powmod(a, exp, m, dst);
}
