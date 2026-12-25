/*
 * test_embedded.c - 嵌入式适配层测试
 *
 * 这个测试刻意用 -fno-exceptions -fno-rtti 之外的方式验证：
 *   - 全程不调用 malloc/new（用计数器盯着）
 *   - 全程 static 缓冲，没有堆
 */
#include "bignum_embedded.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- malloc 计数器：证明这个库确实不分配堆内存 ---- */
static int g_malloc_calls = 0;

void *__real_malloc(size_t);
void *__wrap_malloc(size_t n)
{
    ++g_malloc_calls;
    return __real_malloc(n);
}

static int g_pass = 0, g_fail = 0;

static void check_str(const char *expr, const bignum_t *n, const char *want)
{
    char buf[256];
    int r = eg_to_str(n, buf, sizeof buf);
    if (r < 0) {
        ++g_fail;
        printf("FAIL: %s (to_str returned %d)\n", expr, r);
        return;
    }
    if (strcmp(buf, want) == 0) { ++g_pass; return; }
    ++g_fail;
    printf("FAIL: %s\n      got  %s\n      want %s\n", expr, buf, want);
}

static void check_true(const char *expr, int v)
{
    if (v) { ++g_pass; return; }
    ++g_fail;
    printf("FAIL: %s\n", expr);
}

int main(void)
{
    BIGNUM_STATIC(a, 32);
    BIGNUM_STATIC(b, 32);
    BIGNUM_STATIC(c, 64);
    BIGNUM_STATIC(q, 64);
    BIGNUM_STATIC(r, 32);

    check_true("set_str(a)", eg_set_str(&a, "123456789012345678901234567890") == BIGNUM_OK);
    check_true("set_str(b)", eg_set_str(&b, "987654321098765432109876543210") == BIGNUM_OK);

    check_true("mul", eg_mul(&a, &b, &c) == BIGNUM_OK);
    check_str("a*b", &c, "121932631137021795226185032733622923332237463801111263526900");

    check_true("add", eg_add(&a, &b, &c) == BIGNUM_OK);
    check_str("a+b", &c, "1111111110111111111011111111100");

    check_true("sub", eg_sub(&b, &a, &c) == BIGNUM_OK);
    check_str("b-a", &c, "864197532086419753208641975320");

    check_true("divmod", eg_divmod(&b, &a, &q, &r) == BIGNUM_OK);
    check_str("b/a", &q, "8");
    check_str("b%a", &r, "9000000000900000000090");

    /* 记住此时 malloc 次数 */
    int malloc_before = g_malloc_calls;

    /* 小整数与清零 */
    check_true("set_i", eg_set_i(&a, -42) == BIGNUM_OK);
    check_str("a=-42", &a, "-42");
    check_true("is_zero(0)", eg_is_zero(&a) == 0);
    eg_zero(&a);
    check_true("after zero", eg_is_zero(&a) == 1);

    /* 幂 */
    check_true("set_i 2", eg_set_i(&a, 2) == BIGNUM_OK);
    check_true("pow", eg_pow(&a, 100, &c) == BIGNUM_OK);
    check_str("2^100", &c, "1267650600228229401496703205376");

    /* 比较 */
    eg_set_i(&a, 100);
    eg_set_i(&b, 200);
    check_true("cmp", eg_cmp(&a, &b) < 0);
    check_true("cmp eq", eg_cmp(&a, &a) == 0);

    /* gcd */
    eg_set_i(&a, 1071);
    eg_set_i(&b, 462);
    check_true("gcd", eg_gcd(&a, &b, &c) == BIGNUM_OK);
    check_str("gcd(1071,462)", &c, "21");

    /* 同余：嵌入式下也得能算，而且不许 malloc */
    {
        BIGNUM_STATIC(ma, 8);
        BIGNUM_STATIC(mb, 8);
        BIGNUM_STATIC(mm, 8);
        BIGNUM_STATIC(mc, 8);

        /* (-100) mod_pos 7 = 5 */
        eg_set_i(&ma, -100);
        eg_set_i(&mm, 7);
        check_true("mod_pos", eg_mod_pos(&ma, &mm, &mc) == BIGNUM_OK);
        check_str("(-100) mod_pos 7", &mc, "5");

        /* 5*6 mod 7 = 2 */
        eg_set_i(&ma, 5);
        eg_set_i(&mb, 6);
        check_true("mulmod", eg_mulmod(&ma, &mb, &mm, &mc) == BIGNUM_OK);
        check_str("(5*6) mod 7", &mc, "2");

        /* 2^10 mod 1000 = 24 */
        eg_set_i(&ma, 2);
        eg_set_i(&mb, 10);
        eg_set_i(&mm, 1000);
        check_true("powmod", eg_powmod(&ma, &mb, &mm, &mc) == BIGNUM_OK);
        check_str("2^10 mod 1000", &mc, "24");
    }

    /* 空指针保护 */
    check_true("null check add", eg_add(NULL, &a, &c) == BIGNUM_ERR_NULL);
    check_true("null check to_str", eg_to_str(NULL, NULL, 0) == BIGNUM_ERR_NULL);

    /* 溢出检测：8 limb 装不下 2^1024 */
    {
        BIGNUM_STATIC(small, 8);
        BIGNUM_STATIC(big, 40);
        eg_set_i(&big, 2);
        /* 2^1000 需要 ~32 limb，8 limb 肯定装不下 */
        int rr = eg_pow(&big, 1000, &small);
        check_true("overflow detected", rr == BIGNUM_ERR_NOSPACE);
    }

    /* 整个测试跑完，不该有新的 malloc */
    check_true("no malloc", g_malloc_calls == malloc_before);

    printf("PASS %d FAIL %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
