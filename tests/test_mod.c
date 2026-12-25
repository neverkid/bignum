/*
 * test_mod.c - 同余（模运算）测试
 *
 * 对照用 Python 的 %（它的余数落在 [0, m)，跟 mod_pos 同语义）
 */
#include <stdio.h>
#include <string.h>
#include "bignum.h"

static int pass = 0, fail = 0;

static void chk(int cond, const char *what)
{
    if (cond) { pass++; }
    else { fail++; printf("  FAIL: %s\n", what); }
}

/* 用字符串比较，省得每次都要造两个 bignum_t */
static void chk_val(int rc, const bignum_t *got, const char *expect, const char *what)
{
    char buf[4096];
    int r;
    if (rc != BIGNUM_OK) {
        fail++;
        printf("  FAIL: %s (rc=%d)\n", what, rc);
        return;
    }
    r = bignum_to_str(got, buf, sizeof buf);
    if (r < 0) {
        fail++;
        printf("  FAIL: %s (to_str rc=%d)\n", what, r);
        return;
    }
    if (strcmp(buf, expect) == 0) {
        pass++;
    } else {
        fail++;
        printf("  FAIL: %s -> got %s, want %s\n", what, buf, expect);
    }
}

#define BUFC 64
static uint32_t abuf[BUFC], bbuf[BUFC], mbuf[BUFC], rbuf[BUFC], ebuf[BUFC];

int main(void)
{
    bignum_t a, b, m, r, e;
    int rc;

    bignum_init(&a, abuf, BUFC);
    bignum_init(&b, bbuf, BUFC);
    bignum_init(&m, mbuf, BUFC);
    bignum_init(&r, rbuf, BUFC);
    bignum_init(&e, ebuf, BUFC);

    /* ---------- mod_pos：正负都要落进 [0, m) ---------- */
    bignum_from_i64(&a, -100);
    bignum_from_i64(&m, 7);
    rc = bignum_mod_pos(&a, &m, &r);
    chk_val(rc, &r, "5", "(-100) mod 7 = 5");

    /* 对照：bignum_mod 是 C 语义，还是 -2 —— 两套语义别混 */
    rc = bignum_mod(&a, &m, &r);
    chk_val(rc, &r, "-2", "bignum_mod(-100,7) 仍是 -2（C 语义）");

    bignum_from_i64(&a, 100);
    rc = bignum_mod_pos(&a, &m, &r);
    chk_val(rc, &r, "2", "100 mod 7 = 2");

    bignum_from_i64(&a, 7);
    rc = bignum_mod_pos(&a, &m, &r);
    chk_val(rc, &r, "0", "7 mod 7 = 0");

    bignum_from_i64(&a, 0);
    rc = bignum_mod_pos(&a, &m, &r);
    chk_val(rc, &r, "0", "0 mod 7 = 0");

    /* 模数为负：按 |m| 算 */
    bignum_from_i64(&a, -100);
    bignum_from_i64(&b, -7);
    rc = bignum_mod_pos(&a, &b, &r);
    chk_val(rc, &r, "5", "(-100) mod (-7) = 5（模数取绝对值）");

    /* m = 1 的边界：所有数都同余于 0 */
    bignum_from_i64(&a, 12345);
    bignum_from_i64(&m, 1);
    rc = bignum_mod_pos(&a, &m, &r);
    chk_val(rc, &r, "0", "12345 mod 1 = 0");

    /* 除零 */
    bignum_from_i64(&m, 0);
    bignum_from_i64(&a, 5);
    rc = bignum_mod_pos(&a, &m, &r);
    chk(rc == BIGNUM_ERR_DIVZERO, "mod_pos 除零 -> ERR_DIVZERO");

    /* ---------- 大数 mod_pos：跨 limb ---------- */
    bignum_from_str(&a, "1000000000000000000000000000000");   /* 1e30 */
    bignum_from_i64(&m, 7);
    rc = bignum_mod_pos(&a, &m, &r);
    chk_val(rc, &r, "1", "10^30 mod 7 = 1");   /* 10^30 = (10^6)^5, 10^6 mod 7 = 1 */

    bignum_from_str(&a, "123456789012345678901234567890");
    bignum_from_str(&m, "987654321098765432109876543210");
    rc = bignum_mod_pos(&a, &m, &r);
    chk_val(rc, &r, "123456789012345678901234567890",
            "a < m 时 mod_pos 就是 a 本身");

    /* ---------- addmod / submod / mulmod ---------- */
    bignum_from_i64(&a, 5);
    bignum_from_i64(&b, 6);
    bignum_from_i64(&m, 7);
    rc = bignum_addmod(&a, &b, &m, &r);
    chk_val(rc, &r, "4", "(5+6) mod 7 = 4");

    rc = bignum_submod(&a, &b, &m, &r);
    chk_val(rc, &r, "6", "(5-6) mod 7 = 6（负结果抬回正区间）");

    rc = bignum_mulmod(&a, &b, &m, &r);
    chk_val(rc, &r, "2", "(5*6) mod 7 = 2");

    /* 负数进 addmod/submod */
    bignum_from_i64(&a, -5);
    bignum_from_i64(&b, -6);
    rc = bignum_addmod(&a, &b, &m, &r);
    chk_val(rc, &r, "3", "(-5 + -6) mod 7 = 3");

    rc = bignum_submod(&a, &b, &m, &r);
    chk_val(rc, &r, "1", "(-5 - -6) mod 7 = 1");

    rc = bignum_mulmod(&a, &b, &m, &r);
    chk_val(rc, &r, "2", "(-5 * -6) mod 7 = 2");

    /* 大数相乘再取模：a*b 远超 64 位 */
    bignum_from_str(&a, "12345678901234567890123456789012345678901234567890");
    bignum_from_str(&b, "98765432109876543210987654321098765432109876543210");
    bignum_from_i64(&m, 1000003);
    rc = bignum_mulmod(&a, &b, &m, &r);
    chk(rc == BIGNUM_OK && !bignum_is_neg(&r), "mulmod 两个 50 位大数 -> 成功且非负");

    /* ---------- powmod ---------- */
    bignum_from_i64(&a, 2);
    bignum_from_i64(&e, 10);
    bignum_from_i64(&m, 1000);
    rc = bignum_powmod(&a, &e, &m, &r);
    chk_val(rc, &r, "24", "2^10 mod 1000 = 24");

    /* 经典的 Fermat 小定理：2^(p-1) ≡ 1 (mod p)，p=1000000007 */
    bignum_from_i64(&a, 2);
    bignum_from_i64(&e, 1000000006);
    bignum_from_str(&m, "1000000007");
    rc = bignum_powmod(&a, &e, &m, &r);
    chk_val(rc, &r, "1", "2^(10^9+6) mod (10^9+7) = 1（费马小定理）");

    /* 3^200 mod 7 = ? 3^6≡1 (mod 7)，200 = 6*33+2 → 3^2=9≡2 */
    bignum_from_i64(&a, 3);
    bignum_from_i64(&e, 200);
    bignum_from_i64(&m, 7);
    rc = bignum_powmod(&a, &e, &m, &r);
    chk_val(rc, &r, "2", "3^200 mod 7 = 2（用费马小定理规律验算）");

    /* exp = 0：任何数^0 = 1 */
    bignum_from_i64(&e, 0);
    rc = bignum_powmod(&a, &e, &m, &r);
    chk_val(rc, &r, "1", "3^0 mod 7 = 1");

    /* m = 1：exp=0 时也要归约到 0 */
    bignum_from_i64(&m, 1);
    bignum_from_i64(&a, 5);
    rc = bignum_powmod(&a, &e, &m, &r);
    chk_val(rc, &r, "0", "5^0 mod 1 = 0（1 mod 1 = 0）");

    /* 负数底数：(-2)^3 mod 5 = -8 mod 5 = 2 */
    bignum_from_i64(&a, -2);
    bignum_from_i64(&e, 3);
    bignum_from_i64(&m, 5);
    rc = bignum_powmod(&a, &e, &m, &r);
    chk_val(rc, &r, "2", "(-2)^3 mod 5 = 2");

    /* 负指数：拒绝 */
    bignum_from_i64(&a, 2);
    bignum_from_i64(&e, -3);
    bignum_from_i64(&m, 7);
    rc = bignum_powmod(&a, &e, &m, &r);
    chk(rc == BIGNUM_ERR_PARSE, "负指数 -> ERR_PARSE");

    /* 大指数：exp 是 64 位以上（跨 limb 的 getbit 要读得到） */
    bignum_from_i64(&a, 2);
    bignum_from_str(&e, "1000000000000000000000000");   /* 1e24 */
    bignum_from_str(&m, "1000000007");
    rc = bignum_powmod(&a, &e, &m, &r);
    chk(rc == BIGNUM_OK && !bignum_is_neg(&r), "exp 跨 limb（1e24）也能算出来");

    /* ---------- 同余恒等式：结合律、消去、幂等 ---------- */
    {
        bignum_t x, y, z, t1, t2;
        uint32_t xb[BUFC], yb[BUFC], zb[BUFC], t1b[BUFC], t2b[BUFC];
        bignum_init(&x, xb, BUFC);
        bignum_init(&y, yb, BUFC);
        bignum_init(&z, zb, BUFC);
        bignum_init(&t1, t1b, BUFC);
        bignum_init(&t2, t2b, BUFC);

        bignum_from_i64(&x, 12345);
        bignum_from_i64(&y, -6789);
        bignum_from_i64(&z, 98765);
        bignum_from_i64(&m, 1000000007);

        /* (x*y) mod m 与 x*y 直接算再 mod 一致 */
        bignum_mul(&x, &y, &t1);
        bignum_mod_pos(&t1, &m, &t1);
        bignum_mulmod(&x, &y, &m, &t2);
        chk(bignum_cmp(&t1, &t2) == 0, "mulmod 跟「先乘后 mod」结果一致");

        /* (x+y)*z ≡ x*z + y*z (mod m) */
        bignum_addmod(&x, &y, &m, &t1);
        bignum_mulmod(&t1, &z, &m, &t1);
        bignum_mulmod(&x, &z, &m, &t2);
        {
            bignum_t yz;
            uint32_t yzb[BUFC];
            bignum_init(&yz, yzb, BUFC);
            bignum_mulmod(&y, &z, &m, &yz);
            bignum_addmod(&t2, &yz, &m, &t2);
        }
        chk(bignum_cmp(&t1, &t2) == 0, "分配律：(x+y)z ≡ xz+yz (mod m)");
    }

    printf("  PASS %d  FAIL %d\n", pass, fail);
    return fail ? 1 : 0;
}
