/*
 * fuzz_mod.c - 同余随机对照
 *
 * 输出 "a b m addmod submod mulmod powmod"，由 build.sh 拿 Python 逐条比对。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bignum.h"

#define BUFC 128

static unsigned long long st;
static unsigned long long rnd(void)
{
    st ^= st << 13;
    st ^= st >> 7;
    st ^= st << 17;
    return st;
}

/* 造一个 0..bits 位的随机数（带随机符号） */
static void rand_big(bignum_t *n, int bits, int allow_neg)
{
    char s[2048];
    int len = 0, i, digs;

    digs = bits / 3 + 1;   /* 3.32 bit/位十进制，取小一点 */
    if (digs > 600) digs = 600;
    if (digs < 1) digs = 1;

    /* 第一位非零 */
    s[len++] = (char)('1' + (rnd() % 9));
    for (i = 1; i < digs; i++) {
        s[len++] = (char)('0' + (rnd() % 10));
    }
    s[len] = 0;
    if (allow_neg && (rnd() & 1u)) {
        memmove(s + 1, s, (size_t)len + 1);
        s[0] = '-';
    }
    bignum_from_str(n, s);
}

int main(int argc, char **argv)
{
    int rounds = argc > 1 ? atoi(argv[1]) : 100;
    int k;
    uint32_t ab[BUFC], bb[BUFC], mb[BUFC], rb[BUFC], eb[BUFC];
    uint32_t t1b[BUFC], t2b[BUFC], t3b[BUFC], t4b[BUFC];
    bignum_t a, b, m, r, e, t1, t2, t3, t4;
    char sa[2048], sb[2048], sm[2048], s1[2048], s2[2048], s3[2048], s4[2048];

    st = 0x123456789abcdefULL;

    bignum_init(&a, ab, BUFC);
    bignum_init(&b, bb, BUFC);
    bignum_init(&m, mb, BUFC);
    bignum_init(&r, rb, BUFC);
    bignum_init(&e, eb, BUFC);
    bignum_init(&t1, t1b, BUFC);
    bignum_init(&t2, t2b, BUFC);
    bignum_init(&t3, t3b, BUFC);
    bignum_init(&t4, t4b, BUFC);

    for (k = 0; k < rounds; k++) {
        int bits = 8 + (int)(rnd() % 60);   /* 8..67 位十进制 */
        int ebits = 1 + (int)(rnd() % 12);  /* 指数小一点，模幂才跑得完 */

        rand_big(&a, bits, 1);
        rand_big(&b, bits, 1);
        rand_big(&m, bits, 0);              /* 模数不取负 */
        rand_big(&e, ebits, 0);

        if (bignum_is_zero(&m)) { bignum_from_i64(&m, 7); }

        if (bignum_addmod(&a, &b, &m, &t1) != BIGNUM_OK) { printf("ERR\n"); continue; }
        if (bignum_submod(&a, &b, &m, &t2) != BIGNUM_OK) { printf("ERR\n"); continue; }
        if (bignum_mulmod(&a, &b, &m, &t3) != BIGNUM_OK) { printf("ERR\n"); continue; }
        if (bignum_powmod(&a, &e, &m, &t4) != BIGNUM_OK) { printf("ERR\n"); continue; }

        bignum_to_str(&a, sa, sizeof sa);
        bignum_to_str(&b, sb, sizeof sb);
        bignum_to_str(&m, sm, sizeof sm);
        bignum_to_str(&e, s1, sizeof s1);
        bignum_to_str(&t1, s2, sizeof s2);
        bignum_to_str(&t2, s3, sizeof s3);
        bignum_to_str(&t3, s4, sizeof s4);

        printf("%s %s %s %s %s %s %s ", sa, sb, sm, s1, s2, s3, s4);
        bignum_to_str(&t4, s1, sizeof s1);
        printf("%s\n", s1);
    }
    return 0;
}
