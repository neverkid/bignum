/*
 * test_bigmatrix.c - 矩阵测试
 */
#include <stdio.h>
#include <string.h>
#include "bigmatrix.h"

static int g_pass = 0, g_fail = 0;
#define MBUF (BIGMAT_MAX_ROWS * BIGMAT_MAX_COLS * 128)
static uint32_t M1[MBUF], M2[MBUF], M3[MBUF], M4[MBUF];

static void chk(const char *name, const char *got, const char *want)
{
    if (strcmp(got, want) == 0) g_pass++;
    else { g_fail++; printf("  FAIL %s: got \"%s\" want \"%s\"\n", name, got, want); }
}

int main(void)
{
    bigmat_t a, b, c, d;
    char s[2048];

    bigmat_init(&a, M1, 128);
    bigmat_init(&b, M2, 128);
    bigmat_init(&c, M3, 128);
    bigmat_init(&d, M4, 128);

    /* 解析 */
    bigmat_from_str(&a, "1,2,3;4,5,6");
    bigmat_to_str(&a, s, sizeof s); chk("parse 2x3", s, "1,2,3;4,5,6");
    if (a.rows == 2 && a.cols == 3) g_pass++; else { g_fail++; printf("  FAIL shape\n"); }

    /* 转置 */
    bigmat_transpose(&a, &c);
    bigmat_to_str(&c, s, sizeof s); chk("transpose", s, "1,4;2,5;3,6");

    /* 加法 */
    bigmat_from_str(&a, "1,2;3,4");
    bigmat_from_str(&b, "5,6;7,8");
    bigmat_add(&a, &b, &c);
    bigmat_to_str(&c, s, sizeof s); chk("add", s, "6,8;10,12");

    /* 减法 */
    bigmat_sub(&a, &b, &c);
    bigmat_to_str(&c, s, sizeof s); chk("sub", s, "-4,-4;-4,-4");

    /* 乘法：[[1,2],[3,4]] * [[5,6],[7,8]] = [[19,22],[43,50]] */
    bigmat_mul(&a, &b, &c);
    bigmat_to_str(&c, s, sizeof s); chk("mul 2x2", s, "19,22;43,50");

    /* 矩形乘法：2x3 * 3x2 */
    bigmat_from_str(&a, "1,2,3;4,5,6");
    bigmat_from_str(&b, "7,8;9,10;11,12");
    bigmat_mul(&a, &b, &c);
    bigmat_to_str(&c, s, sizeof s); chk("mul 2x3*3x2", s, "58,64;139,154");

    /* 标量乘 */
    {
        bigdec_t k;
        uint32_t kb[256];
        bigdec_init(&k, kb, 256);
        bigdec_from_i64(&k, 2);
        bigmat_from_str(&a, "1,2;3,4");
        bigmat_scale(&a, &k, &c);
        bigmat_to_str(&c, s, sizeof s); chk("scale *2", s, "2,4;6,8");
    }

    /* 单位阵 */
    bigmat_identity(&a, 3);
    bigmat_to_str(&a, s, sizeof s); chk("identity 3", s, "1,0,0;0,1,0;0,0,1");

    /* 行列式：[[1,2],[3,4]] -> -2 */
    {
        bigdec_t det;
        uint32_t db[512];
        bigdec_init(&det, db, 512);
        bigmat_from_str(&a, "1,2;3,4");
        bigmat_det(&a, &det, 4);
        bigdec_to_str(&det, s, sizeof s); chk("det 2x2", s, "-2");
    }

    /* 行列式：[[6,1,1],[4,-2,5],[2,8,7]] -> -306 */
    {
        bigdec_t det;
        uint32_t db[512];
        bigdec_init(&det, db, 512);
        bigmat_from_str(&a, "6,1,1;4,-2,5;2,8,7");
        bigmat_det(&a, &det, 4);
        bigdec_to_str(&det, s, sizeof s); chk("det 3x3", s, "-306");
    }

    /* 逆：[[4,7],[2,6]] -> [[0.6,-0.7],[-0.2,0.4]] */
    {
        bigmat_from_str(&a, "4,7;2,6");
        bigmat_inv(&a, &c, 4);
        bigmat_to_str(&c, s, sizeof s); chk("inv 2x2", s, "0.6,-0.7;-0.2,0.4");
    }

    /* 逆 * 原矩阵 == 单位阵 */
    {
        bigmat_from_str(&a, "4,7;2,6");
        bigmat_inv(&a, &c, 4);
        bigmat_mul(&a, &c, &d);
        bigmat_to_str(&d, s, sizeof s); chk("A*inv(A)", s, "1,0;0,1");
    }

    /* 迹 */
    {
        bigdec_t tr;
        uint32_t tb[512];
        bigdec_init(&tr, tb, 512);
        bigmat_from_str(&a, "1,2;3,4");
        bigmat_trace(&a, &tr);
        bigdec_to_str(&tr, s, sizeof s); chk("trace", s, "5");
    }

    printf("\nPASS %d  FAIL %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
