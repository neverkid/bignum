/*
 * bigmatrix.c - 二维矩阵实现
 */
#include "bigmatrix.h"
#include <string.h>

static int dec_copy_m(const bigdec_t *src, bigdec_t *dst)
{
    size_t i;
    if (src->mantissa.len > dst->mantissa.cap) return BIGNUM_ERR_NOSPACE;
    for (i = 0; i < src->mantissa.len; i++) dst->mantissa.limbs[i] = src->mantissa.limbs[i];
    dst->mantissa.len = src->mantissa.len;
    dst->mantissa.sign = src->mantissa.sign;
    dst->scale = src->scale;
    return BIGNUM_OK;
}

int bigmat_init(bigmat_t *m, uint32_t *buf, size_t cap)
{
    size_t i, j;
    if (m == 0 || buf == 0) return BIGNUM_ERR_NULL;
    m->rows = 0;
    m->cols = 0;
    for (i = 0; i < BIGMAT_MAX_ROWS; i++) {
        for (j = 0; j < BIGMAT_MAX_COLS; j++) {
            int rc = bigdec_init(&m->elem[i][j], buf + (i * BIGMAT_MAX_COLS + j) * cap, cap);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    return BIGNUM_OK;
}

void bigmat_zero(bigmat_t *m)
{
    size_t i, j;
    if (m == 0) return;
    for (i = 0; i < m->rows; i++) {
        for (j = 0; j < m->cols; j++) {
            bigdec_zero(&m->elem[i][j]);
        }
    }
}

int bigmat_set_shape(bigmat_t *m, size_t rows, size_t cols)
{
    size_t i, j;
    if (m == 0) return BIGNUM_ERR_NULL;
    if (rows > BIGMAT_MAX_ROWS || cols > BIGMAT_MAX_COLS) return BIGNUM_ERR_OVERFLOW;
    for (i = 0; i < rows; i++) {
        for (j = 0; j < cols; j++) {
            bigdec_zero(&m->elem[i][j]);
        }
    }
    m->rows = rows;
    m->cols = cols;
    return BIGNUM_OK;
}

int bigmat_identity(bigmat_t *m, size_t n)
{
    int rc;
    size_t i;
    if (m == 0) return BIGNUM_ERR_NULL;
    if (n > BIGMAT_MAX_ROWS || n > BIGMAT_MAX_COLS) return BIGNUM_ERR_OVERFLOW;
    rc = bigmat_set_shape(m, n, n);
    if (rc != BIGNUM_OK) return rc;
    for (i = 0; i < n; i++) {
        rc = bigdec_from_i64(&m->elem[i][i], 1);
        if (rc != BIGNUM_OK) return rc;
    }
    return BIGNUM_OK;
}

/* ---------- 解析 ---------- */

/*
 * "1,2,3;4,5,6"  -> 2x3
 * "1,2;3,4;5,6"  -> 3x2
 * 允许空格
 */
int bigmat_from_str(bigmat_t *m, const char *s)
{
    size_t len, i, k;
    size_t row = 0, col = 0;
    char cell[256];
    size_t cn = 0;
    int rc;

    if (m == 0 || s == 0) return BIGNUM_ERR_NULL;

    len = strlen(s);
    if (len == 0) return BIGNUM_ERR_PARSE;

    rc = bigmat_set_shape(m, 0, 0);
    if (rc != BIGNUM_OK) return rc;
    m->rows = 0;
    m->cols = 0;

    for (i = 0; i <= len; i++) {
        char c = (i < len) ? s[i] : ';';   /* 结尾当成一个续行符 */
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (cn > 0) {
                continue;
            }
            continue;
        }
        if (c == ',') {
            cell[cn] = '\0';
            if (cn == 0) return BIGNUM_ERR_PARSE;
            if (col >= BIGMAT_MAX_COLS) return BIGNUM_ERR_OVERFLOW;
            rc = bigdec_from_str(&m->elem[row][col], cell);
            if (rc != BIGNUM_OK) return rc;
            col++;
            cn = 0;
            continue;
        }
        if (c == ';') {
            if (cn > 0) {
                if (col >= BIGMAT_MAX_COLS) return BIGNUM_ERR_OVERFLOW;
                cell[cn] = '\0';
                rc = bigdec_from_str(&m->elem[row][col], cell);
                if (rc != BIGNUM_OK) return rc;
                col++;
                cn = 0;
            }
            if (col == 0) {
                if (i >= len) break;
                continue;
            }
            if (m->cols == 0) {
                m->cols = col;
            } else if (m->cols != col) {
                return BIGNUM_ERR_PARSE;   /* 列数不一致 */
            }
            row++;
            if (row > BIGMAT_MAX_ROWS) return BIGNUM_ERR_OVERFLOW;
            if (i >= len) break;
            col = 0;
            continue;
        }
        if (cn < sizeof(cell) - 1) cell[cn++] = c;
    }

    m->rows = row;
    if (m->rows == 0 || m->cols == 0) return BIGNUM_ERR_PARSE;
    (void)k;
    return BIGNUM_OK;
}

/* ---------- 格式化 ---------- */

int bigmat_to_str(const bigmat_t *m, char *out, size_t outlen)
{
    size_t i, j, pos = 0;
    if (m == 0 || out == 0) return BIGNUM_ERR_NULL;

    for (i = 0; i < m->rows; i++) {
        for (j = 0; j < m->cols; j++) {
            char cbuf[256];
            int rc = bigdec_to_str(&m->elem[i][j], cbuf, sizeof cbuf);
            size_t l;
            if (rc < 0) return rc;
            l = strlen(cbuf);
            if (pos + l + 3 >= outlen) return BIGNUM_ERR_NOSPACE;
            memcpy(out + pos, cbuf, l);
            pos += l;
            if (j + 1 < m->cols) {
                out[pos++] = ',';
            }
        }
        if (i + 1 < m->rows) {
            out[pos++] = ';';
        }
    }
    out[pos] = '\0';
    return (int)pos;
}

/* ---------- 转置 ---------- */

int bigmat_transpose(const bigmat_t *a, bigmat_t *dst)
{
    size_t i, j;
    int rc;
    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->cols > BIGMAT_MAX_ROWS || a->rows > BIGMAT_MAX_COLS) return BIGNUM_ERR_OVERFLOW;

    rc = bigmat_set_shape(dst, a->cols, a->rows);
    if (rc != BIGNUM_OK) return rc;
    for (i = 0; i < a->rows; i++) {
        for (j = 0; j < a->cols; j++) {
            rc = dec_copy_m(&a->elem[i][j], &dst->elem[j][i]);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    return BIGNUM_OK;
}

/* ---------- 加减 ---------- */

int bigmat_add(const bigmat_t *a, const bigmat_t *b, bigmat_t *dst)
{
    size_t i, j;
    int rc;
    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->rows != b->rows || a->cols != b->cols) return BIGNUM_ERR_OVERFLOW;

    rc = bigmat_set_shape(dst, a->rows, a->cols);
    if (rc != BIGNUM_OK) return rc;
    for (i = 0; i < a->rows; i++) {
        for (j = 0; j < a->cols; j++) {
            rc = bigdec_add(&a->elem[i][j], &b->elem[i][j], &dst->elem[i][j]);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    return BIGNUM_OK;
}

int bigmat_sub(const bigmat_t *a, const bigmat_t *b, bigmat_t *dst)
{
    size_t i, j;
    int rc;
    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->rows != b->rows || a->cols != b->cols) return BIGNUM_ERR_OVERFLOW;

    rc = bigmat_set_shape(dst, a->rows, a->cols);
    if (rc != BIGNUM_OK) return rc;
    for (i = 0; i < a->rows; i++) {
        for (j = 0; j < a->cols; j++) {
            rc = bigdec_sub(&a->elem[i][j], &b->elem[i][j], &dst->elem[i][j]);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    return BIGNUM_OK;
}

/* ---------- 乘法 ---------- */

int bigmat_mul(const bigmat_t *a, const bigmat_t *b, bigmat_t *dst)
{
    size_t i, j, k;
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->cols != b->rows) return BIGNUM_ERR_OVERFLOW;
    if (a->rows > BIGMAT_MAX_ROWS || b->cols > BIGMAT_MAX_COLS) return BIGNUM_ERR_OVERFLOW;

    {
        bigdec_t acc;
        uint32_t accb[256];
        bigdec_init(&acc, accb, 256);

        /* 先把结果算在临时区，避免 dst == a */
        bigdec_t res[BIGMAT_MAX_ROWS][BIGMAT_MAX_COLS];
        uint32_t rbuf[BIGMAT_MAX_ROWS][BIGMAT_MAX_COLS][256];

        for (i = 0; i < a->rows; i++) {
            for (j = 0; j < b->cols; j++) {
                bigdec_init(&res[i][j], rbuf[i][j], 256);
                bigdec_from_i64(&res[i][j], 0);
                for (k = 0; k < a->cols; k++) {
                    bigdec_t t;
                    uint32_t tb[512];
                    bigdec_init(&t, tb, 512);
                    rc = bigdec_mul(&a->elem[i][k], &b->elem[k][j], &t);
                    if (rc != BIGNUM_OK) return rc;
                    rc = bigdec_add(&res[i][j], &t, &res[i][j]);
                    if (rc != BIGNUM_OK) return rc;
                }
            }
        }

        rc = bigmat_set_shape(dst, a->rows, b->cols);
        if (rc != BIGNUM_OK) return rc;
        for (i = 0; i < a->rows; i++) {
            for (j = 0; j < b->cols; j++) {
                rc = dec_copy_m(&res[i][j], &dst->elem[i][j]);
                if (rc != BIGNUM_OK) return rc;
            }
        }
    }
    return BIGNUM_OK;
}

int bigmat_scale(const bigmat_t *a, const bigdec_t *s, bigmat_t *dst)
{
    size_t i, j;
    int rc;
    if (a == 0 || s == 0 || dst == 0) return BIGNUM_ERR_NULL;

    rc = bigmat_set_shape(dst, a->rows, a->cols);
    if (rc != BIGNUM_OK) return rc;
    for (i = 0; i < a->rows; i++) {
        for (j = 0; j < a->cols; j++) {
            rc = bigdec_mul(&a->elem[i][j], s, &dst->elem[i][j]);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    return BIGNUM_OK;
}

/* ---------- 行列式 ---------- */

/*
 * 行列式：不用除法，全在整数域里算（所以精确，不会丢精度）。
 *
 * 做法是「交叉消元」：对第 i 行，把第 j 行整体乘以 w[i][i]，
 * 再减去 w[j][i] * 第 i 行。这样每个元素都是 (a*d - b*c) 的形式，
 * 于是行列式的值会放大 prod(主元) 倍 —— 先按住不除，最后一次性除掉。
 */
int bigmat_det(const bigmat_t *a, bigdec_t *dst, int digits)
{
    bigmat_t w;
    uint32_t wbuf[BIGMAT_MAX_ROWS * BIGMAT_MAX_COLS * 512];
    bigdec_t prod, tmp, tmp2;
    uint32_t pb[1024], tb[1024], t2b[1024];
    size_t i, j, k;
    int sign = 1;
    int rc;

    (void)digits;
    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->rows != a->cols) return BIGNUM_ERR_OVERFLOW;

    rc = bigmat_init(&w, wbuf, 512);
    if (rc != BIGNUM_OK) return rc;
    for (i = 0; i < a->rows; i++) {
        for (j = 0; j < a->cols; j++) {
            rc = dec_copy_m(&a->elem[i][j], &w.elem[i][j]);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    w.rows = a->rows;
    w.cols = a->cols;

    bigdec_init(&prod, pb, 1024);
    bigdec_init(&tmp, tb, 1024);
    bigdec_init(&tmp2, t2b, 1024);
    bigdec_from_i64(&prod, 1);

    for (i = 0; i < a->rows; i++) {
        size_t piv = i;
        while (piv < a->rows && w.elem[piv][i].mantissa.sign == 0) piv++;
        if (piv == a->rows) {
            bigdec_from_i64(dst, 0);
            return BIGNUM_OK;
        }
        if (piv != i) {
            for (k = 0; k < a->cols; k++) {
                bigdec_t t = w.elem[i][k];
                w.elem[i][k] = w.elem[piv][k];
                w.elem[piv][k] = t;
            }
            sign = -sign;
        }
        if (i + 1 == a->rows) break;

        /* 把第 i 行以下消成 0，但只乘不除。
           注意：k=i 那一步会把 w[j][i] 改成 0，
           而后面 k>i 还要用它的原值 —— 所以先把 w[j][i] 存起来。 */
        for (j = i + 1; j < a->rows; j++) {
            bigdec_t factor;
            uint32_t fb[1024];
            if (w.elem[j][i].mantissa.sign == 0) continue;
            bigdec_init(&factor, fb, 1024);
            rc = dec_copy_m(&w.elem[j][i], &factor);
            if (rc != BIGNUM_OK) return rc;

            for (k = i; k < a->cols; k++) {
                bigdec_t p1, p2;
                uint32_t b1[1024], b2[1024];
                bigdec_init(&p1, b1, 1024);
                bigdec_init(&p2, b2, 1024);
                rc = bigdec_mul(&w.elem[j][k], &w.elem[i][i], &p1);
                if (rc != BIGNUM_OK) return rc;
                rc = bigdec_mul(&w.elem[i][k], &factor, &p2);
                if (rc != BIGNUM_OK) return rc;
                rc = bigdec_sub(&p1, &p2, &w.elem[j][k]);
                if (rc != BIGNUM_OK) return rc;
            }
        }
    }

    /*
     * 消元过程中第 j 行被乘了 p_i（i<j 各一次），
     * 而 prod 里的 p_i 又是被放大过的值。
     * 总放大倍数 = prod( p_i ^ (n-1-i) )，i=0..n-2
     * 于是 det = 上三角对角线乘积 / 总放大倍数
     */
    {
        bigdec_t denom, p;
        uint32_t db[1024], qb[1024];
        bigdec_init(&denom, db, 1024);
        bigdec_init(&p, qb, 1024);
        bigdec_from_i64(&denom, 1);

        for (i = 0; i < a->rows; i++) {
            rc = bigdec_mul(&prod, &w.elem[i][i], &prod);
            if (rc != BIGNUM_OK) return rc;
            if (i + 1 < a->rows) {
                /* denom *= w.elem[i][i] ^ (n-1-i) */
                int e = (int)(a->rows - 1 - i);
                rc = dec_copy_m(&w.elem[i][i], &p);
                if (rc != BIGNUM_OK) return rc;
                {
                    int t;
                    for (t = 0; t < e; t++) {
                        rc = bigdec_mul(&denom, &p, &denom);
                        if (rc != BIGNUM_OK) return rc;
                    }
                }
            }
        }
        rc = bigdec_div(&prod, &denom, &prod, 0);
        if (rc != BIGNUM_OK) return rc;
    }

    if (sign < 0 && prod.mantissa.sign != 0) {
        prod.mantissa.sign = -prod.mantissa.sign;
    }
    return dec_copy_m(&prod, dst);
}

/* ---------- 逆 ---------- */

int bigmat_inv(const bigmat_t *a, bigmat_t *dst, int digits)
{
    bigmat_t w;
    uint32_t wbuf[BIGMAT_MAX_ROWS * BIGMAT_MAX_COLS * 256];
    size_t i, j, k;
    int rc;

    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->rows != a->cols) return BIGNUM_ERR_OVERFLOW;
    if (a->rows > BIGMAT_MAX_ROWS) return BIGNUM_ERR_OVERFLOW;

    rc = bigmat_init(&w, wbuf, 256);
    if (rc != BIGNUM_OK) return rc;

    for (i = 0; i < a->rows; i++) {
        for (j = 0; j < a->cols; j++) {
            rc = dec_copy_m(&a->elem[i][j], &w.elem[i][j]);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    w.rows = a->rows;
    w.cols = a->cols;

    rc = bigmat_identity(dst, a->rows);
    if (rc != BIGNUM_OK) return rc;

    for (i = 0; i < a->rows; i++) {
        size_t piv = i;
        while (piv < a->rows && w.elem[piv][i].mantissa.sign == 0) piv++;
        if (piv == a->rows) return BIGNUM_ERR_DIVZERO;   /* 奇异 */

        if (piv != i) {
            for (k = 0; k < a->cols; k++) {
                bigdec_t t = w.elem[i][k];
                w.elem[i][k] = w.elem[piv][k];
                w.elem[piv][k] = t;
            }
            for (k = 0; k < a->rows; k++) {
                bigdec_t t = dst->elem[i][k];
                dst->elem[i][k] = dst->elem[piv][k];
                dst->elem[piv][k] = t;
            }
        }

        {
            bigdec_t pivval;
            uint32_t pvb[256];
            bigdec_init(&pivval, pvb, 256);
            rc = dec_copy_m(&w.elem[i][i], &pivval);
            if (rc != BIGNUM_OK) return rc;

            for (k = 0; k < a->cols; k++) {
                rc = bigdec_div(&w.elem[i][k], &pivval, &w.elem[i][k], digits);
                if (rc != BIGNUM_OK) return rc;
            }
            for (k = 0; k < a->rows; k++) {
                rc = bigdec_div(&dst->elem[i][k], &pivval, &dst->elem[i][k], digits);
                if (rc != BIGNUM_OK) return rc;
            }
        }

        for (j = 0; j < a->rows; j++) {
            if (j == i) continue;
            if (w.elem[j][i].mantissa.sign == 0) continue;
            {
                bigdec_t f;
                uint32_t fb[256];
                bigdec_init(&f, fb, 256);
                rc = dec_copy_m(&w.elem[j][i], &f);
                if (rc != BIGNUM_OK) return rc;

                for (k = 0; k < a->cols; k++) {
                    bigdec_t t;
                    uint32_t tb[512];
                    bigdec_init(&t, tb, 512);
                    rc = bigdec_mul(&f, &w.elem[i][k], &t);
                    if (rc != BIGNUM_OK) return rc;
                    rc = bigdec_sub(&w.elem[j][k], &t, &w.elem[j][k]);
                    if (rc != BIGNUM_OK) return rc;
                }
                for (k = 0; k < a->rows; k++) {
                    bigdec_t t;
                    uint32_t tb[512];
                    bigdec_init(&t, tb, 512);
                    rc = bigdec_mul(&f, &dst->elem[i][k], &t);
                    if (rc != BIGNUM_OK) return rc;
                    rc = bigdec_sub(&dst->elem[j][k], &t, &dst->elem[j][k]);
                    if (rc != BIGNUM_OK) return rc;
                }
            }
        }
    }
    return BIGNUM_OK;
}

int bigmat_trace(const bigmat_t *a, bigdec_t *dst)
{
    size_t i;
    bigdec_t acc;
    uint32_t ab[512];
    int rc;

    if (a == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (a->rows != a->cols) return BIGNUM_ERR_OVERFLOW;
    bigdec_init(&acc, ab, 512);
    bigdec_from_i64(&acc, 0);
    for (i = 0; i < a->rows; i++) {
        rc = bigdec_add(&acc, &a->elem[i][i], &acc);
        if (rc != BIGNUM_OK) return rc;
    }
    return dec_copy_m(&acc, dst);
}
