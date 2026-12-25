/*
 * bignum_embedded.h - 嵌入式适配层
 *
 * 给裸机 / RTOS / 小内存设备用的：没有 STL、没有异常、没有堆、没有 malloc。
 *
 * 和底层 C 接口的区别就一点：底层要你「自己给一块 buffer 再 init」，
 * 这里给一个宏把这两步合成一步 —— 缓冲区是变量的一部分，声明即用。
 *
 * 用法（C99 / C++11 都行）：
 *     BIGNUM_STATIC(a, 32);      // 32 limb = 1024 位 → 十进制约 308 位
 *     BIGNUM_STATIC(b, 32);
 *     BIGNUM_STATIC(c, 64);
 *
 *     eg_set_str(&a, "123456789012345678901234567890");
 *     eg_set_str(&b, "987654321098765432109876543210");
 *     eg_mul(&a, &b, &c);        // BIGNUM_OK 或 BIGNUM_ERR_NOSPACE
 *
 * 容量对照（十进制位数 ≈ limb × 9.63）：
 *     4 limb →  128 位 →   38 位十进制
 *     8 limb →  256 位 →   77 位
 *    16 limb →  512 位 →  154 位
 *    32 limb → 1024 位 →  308 位
 *    64 limb → 2048 位 →  617 位
 *
 * 作者：Gitry_sort
 * 许可：MIT
 */
#ifndef BIGNUM_EMBEDDED_H
#define BIGNUM_EMBEDDED_H

#include "bignum.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 声明一个定长 bignum_t + 它的缓冲区。
 * 整个东西都在你的栈/静态区里，不 new、不 malloc、不查指针。
 *
 * 注意：它是个变量声明，不是语句 —— 放在文件作用域也没问题。
 */
#define BIGNUM_STATIC(name, nlimbs)                             \
    uint32_t name##_limbs[(nlimbs)];                            \
    bignum_t name = {(name##_limbs), (nlimbs), 0, 0}

/* ---------- 生命周期 ---------- */

/* 清零（BIGNUM_STATIC 已经清零，但复用的时候要这样重置） */
void eg_zero(bignum_t *n);

/* 解析十进制字符串。失败返回负数。 */
int  eg_set_str(bignum_t *n, const char *s);

/* 从整数赋值 */
int  eg_set_i(bignum_t *n, long v);

/*
 * 转十进制字符串。outlen 是缓冲区大小（含 '\0'）。
 * 返回写完的字符数（不含 '\0'），或 BIGNUM_ERR_NOSPACE。
 */
int  eg_to_str(const bignum_t *n, char *out, size_t outlen);

/* ---------- 四则 ---------- */

int  eg_add(const bignum_t *a, const bignum_t *b, bignum_t *dst);
int  eg_sub(const bignum_t *a, const bignum_t *b, bignum_t *dst);
int  eg_mul(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/* 商和余数一起给。rem 可以传 NULL。 */
int  eg_divmod(const bignum_t *a, const bignum_t *b,
               bignum_t *quo, bignum_t *rem);

/* ---------- 比较与判断 ---------- */

/* 返回 -1 / 0 / 1 */
int  eg_cmp(const bignum_t *a, const bignum_t *b);

int  eg_is_zero(const bignum_t *n);

/* ---------- 其余 ---------- */

int  eg_pow(const bignum_t *a, uint32_t exp, bignum_t *dst);
int  eg_gcd(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/* ---------- 同余（模运算） ---------- */

/*
 * 同 eg_mod_pos 算的是数学同余（余数落 [0, |m|)），
 * 不是 C 语义（bignum_mod 那套余数跟随被除数符号）。
 */

int  eg_mod_pos(const bignum_t *a, const bignum_t *m, bignum_t *dst);
int  eg_addmod(const bignum_t *a, const bignum_t *b,
               const bignum_t *m, bignum_t *dst);
int  eg_submod(const bignum_t *a, const bignum_t *b,
               const bignum_t *m, bignum_t *dst);
int  eg_mulmod(const bignum_t *a, const bignum_t *b,
               const bignum_t *m, bignum_t *dst);

/* (a ^ exp) mod m —— exp 也是 bignum_t（RSA 的指数上千位） */
int  eg_powmod(const bignum_t *a, const bignum_t *exp,
               const bignum_t *m, bignum_t *dst);

#ifdef __cplusplus
}  /* extern "C" */
#endif

#endif /* BIGNUM_EMBEDDED_H */
