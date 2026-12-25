/*
 * bignum.h - 任意精度整数运算库
 *
 * 设计约束（刻意为之）：
 *   - 只用 C99 与 C++11 的公分母，同一份代码 C / C++ 都能编译
 *   - 不依赖 STL（BIGNUM_NO_STL）
 *   - 不抛异常（BIGNUM_NO_EXCEPTIONS）
 *   - 不分配堆内存，一切由调用者给缓冲（BIGNUM_NO_ALLOC）
 *   - 不用 __int128（那是编译器扩展，不是标准）
 *
 * 作者：Gitry_sort
 * 许可：MIT
 */
#ifndef BIGNUM_H
#define BIGNUM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- 可配开关 ---------- */

/*
 * 三个「承诺宏」——它们不是开关，是编译期的保证。
 *
 * 核心算术（bignum.c / bigdec.c / bigcomplex.c / bigpoly.c / bigmatrix.c）
 * 本来就不碰 STL、不抛异常、不分配堆内存，所以这三个宏对核心库
 * 什么也不用做——它们只是把「本来就只有这个能力」给钉死：
 *
 *   gcc -std=c99 -DBIGNUM_NO_ALLOC      # 核心库照常编过
 *   gcc -std=c99 -DBIGNUM_NO_EXCEPTIONS
 *   gcc -std=c99 -DBIGNUM_NO_STL
 *
 * 它们真正管的是 C++ 适配层和 Qt 适配层：
 *
 *   BIGNUM_NO_STL         → bigint.hpp / qbigint.hpp 拒绝编译
 *                           （它们要 std::string / QString 才能进出）
 *   BIGNUM_NO_EXCEPTIONS  → bigint.hpp 拒绝编译（std::string 会抛）
 *   BIGNUM_NO_ALLOC       → bigint.hpp / qbigint.hpp 拒绝编译
 *                           （它们用 new[] 自己管那块缓冲）
 *
 * 开了任意一个，就老老实实用 C 接口（bignum.h）+ bignum_embedded.h。
 * 这样「嵌入式不会误引用了带堆、带异常、带 STL 的东西」是被编译器
 * 拦住的，而不是靠注释里一句「别那样用」。
 */

/*
 * BIGNUM_SLIM —— 嵌入式瘦身档。
 *
 * 默认不开。开了以后：Karatsuba 和 Knuth D 不编译，
 * 乘法退回学校算法、除法退回逐位长除，
 * 把栈从「umul_rec 33 KB」压到 6 KB 以内。
 *
 * 功能一样，只是慢。32 位 MCU 上看栈容量决定。
 */

/* 误差码。不抛异常的版本全靠它。 */
#define BIGNUM_OK             0
#define BIGNUM_ERR_NULL      -1   /* 传了空指针 */
#define BIGNUM_ERR_DIVZERO   -2   /* 除零 */
#define BIGNUM_ERR_NOSPACE   -3   /* 结果缓冲装不下 */
#define BIGNUM_ERR_PARSE     -4   /* 字符串解析失败 */
#define BIGNUM_ERR_OVERFLOW  -5   /* 数值溢出（比如数组装不下） */
#define BIGNUM_ERR_MEMORY    -6   /* 需要大内存却分配失败 */

/*
 * 核心数据结构。
 *
 * limb 用 uint32_t：比 uint16_t 快，又不像 uint64_t 那样依赖 64 位寄存器。
 * 所以 32 位单片机上也是原生单指令宽度。
 *
 * 数用「小端」存（limbs[0] 是最低位），符号单独一位。
 * 值 = sign * sum(limbs[i] * 2^(32*i))
 */
typedef struct {
    uint32_t *limbs;   /* 内存由调用者提供，本库不 new 也不 malloc */
    size_t    cap;     /* 容量：limbs 可用的个数 */
    size_t    len;     /* 实际有效个数（最高位非零，零则为 0） */
    int       sign;    /* 1 = 正，-1 = 负，0 = 零 */
} bignum_t;

/* ---------- 生命周期：由调用者管内存 ---------- */

/* 绑定一块外部缓冲。cap 必须是 limbs 能装下的元素个数。
 * 这是唯一的初始化入口，无论是否 NO_ALLOC。 */
int  bignum_init(bignum_t *n, uint32_t *buf, size_t cap);

/* 设为零 */
void bignum_zero(bignum_t *n);

/* 设为一个小整数（int64 范围内），返回 BIGNUM_OK / ERR_OVERFLOW */
int  bignum_from_i64(bignum_t *n, int64_t v);

/* ---------- 解析与格式化 ---------- */

/*
 * 从字符串解析，十进制（可带 +/- 号）。遇到第一个非法字符即停，
 * 返回 BIGNUM_ERR_PARSE。
 */
int  bignum_from_str(bignum_t *n, const char *s);

/*
 * 转为十进制字符串，写入 out（含结尾 '\0'）。
 * 返回所需字符数（不含 '\0'）；若 outlen 不够则返回 BIGNUM_ERR_NOSPACE。
 */
int  bignum_to_str(const bignum_t *n, char *out, size_t outlen);

/* ---------- 比较 ---------- */

/* 返回 -1 / 0 / 1 */
int  bignum_cmp(const bignum_t *a, const bignum_t *b);

/* 常用判断 */
int  bignum_is_zero(const bignum_t *n);
int  bignum_is_neg(const bignum_t *n);
int  bignum_is_one(const bignum_t *n);

/* ---------- 四则 ---------- */

/* dst = a + b。dst 可等于 a 或 b。 */
int  bignum_add(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/* dst = a - b。 */
int  bignum_sub(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/* dst = a * b。 */
int  bignum_mul(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/*
 * dst = a / b，rem = a % b（可选）。
 * 符号规则同 C 语言：商向零取整，余数与被除数同号。
 * rem 传 NULL 表示不要余数。
 */
int  bignum_divmod(const bignum_t *a, const bignum_t *b,
                   bignum_t *quo, bignum_t *rem);

/* 便捷版：只要商 */
int  bignum_div(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/* 便捷版：只要余数 */
int  bignum_mod(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/* ---------- 幂与移位 ---------- */

/* dst = a^exp，exp 是非负整数。 */
int  bignum_pow(const bignum_t *a, uint32_t exp, bignum_t *dst);

/* 左移 bits 位（即乘以 2^bits）。 */
int  bignum_shl(const bignum_t *a, size_t bits, bignum_t *dst);

/* 右移 bits 位（整除 2^bits，向负无穷取整）。 */
int  bignum_shr(const bignum_t *a, size_t bits, bignum_t *dst);

/* ---------- 数论 ---------- */

/* dst = |a| */
int  bignum_abs(const bignum_t *a, bignum_t *dst);

/* dst = -a */
int  bignum_neg(const bignum_t *a, bignum_t *dst);

/* 最大公约数（非负） */
int  bignum_gcd(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/* 最小公倍数 */
int  bignum_lcm(const bignum_t *a, const bignum_t *b, bignum_t *dst);

/* ---------- 同余（模运算） ---------- */

/*
 * 这里跟上面的 bignum_mod 不是一回事，两套语义别混：
 *
 *   bignum_mod      余数跟随被除数符号（C 语义）   -100 % 7  = -2
 *   bignum_mod_pos  余数永远落在 [0, |m|) 内        -100 mod 7 = 5
 *
 * 同余要用的是后者 —— 否则 (-100)^3 之类算到一半符号就乱了。
 * 模数 m 传负数时按 |m| 算（模数不带符号）。
 */

/* 非负余数：结果落在 [0, |m|)。m 为 0 返回 BIGNUM_ERR_DIVZERO。 */
int  bignum_mod_pos(const bignum_t *a, const bignum_t *m, bignum_t *dst);

/* (a + b) mod m */
int  bignum_addmod(const bignum_t *a, const bignum_t *b,
                   const bignum_t *m, bignum_t *dst);

/* (a - b) mod m */
int  bignum_submod(const bignum_t *a, const bignum_t *b,
                   const bignum_t *m, bignum_t *dst);

/* (a * b) mod m */
int  bignum_mulmod(const bignum_t *a, const bignum_t *b,
                   const bignum_t *m, bignum_t *dst);

/*
 * (a ^ exp) mod m —— 模幂。二进制幂（平方-乘）法，
 * 中间结果先取模再相乘，所以能把中间量压到 2*max(a,m) 位。
 *
 * exp 用 bignum_t 传而不是 uint32_t：RSA 的指数动辄上千位，
 * 那个才是这个函数真正的使用者。
 *
 * m 为 0 返回 BIGNUM_ERR_DIVZERO；exp 为负数返回 BIGNUM_ERR_PARSE。
 */
int  bignum_powmod(const bignum_t *a, const bignum_t *exp,
                   const bignum_t *m, bignum_t *dst);

/* ---------- 进制转换（2~36） ---------- */

/*
 * from_str / to_str 是十进制专用的，这里这两个支持 2~36 进制。
 *
 * 数字字符：0-9 再 A-Z（大小写都收），跟常见写法一致。
 * 解析到第一个非法字符（或字符串结束）就停，非法字符返回
 * BIGNUM_ERR_PARSE。base 不在 2~36 也返回 BIGNUM_ERR_PARSE。
 *
 * 输出用大写字母（A-Z）。base=16 不会自动加 "0x" 前缀 ——
 * 那是调用方的事，库里不猜。
 */
int  bignum_from_base(bignum_t *n, const char *s, int base);

/*
 * 转成 base 进制字符串写进 out（含 '\0'）。
 * 返回写进去的字符数（不含 '\0'）；不够返回 BIGNUM_ERR_NOSPACE。
 * 负数会带上 '-' 号。
 */
int  bignum_to_base(const bignum_t *n, int base, char *out, size_t outlen);

/* ---------- 素数与分解 ---------- */

/*
 * 整数平方根：返回 floor(sqrt(n))。
 * 负数返回 BIGNUM_ERR_PARSE。
 */
int  bignum_sqrt(const bignum_t *n, bignum_t *dst);

/*
 * Miller-Rabin 素性测试。
 *
 * rounds <= 0 时用默认轮数（前 12 个素数基，对 < 2^64 是确定的，
 * 更大的数在概率意义上可靠，误判率 < 4^-12）。
 * 小素数（< 2^64）会先过一遍确定性试除，所以小整数上的结果是准的。
 *
 * 返回 1 = 素数，0 = 合数，负数 = 错误码。
 */
int  bignum_is_prime(const bignum_t *n, int rounds);

/*
 * 找一个非平凡因子（Pollard rho）。
 * 返回 BIGNUM_OK 时 dst 装着一个因子（1 < dst < n）。
 * n 是素数时返回 BIGNUM_ERR_PARSE（找不到因子）。
 */
int  bignum_factor(const bignum_t *n, bignum_t *dst);

/* ---------- 位操作 ---------- */

/* 二进制位数（0 返回 0） */
size_t bignum_bitlen(const bignum_t *n);

/* 第 idx 位是 0 还是 1（idx 从 0 起） */
int  bignum_getbit(const bignum_t *n, size_t idx);

#ifdef __cplusplus
}  /* extern "C" */
#endif

#endif /* BIGNUM_H */
