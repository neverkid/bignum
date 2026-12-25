/*
 * bigmatrix.h - 二维矩阵，元素是 bigdec
 *
 * 行优先存储：a[i][j] = data[i*cols + j]
 * 固定上限 BIGMAT_MAX_ROWS x BIGMAT_MAX_COLS，内存调用者给。
 */
#ifndef BIGMATRIX_H
#define BIGMATRIX_H

#include "bigdec.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BIGMAT_MAX_ROWS 16
#define BIGMAT_MAX_COLS 16

typedef struct {
    bigdec_t elem[BIGMAT_MAX_ROWS][BIGMAT_MAX_COLS];
    size_t   rows;
    size_t   cols;
} bigmat_t;

/* buf 需要 BIGMAT_MAX_ROWS*BIGMAT_MAX_COLS*cap 个 uint32_t */
int  bigmat_init(bigmat_t *m, uint32_t *buf, size_t cap);

void bigmat_zero(bigmat_t *m);

/* 设置维度并把所有元素清零 */
int  bigmat_set_shape(bigmat_t *m, size_t rows, size_t cols);

/* 从字符串："1,2,3;4,5,6" —— 分号分行，逗号分列 */
int  bigmat_from_str(bigmat_t *m, const char *s);

/* 转字符串 */
int  bigmat_to_str(const bigmat_t *m, char *out, size_t outlen);

/* 单位矩阵 */
int  bigmat_identity(bigmat_t *m, size_t n);

/* 转置 */
int  bigmat_transpose(const bigmat_t *a, bigmat_t *dst);

/* 加减 */
int  bigmat_add(const bigmat_t *a, const bigmat_t *b, bigmat_t *dst);
int  bigmat_sub(const bigmat_t *a, const bigmat_t *b, bigmat_t *dst);

/* 乘法：a 是 r×k，b 是 k×c */
int  bigmat_mul(const bigmat_t *a, const bigmat_t *b, bigmat_t *dst);

/* 标量乘 */
int  bigmat_scale(const bigmat_t *a, const bigdec_t *s, bigmat_t *dst);

/* 行列式（只对方阵；用高斯消元） */
int  bigmat_det(const bigmat_t *a, bigdec_t *dst, int digits);

/* 求逆（只对方阵，且行列式非零） */
int  bigmat_inv(const bigmat_t *a, bigmat_t *dst, int digits);

/* 迹（方阵对角线之和） */
int  bigmat_trace(const bigmat_t *a, bigdec_t *dst);

#ifdef __cplusplus
}
#endif

#endif /* BIGMATRIX_H */
