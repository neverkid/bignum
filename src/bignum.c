/*
 * bignum.c - 任意精度整数运算实现
 *
 * 只用 C99 语法，C++ 里用 C++11 能直接编译这份文件。
 * 无动态分配、无异常、无 STL。
 */
#include "bignum.h"

/* 承诺宏的守门：核心库不许出现堆、STL */
#if defined(BIGNUM_NO_STL)
#  if defined(__cplusplus)
#    if defined(_GLIBCXX_VECTOR) || defined(_GLIBCXX_STRING) || \
        defined(_GLIBCXX_MAP)    || defined(_GLIBCXX_LIST)
#      error "BIGNUM_NO_STL: 核心库里不该出现 STL 头"
#    endif
#  endif
#endif

#if defined(BIGNUM_NO_ALLOC)
#  if defined(_STDLIB_H) || defined(_STDLIB_H_)
#    error "BIGNUM_NO_ALLOC: 核心库不该引进 <stdlib.h>（malloc/free 从这来）"
#  endif
#endif

/* ---------- 小工具 ---------- */

static void trim(bignum_t *n)
{
    while (n->len > 0 && n->limbs[n->len - 1] == 0) {
        n->len--;
    }
    if (n->len == 0) {
        n->sign = 0;
    }
}

static int set_u64(bignum_t *n, uint64_t v)
{
    n->sign = 0;
    n->len = 0;
    if (v == 0) {
        return BIGNUM_OK;
    }
    if (n->cap < 2) {
        return BIGNUM_ERR_NOSPACE;
    }
    n->limbs[0] = (uint32_t)(v & 0xFFFFFFFFu);
    n->limbs[1] = (uint32_t)(v >> 32);
    n->len = 2;
    n->sign = 1;
    trim(n);
    return BIGNUM_OK;
}

static int copy_into(const bignum_t *src, bignum_t *dst)
{
    if (dst->cap < src->len) {
        return BIGNUM_ERR_NOSPACE;
    }
    {
        size_t i;
        for (i = 0; i < src->len; i++) {
            dst->limbs[i] = src->limbs[i];
        }
    }
    dst->len = src->len;
    dst->sign = src->sign;
    return BIGNUM_OK;
}

/* 无符号加法：a + b -> dst，忽略符号，要求 dst 与 a b 不重叠 */
static int uadd(const uint32_t *a, size_t an,
                const uint32_t *b, size_t bn,
                uint32_t *dst, size_t dcap, size_t *dn)
{
    size_t i, n;
    uint64_t carry = 0;

    n = an > bn ? an : bn;
    if (n + 1 > dcap) {
        return BIGNUM_ERR_NOSPACE;
    }
    for (i = 0; i < n; i++) {
        uint64_t s = carry;
        if (i < an) s += a[i];
        if (i < bn) s += b[i];
        dst[i] = (uint32_t)(s & 0xFFFFFFFFu);
        carry = s >> 32;
    }
    if (carry) {
        dst[n] = (uint32_t)carry;
        n++;
    }
    *dn = n;
    return BIGNUM_OK;
}

/* 无符号比较，返回 -1/0/1 */
static int ucmp(const uint32_t *a, size_t an, const uint32_t *b, size_t bn)
{
    size_t i;
    if (an != bn) {
        return an > bn ? 1 : -1;
    }
    for (i = an; i > 0; i--) {
        if (a[i - 1] != b[i - 1]) {
            return a[i - 1] > b[i - 1] ? 1 : -1;
        }
    }
    return 0;
}

/* 无符号减法，要求 a >= b；结果写 dst */
static int usub(const uint32_t *a, size_t an,
                const uint32_t *b, size_t bn,
                uint32_t *dst, size_t dcap, size_t *dn)
{
    size_t i;
    uint64_t borrow = 0;

    if (dcap < an) {
        return BIGNUM_ERR_NOSPACE;
    }
    for (i = 0; i < an; i++) {
        uint64_t x = a[i];
        uint64_t y = (i < bn) ? b[i] : 0;
        if (x >= y + borrow) {
            dst[i] = (uint32_t)(x - y - borrow);
            borrow = 0;
        } else {
            dst[i] = (uint32_t)(0x100000000ull + x - y - borrow);
            borrow = 1;
        }
    }
    *dn = an;
    while (*dn > 0 && dst[*dn - 1] == 0) {
        (*dn)--;
    }
    return BIGNUM_OK;
}

/*
 * 无符号乘法 a * b -> dst。
 * 小规模走学校算法，超过阈值切 Karatsuba：
 *   a = a1*B + a0,  b = b1*B + b0
 *   a*b = z2*B^2 + ((a1+a0)(b1+b0) - z2 - z0)*B + z0
 * 要求 dst 容量 >= an + bn。
 */
#ifdef BIGNUM_SLIM
#define KARA_THRESHOLD 0xFFFFFFFFu
#else
#ifndef KARA_THRESHOLD
#define KARA_THRESHOLD 32
#endif
#endif

/* Karatsuba 递归每层的临时数组大小 */
#define SBUF 1025
#define ZBUF 2049

static int umul_school(const uint32_t *a, size_t an,
                       const uint32_t *b, size_t bn,
                       uint32_t *dst, size_t dcap, size_t *dn)
{
    size_t i, j, total;

    total = an + bn;
    if (total > dcap) {
        return BIGNUM_ERR_NOSPACE;
    }
    for (i = 0; i < total; i++) {
        dst[i] = 0;
    }
    for (i = 0; i < an; i++) {
        uint64_t carry = 0;
        for (j = 0; j < bn; j++) {
            uint64_t cur = (uint64_t)a[i] * (uint64_t)b[j]
                         + (uint64_t)dst[i + j] + carry;
            dst[i + j] = (uint32_t)(cur & 0xFFFFFFFFu);
            carry = cur >> 32;
        }
        {
            size_t k = i + bn;
            while (carry) {
                uint64_t cur = (uint64_t)dst[k] + carry;
                dst[k] = (uint32_t)(cur & 0xFFFFFFFFu);
                carry = cur >> 32;
                k++;
            }
        }
    }
    while (total > 0 && dst[total - 1] == 0) {
        total--;
    }
    *dn = total;
    return BIGNUM_OK;
}

#ifndef BIGNUM_SLIM
/* dst += src，src 放到第 off 个 limb 起。dst 容量给足。 */
static void uacc(uint32_t *dst, size_t dcap, size_t off,
                 const uint32_t *src, size_t sn)
{
    size_t i;
    uint64_t carry = 0;

    for (i = 0; i < sn && off + i < dcap; i++) {
        uint64_t cur = (uint64_t)dst[off + i] + src[i] + carry;
        dst[off + i] = (uint32_t)(cur & 0xFFFFFFFFu);
        carry = cur >> 32;
    }
    while (carry && off + i < dcap) {
        uint64_t cur = (uint64_t)dst[off + i] + carry;
        dst[off + i] = (uint32_t)(cur & 0xFFFFFFFFu);
        carry = cur >> 32;
        i++;
    }
}

/*
 * 检查 z1 = sa*sb - z0 - z2 的结果为非负。
 * 数学上 (a_hi+a_lo)(b_hi+b_lo) - a_lo*b_lo - a_hi*b_hi = a_hi*b_lo + a_lo*b_hi >= 0，
 * 恒成立。但位宽不同（an/bn 差很多）时 half 的切法会让 sa*sb 的乘积长度
 * 可能小于 z0 或 z2，从而 usub_at 借位借到数组外面去。
 * 这里用「教 z1 的长度」兜住：借位只允许在 z1n 之内。
 */
static void z1_sub(uint32_t *z1, size_t *z1n, const uint32_t *sub, size_t subn)
{
    size_t i;
    uint64_t borrow = 0;

    if (subn > *z1n) {
        for (i = *z1n; i < subn; i++) z1[i] = 0;
        *z1n = subn;
    }
    for (i = 0; i < subn; i++) {
        uint64_t x = z1[i];
        uint64_t y = (uint64_t)sub[i] + borrow;
        if (x >= y) {
            z1[i] = (uint32_t)(x - y);
            borrow = 0;
        } else {
            z1[i] = (uint32_t)(0x100000000ull + x - y);
            borrow = 1;
        }
    }
    i = subn;
    while (borrow && i < *z1n) {
        uint64_t x = z1[i];
        if (x > 0) {
            z1[i] = (uint32_t)(x - 1);
            borrow = 0;
        } else {
            z1[i] = 0xFFFFFFFFu;
            i++;
        }
    }
    while (*z1n > 0 && z1[*z1n - 1] == 0) (*z1n)--;
}

#endif /* !BIGNUM_SLIM */

#ifndef BIGNUM_SLIM
static int umul_rec(const uint32_t *a, size_t an,
                    const uint32_t *b, size_t bn,
                    uint32_t *dst, size_t dcap, size_t *dn)
{
    size_t half, an1, bn1, z0n, z2n, z1n;
    uint32_t sa[SBUF], sb[SBUF], z0[ZBUF], z2[ZBUF], z1[ZBUF];
    int rc;

    /* 小规模、或者一方太短（切了没收益）→ 学校算法 */
    if (an < KARA_THRESHOLD || bn < KARA_THRESHOLD || (an < 64 || bn < 64)) {
        return umul_school(a, an, b, bn, dst, dcap, dn);
    }

    half = (an > bn ? an : bn) / 2;
    an1 = (an > half) ? an - half : 0;   /* a 的高半段*/
    bn1 = (bn > half) ? bn - half : 0;

    /* 高半段长度；低半段长度就是 min(an, half) */
    {
        size_t alo = an < half ? an : half;
        size_t blo = bn < half ? bn : half;
        size_t salon, sblon;

        rc = uadd(a + half, an1, a, alo, sa, SBUF, &salon);
        if (rc != BIGNUM_OK) return rc;
        rc = uadd(b + half, bn1, b, blo, sb, SBUF, &sblon);
        if (rc != BIGNUM_OK) return rc;

        rc = umul_rec(a, alo, b, blo, z0, ZBUF, &z0n);
        if (rc != BIGNUM_OK) return rc;

        rc = umul_rec(a + half, an1, b + half, bn1, z2, ZBUF, &z2n);
        if (rc != BIGNUM_OK) return rc;

        rc = umul_rec(sa, salon, sb, sblon, z1, ZBUF, &z1n);
        if (rc != BIGNUM_OK) return rc;
        z1_sub(z1, &z1n, z0, z0n);
        z1_sub(z1, &z1n, z2, z2n);
    }

    /* 拼装：dst = z0 + z1*B + z2*B^2 */
    {
        size_t total = an + bn;
        size_t i;
        if (total > dcap) return BIGNUM_ERR_NOSPACE;
        if (total > ZBUF) return BIGNUM_ERR_NOSPACE;
        for (i = 0; i < total; i++) dst[i] = 0;
        uacc(dst, total, 0, z0, z0n);
        uacc(dst, total, half, z1, z1n);
        uacc(dst, total, half * 2, z2, z2n);
        while (total > 0 && dst[total - 1] == 0) total--;
        *dn = total;
    }
    return BIGNUM_OK;
}

#endif

static int umul(const uint32_t *a, size_t an,
                const uint32_t *b, size_t bn,
                uint32_t *dst, size_t dcap, size_t *dn)
{
#ifdef BIGNUM_SLIM
    return umul_school(a, an, b, bn, dst, dcap, dn);
#else
    return umul_rec(a, an, b, bn, dst, dcap, dn);
#endif
}


/* ---------- 生命周期 ---------- */

int bignum_init(bignum_t *n, uint32_t *buf, size_t cap)
{
    if (n == 0 || buf == 0) {
        return BIGNUM_ERR_NULL;
    }
    n->limbs = buf;
    n->cap = cap;
    n->len = 0;
    n->sign = 0;
    return BIGNUM_OK;
}

void bignum_zero(bignum_t *n)
{
    if (n == 0) {
        return;
    }
    n->len = 0;
    n->sign = 0;
}

int bignum_from_i64(bignum_t *n, int64_t v)
{
    int rc;
    if (n == 0) {
        return BIGNUM_ERR_NULL;
    }
    if (v == 0) {
        bignum_zero(n);
        return BIGNUM_OK;
    }
    if (v < 0) {
        /* 注意 -INT64_MIN 会溢出，先转成无符号再取负 */
        uint64_t mag = (uint64_t)(-(v + 1)) + 1;
        rc = set_u64(n, mag);
        if (rc == BIGNUM_OK) {
            n->sign = -1;
        }
        return rc;
    }
    return set_u64(n, (uint64_t)v);
}

/* ---------- 解析与格式化 ---------- */

int bignum_from_str(bignum_t *n, const char *s)
{
    int sign = 1;
    size_t i;

    if (n == 0 || s == 0) {
        return BIGNUM_ERR_NULL;
    }
    bignum_zero(n);

    if (*s == '-') {
        sign = -1;
        s++;
    } else if (*s == '+') {
        s++;
    }
    if (*s == '\0') {
        return BIGNUM_ERR_PARSE;
    }

    for (i = 0; s[i] != '\0'; i++) {
        uint32_t d;
        uint64_t carry;
        size_t j;

        if (s[i] < '0' || s[i] > '9') {
            return BIGNUM_ERR_PARSE;
        }
        d = (uint32_t)(s[i] - '0');

        carry = d;
        for (j = 0; j < n->len; j++) {
            uint64_t cur = (uint64_t)n->limbs[j] * 10ull + carry;
            n->limbs[j] = (uint32_t)(cur & 0xFFFFFFFFu);
            carry = cur >> 32;
        }
        while (carry) {
            if (n->len >= n->cap) {
                return BIGNUM_ERR_NOSPACE;
            }
            n->limbs[n->len] = (uint32_t)(carry & 0xFFFFFFFFu);
            n->len++;
            carry >>= 32;
        }
        if (n->len > 0) {
            n->sign = 1;
        }
    }
    trim(n);
    if (n->len == 0) {
        n->sign = 0;
    } else {
        n->sign = sign;
    }
    return BIGNUM_OK;
}

int bignum_to_str(const bignum_t *n, char *out, size_t outlen)
{
#ifdef BIGNUM_SLIM
    uint32_t tmp[256];
    size_t tlen;
    size_t pos = 0;
    char digits[1024];
    size_t ndig = 0;
    size_t i;
#else
    uint32_t tmp[2048];
    size_t tlen;
    size_t pos = 0;
    char digits[8192];
    size_t ndig = 0;
    size_t i;
#endif

    if (n == 0 || out == 0) {
        return BIGNUM_ERR_NULL;
    }
    if (n->len > 1800) {
        return BIGNUM_ERR_OVERFLOW;   /* 超长数：请用 bignum_to_str_buf 自己配缓冲 */
    }
    for (i = 0; i < n->len; i++) {
        tmp[i] = n->limbs[i];
    }
    tlen = n->len;

    if (tlen == 0) {
        if (outlen < 2) {
            return BIGNUM_ERR_NOSPACE;
        }
        out[0] = '0';
        out[1] = '\0';
        return 1;
    }

    while (tlen > 0) {
        uint64_t rem = 0;
        size_t j;
        for (j = tlen; j > 0; j--) {
            uint64_t cur = (rem << 32) | tmp[j - 1];
            tmp[j - 1] = (uint32_t)(cur / 10ull);
            rem = cur % 10ull;
        }
        while (tlen > 0 && tmp[tlen - 1] == 0) {
            tlen--;
        }
        if (ndig >= sizeof(digits)) {
            return BIGNUM_ERR_OVERFLOW;
        }
        digits[ndig++] = (char)('0' + (int)rem);
    }

    if (outlen < ndig + (n->sign < 0 ? 1 : 0) + 1) {
        return BIGNUM_ERR_NOSPACE;
    }
    if (n->sign < 0) {
        out[pos++] = '-';
    }
    for (i = ndig; i > 0; i--) {
        out[pos++] = digits[i - 1];
    }
    out[pos] = '\0';
    return (int)pos;
}

/* ---------- 比较 ---------- */

int bignum_cmp(const bignum_t *a, const bignum_t *b)
{
    if (a->sign != b->sign) {
        if (a->sign < b->sign) return -1;
        return 1;
    }
    if (a->sign == 0) {
        return 0;
    }
    {
        int c = ucmp(a->limbs, a->len, b->limbs, b->len);
        return (a->sign > 0) ? c : -c;
    }
}

int bignum_is_zero(const bignum_t *n) { return n->len == 0; }

int bignum_is_neg(const bignum_t *n) { return n->sign < 0; }

int bignum_is_one(const bignum_t *n)
{
    return n->sign == 1 && n->len == 1 && n->limbs[0] == 1u;
}

/* ---------- 加减 ---------- */

int bignum_add(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    uint32_t buf[512];
    size_t dn = 0;
    int rc;
    int sign;

    if (a == 0 || b == 0 || dst == 0) {
        return BIGNUM_ERR_NULL;
    }
    if (a->sign == 0) {
        return copy_into(b, dst);
    }
    if (b->sign == 0) {
        return copy_into(a, dst);
    }

    if (a->sign == b->sign) {
        rc = uadd(a->limbs, a->len, b->limbs, b->len, buf, 512, &dn);
        sign = a->sign;
    } else {
        int c = ucmp(a->limbs, a->len, b->limbs, b->len);
        if (c == 0) {
            bignum_zero(dst);
            return BIGNUM_OK;
        }
        if (c > 0) {
            rc = usub(a->limbs, a->len, b->limbs, b->len, buf, 512, &dn);
            sign = a->sign;
        } else {
            rc = usub(b->limbs, b->len, a->limbs, a->len, buf, 512, &dn);
            sign = b->sign;
        }
    }
    if (rc != BIGNUM_OK) {
        return rc;
    }
    if (dn > dst->cap) {
        return BIGNUM_ERR_NOSPACE;
    }
    {
        size_t i;
        for (i = 0; i < dn; i++) {
            dst->limbs[i] = buf[i];
        }
    }
    dst->len = dn;
    dst->sign = dn == 0 ? 0 : sign;
    trim(dst);
    return BIGNUM_OK;
}

int bignum_sub(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    bignum_t negb;
    uint32_t *p = (uint32_t *)b->limbs;   /* 只读借用，仅复制结构体 */
    negb = *b;
    negb.limbs = p;
    negb.sign = -b->sign;
    return bignum_add(a, &negb, dst);
}

/* ---------- 乘法 ---------- */

int bignum_mul(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    /* 中转区：dst 不能与 a/b 重叠，先算进自己的缓冲再拷 */
#ifdef BIGNUM_SLIM
    uint32_t buf[1024];
    const size_t bufc = 1024;
#else
    uint32_t buf[2048];
    const size_t bufc = 2048;
#endif
    size_t dn = 0;
    int rc;

    if (a == 0 || b == 0 || dst == 0) {
        return BIGNUM_ERR_NULL;
    }
    if (a->sign == 0 || b->sign == 0) {
        bignum_zero(dst);
        return BIGNUM_OK;
    }
    rc = umul(a->limbs, a->len, b->limbs, b->len, buf, bufc, &dn);
    if (rc != BIGNUM_OK) {
        return rc;
    }
    if (dn > dst->cap) {
        return BIGNUM_ERR_NOSPACE;
    }
    {
        size_t i;
        for (i = 0; i < dn; i++) {
            dst->limbs[i] = buf[i];
        }
    }
    dst->len = dn;
    dst->sign = a->sign * b->sign;
    trim(dst);
    return BIGNUM_OK;
}

/* ---------- 除法 ---------- */

#ifndef BIGNUM_SLIM
/*
 * 单 limb 除数除法：a / b，b 只有 1 个 limb。
 *
 * 这是最快的一档 —— 每一步都是一条 64/32 的硬件除法指令，
 * 不需要任何比较和试商。除法里最常见的情况（除以 10^k、2^k 这类）都在这里。
 */
static void udivmod_1(const uint32_t *a, size_t an, uint32_t d,
                      uint32_t *quo, size_t qcap, size_t *qn,
                      uint32_t *rem, size_t rcap, size_t *rn)
{
    uint64_t r = 0;
    size_t i;

    for (i = an; i > 0; i--) {
        uint64_t cur = (r << 32) | a[i - 1];
        r = cur % d;
        if (quo != 0) quo[i - 1] = (uint32_t)(cur / d);
    }
    if (qn != 0) {
        size_t n = an;
        while (n > 0 && quo[n - 1] == 0) n--;
        *qn = n;
    }
    if (rn != 0) {
        if (rcap < 1) {
            *rn = 0;
        } else {
            rem[0] = (uint32_t)r;
            *rn = r == 0 ? 0 : 1;
        }
    }
    (void)qcap;
}

#endif /* !BIGNUM_SLIM */

#ifdef BIGNUM_SLIM
/* 逐位长除：从 a 的最高位往下读，够除就减一次。慢，但栈小 */
static int udivmod_school(const uint32_t *a, size_t an,
                          const uint32_t *b, size_t bn,
                          uint32_t *quo, size_t qcap, size_t *qn,
                          uint32_t *rem, size_t rcap, size_t *rn)
{
    size_t i;
    size_t total;
    uint32_t r[256];
    size_t rlen = 0;
    size_t qcap_needed;

    if (bn == 0) {
        return BIGNUM_ERR_DIVZERO;
    }

    total = 0;
    if (an > 0) {
        uint32_t top = a[an - 1];
        size_t bits = 0;
        while (top) {
            bits++;
            top >>= 1;
        }
        total = (an - 1) * 32 + bits;
    }

    qcap_needed = (total + 31) / 32 + 1;
    if (qcap < qcap_needed) {
        return BIGNUM_ERR_NOSPACE;
    }
    for (i = 0; i < qcap_needed; i++) {
        quo[i] = 0;
    }

    if (total == 0) {
        *qn = 0;
        *rn = 0;
        return BIGNUM_OK;
    }

    for (i = total; i > 0; i--) {
        size_t bit = i - 1;
        size_t word = bit / 32;
        size_t off = bit % 32;
        uint32_t bitval = (a[word] >> off) & 1u;
        size_t j;
        uint32_t carry;

        /* 余数左移一位，最低位补上当前位。
           溢出位是「移位前 r[j] 的最高位」，不是 cur 的最高位。 */
        carry = bitval;
        for (j = 0; j < rlen; j++) {
            uint32_t next = r[j] >> 31;
            r[j] = (r[j] << 1) | carry;
            carry = next;
        }
        if (carry) {
            if (rlen >= 256) {
                return BIGNUM_ERR_OVERFLOW;
            }
            r[rlen++] = carry;
        }
        while (rlen > 0 && r[rlen - 1] == 0) {
            rlen--;
        }

        if (ucmp(r, rlen, b, bn) >= 0) {
            uint32_t tmp[256];
            size_t tmpn = 0;
            int rc = usub(r, rlen, b, bn, tmp, 256, &tmpn);
            if (rc != BIGNUM_OK) {
                return rc;
            }
            for (j = 0; j < tmpn; j++) {
                r[j] = tmp[j];
            }
            rlen = tmpn;
            quo[word] |= (1u << off);
        }
    }

    *qn = qcap_needed;
    while (*qn > 0 && quo[*qn - 1] == 0) {
        (*qn)--;
    }

    if (rcap < rlen) {
        return BIGNUM_ERR_NOSPACE;
    }
    for (i = 0; i < rlen; i++) {
        rem[i] = r[i];
    }
    *rn = rlen;
    return BIGNUM_OK;
}
#endif /* BIGNUM_SLIM */

/*
 * 无符号除法：a / b -> quo, rem。
 * 两档：
 *   1. b 只有 1 limb   → udivmod_1，一条 64/32 硬件除法搞定
 *   2. b >= 2 limb      → Knuth Algorithm D
 */
static int udivmod(const uint32_t *a, size_t an,
                   const uint32_t *b, size_t bn,
                   uint32_t *quo, size_t qcap, size_t *qn,
                   uint32_t *rem, size_t rcap, size_t *rn)
{
#ifdef BIGNUM_SLIM
    return udivmod_school(a, an, b, bn, quo, qcap, qn, rem, rcap, rn);
#else
    size_t i;
    size_t total;
    size_t qcap_needed;
    uint32_t r[1024];
    size_t rlen = 0;

    if (bn == 0) {
        return BIGNUM_ERR_DIVZERO;
    }

    /* ---- 除数只有一个 limb：直接走硬件除法 ---- */
    if (bn == 1) {
        udivmod_1(a, an, b[0], quo, qcap, qn, rem, rcap, rn);
        return BIGNUM_OK;
    }

    /* ---- Knuth D ---- */

    total = 0;
    if (an > 0) {
        uint32_t top = a[an - 1];
        size_t bits = 0;
        while (top) {
            bits++;
            top >>= 1;
        }
        total = (an - 1) * 32 + bits;
    }

    qcap_needed = (total + 31) / 32 + 1;
    if (qcap < qcap_needed) {
        return BIGNUM_ERR_NOSPACE;
    }
    for (i = 0; i < qcap_needed; i++) {
        quo[i] = 0;
    }

    if (total == 0) {
        *qn = 0;
        *rn = 0;
        return BIGNUM_OK;
    }

    /*
     * 归一化：把 b 左移 d 位让它的最高位 >= 2^31。
     * d 就是 b 最高 limb 的前导零个数。
     */
    {
        uint32_t bt = b[bn - 1];
        unsigned d = 0;
        uint32_t v[1024];   /* b << d */
        uint32_t u[1024];   /* a << d，多留一个 limb 给进位 */
        size_t un;
        size_t j;

        while (bt < 0x80000000u) { bt <<= 1; d++; }

        if (bn > 1024 || an + 1 > 1024) {
            return BIGNUM_ERR_OVERFLOW;
        }

        if (d == 0) {
            for (j = 0; j < bn; j++) v[j] = b[j];
        } else {
            uint32_t carry = 0;
            for (j = 0; j < bn; j++) {
                v[j] = (b[j] << d) | carry;
                carry = b[j] >> (32 - d);
            }
            /* carry 一定是 0（d 选的是前导零数） */
        }

        if (d == 0) {
            for (j = 0; j < an; j++) u[j] = a[j];
            u[an] = 0;
        } else {
            uint32_t carry = 0;
            for (j = 0; j < an; j++) {
                u[j] = (a[j] << d) | carry;
                carry = a[j] >> (32 - d);
            }
            u[an] = carry;
        }
        un = an + 1;

        /*
         * 主循环：商的位从 j = an-bn 往下到 0。
         *   qhat = (u[jj+bn]*2^32 + u[jj+bn-1]) / v[bn-1]
         * qhat 估大了就往回退（最多两次，Knuth 的原定理）。
         * u 长度是 an+1（a<<d 多出来的最高位），所以 jj+bn 最大到 an。
         */
        if (bn <= un && an >= bn) {
            size_t jj;
            for (jj = an - bn; ; jj--) {
                /*
                 * 分子 = u[jj+bn] * 2^32 + u[jj+bn-1]（最高两个 limb）。
                 * 除数高位 = v[bn-1]。估出来的 qhat 最多比真商大 1。
                 */
                uint64_t numerator = ((uint64_t)u[jj + bn] << 32)
                                   | (uint64_t)u[jj + bn - 1];
                uint64_t qhat = numerator / v[bn - 1];
                uint64_t rhat = numerator % v[bn - 1];

                int64_t k;

                if (qhat > 0xFFFFFFFFull) {
                    qhat = 0xFFFFFFFFull;
                    rhat = numerator - qhat * v[bn - 1];
                }

                /* 用 v 的第二高位校验 & 纠正 */
                while (qhat * (uint64_t)v[bn - 2] >
                       (rhat << 32) + u[jj + bn - 2]) {
                    qhat--;
                    rhat += v[bn - 1];
                    if (rhat >= (1ull << 32)) break;
                }

                /*
                 * u[jj..jj+bn] -= qhat * v[0..bn-1]
                 * 借位用 int64 记（p_hi 可到 2^32-1）；
                 * 统一算 t = cur - (lo + borrow)，借位 = (p>>32) - high32(t)。
                 */
                {
                    int64_t borrow = 0;
                    for (k = 0; k < (int64_t)bn; k++) {
                        uint64_t p = qhat * (uint64_t)v[k];
                        uint64_t plo = p & 0xFFFFFFFFull;
                        int64_t t = (int64_t)u[jj + k] - borrow - (int64_t)plo;
                        u[jj + k] = (uint32_t)t;
                        /* t 为负时 t>>32 是 -1（算术右移） */
                        borrow = (int64_t)(p >> 32) - (t >> 32);
                    }
                    {
                        int64_t t = (int64_t)u[jj + bn] - borrow;
                        u[jj + bn] = (uint32_t)t;
                        borrow = (t >> 32);   /* 负数就是减多了 */
                    }

                    /* 借位没还清 → 加回一份 v，qhat 减 1 */
                    if (borrow < 0) {
                        uint64_t carry = 0;
                        qhat--;
                        for (k = 0; k < (int64_t)bn; k++) {
                            uint64_t s = (uint64_t)u[jj + k] + v[k] + carry;
                            u[jj + k] = (uint32_t)s;
                            carry = s >> 32;
                        }
                        u[jj + bn] += (uint32_t)carry;
                    }
                }

                quo[jj] = (uint32_t)qhat;

                if (jj == 0) break;
            }
        }

        /* 余数 = u >> d；长度取 min(an+1, bn)（u 只有 an+1 个 limb） */
        {
            size_t rlim = (an + 1 < bn) ? an + 1 : bn;
            if (d == 0) {
                for (j = 0; j < rlim; j++) r[j] = u[j];
                rlen = rlim;
            } else {
                uint32_t carry = 0;
                for (j = rlim; j > 0; j--) {
                    uint32_t cur = u[j - 1];
                    r[j - 1] = (cur >> d) | carry;
                    carry = cur << (32 - d);
                }
                rlen = rlim;
            }
        }
        while (rlen > 0 && r[rlen - 1] == 0) rlen--;

        *qn = qcap_needed;
        while (*qn > 0 && quo[*qn - 1] == 0) (*qn)--;

        if (rcap < rlen) {
            return BIGNUM_ERR_NOSPACE;
        }
        for (i = 0; i < rlen; i++) {
            rem[i] = r[i];
        }
        *rn = rlen;
    }
    return BIGNUM_OK;
#endif /* BIGNUM_SLIM */
}

int bignum_divmod(const bignum_t *a, const bignum_t *b,
                  bignum_t *quo, bignum_t *rem)
{
    uint32_t qbuf[512];
    uint32_t rbuf[512];
    size_t qn = 0, rn = 0;
    int rc;

    if (a == 0 || b == 0) {
        return BIGNUM_ERR_NULL;
    }
    if (b->sign == 0) {
        return BIGNUM_ERR_DIVZERO;
    }
    if (a->sign == 0) {
        if (quo != 0) bignum_zero(quo);
        if (rem != 0) bignum_zero(rem);
        return BIGNUM_OK;
    }

    rc = udivmod(a->limbs, a->len, b->limbs, b->len,
                 qbuf, 512, &qn, rbuf, 512, &rn);
    if (rc != BIGNUM_OK) {
        return rc;
    }

    if (quo != 0) {
        if (qn > quo->cap) return BIGNUM_ERR_NOSPACE;
        {
            size_t i;
            for (i = 0; i < qn; i++) quo->limbs[i] = qbuf[i];
        }
        quo->len = qn;
        quo->sign = qn == 0 ? 0 : a->sign * b->sign;
        trim(quo);
    }
    if (rem != 0) {
        if (rn > rem->cap) return BIGNUM_ERR_NOSPACE;
        {
            size_t i;
            for (i = 0; i < rn; i++) rem->limbs[i] = rbuf[i];
        }
        rem->len = rn;
        rem->sign = rn == 0 ? 0 : a->sign;   /* 余数跟随被除数符号 */
        trim(rem);
    }
    return BIGNUM_OK;
}

int bignum_div(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    return bignum_divmod(a, b, dst, 0);
}

int bignum_mod(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    return bignum_divmod(a, b, 0, dst);
}

/* ---------- 幂 ---------- */

int bignum_pow(const bignum_t *a, uint32_t exp, bignum_t *dst)
{
    bignum_t base;
    bignum_t result;
    uint32_t one[1] = {1};
    uint32_t rbuf[512];
    uint32_t bbuf[256];
    int rc;
    uint32_t e = exp;

    if (a == 0 || dst == 0) {
        return BIGNUM_ERR_NULL;
    }

    rc = bignum_init(&result, rbuf, 512);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_init(&result, rbuf, 512);
    (void)one;
    result.len = 1;
    result.limbs[0] = 1;
    result.sign = 1;

    rc = bignum_init(&base, bbuf, 256);
    if (rc != BIGNUM_OK) return rc;
    rc = copy_into(a, &base);
    if (rc != BIGNUM_OK) return rc;

    while (e > 0) {
        if (e & 1u) {
            rc = bignum_mul(&result, &base, &result);
            if (rc != BIGNUM_OK) return rc;
        }
        e >>= 1;
        if (e > 0) {
            rc = bignum_mul(&base, &base, &base);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    return copy_into(&result, dst);
}

/* ---------- 移位 ---------- */

int bignum_shl(const bignum_t *a, size_t bits, bignum_t *dst)
{
    uint32_t buf[512];
    size_t wordshift = bits / 32;
    size_t bitshift = bits % 32;
    size_t n = a->len + wordshift + 2;
    size_t i;
    uint32_t carry = 0;

    if (n > 512) return BIGNUM_ERR_OVERFLOW;
    if (a->sign == 0) {
        bignum_zero(dst);
        return BIGNUM_OK;
    }
    for (i = 0; i < 512; i++) buf[i] = 0;

    for (i = 0; i < a->len; i++) {
        uint64_t cur = ((uint64_t)a->limbs[i] << bitshift) | carry;
        buf[i + wordshift] = (uint32_t)(cur & 0xFFFFFFFFu);
        carry = (uint32_t)(cur >> 32);
    }
    if (carry) {
        buf[a->len + wordshift] = carry;
    }
    if (n > dst->cap) return BIGNUM_ERR_NOSPACE;
    for (i = 0; i < n; i++) dst->limbs[i] = buf[i];
    dst->len = n;
    dst->sign = a->sign;
    trim(dst);
    return BIGNUM_OK;
}

int bignum_shr(const bignum_t *a, size_t bits, bignum_t *dst)
{
    uint32_t buf[512];
    size_t wordshift = bits / 32;
    size_t bitshift = bits % 32;
    size_t i;
    size_t n;

    if (a->sign == 0) {
        bignum_zero(dst);
        return BIGNUM_OK;
    }
    if (wordshift >= a->len) {
        bignum_zero(dst);
        return BIGNUM_OK;
    }
    n = a->len - wordshift;
    if (n > 512) return BIGNUM_ERR_OVERFLOW;
    if (n > dst->cap) return BIGNUM_ERR_NOSPACE;

    for (i = 0; i < n; i++) {
        uint32_t lo = a->limbs[i + wordshift];
        uint32_t hi = (i + wordshift + 1 < a->len) ? a->limbs[i + wordshift + 1] : 0;
        buf[i] = (lo >> bitshift) | (bitshift ? (hi << (32 - bitshift)) : 0);
    }
    for (i = 0; i < n; i++) dst->limbs[i] = buf[i];
    dst->len = n;
    dst->sign = a->sign;
    trim(dst);
    return BIGNUM_OK;
}

/* ---------- 符号 ---------- */

int bignum_abs(const bignum_t *a, bignum_t *dst)
{
    int rc = copy_into(a, dst);
    if (rc == BIGNUM_OK && dst->len > 0) {
        dst->sign = 1;
    }
    return rc;
}

int bignum_neg(const bignum_t *a, bignum_t *dst)
{
    int rc = copy_into(a, dst);
    if (rc == BIGNUM_OK && dst->len > 0) {
        dst->sign = -dst->sign;
    }
    return rc;
}

/* ---------- 数论 ---------- */

int bignum_gcd(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    bignum_t x, y, r;
    uint32_t xb[512], yb[512], rb[512];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;

    bignum_init(&x, xb, 512);
    bignum_init(&y, yb, 512);
    bignum_init(&r, rb, 512);
    rc = bignum_abs(a, &x);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_abs(b, &y);
    if (rc != BIGNUM_OK) return rc;

    while (!bignum_is_zero(&y)) {
        rc = bignum_divmod(&x, &y, 0, &r);
        if (rc != BIGNUM_OK) return rc;
        /* 交换缓冲区而不是结构体赋值（赋值会让三者共用同一块 buf） */
        { bignum_t tmp = x; x = y; y = r; r = tmp; }
    }
    return copy_into(&x, dst);
}

int bignum_lcm(const bignum_t *a, const bignum_t *b, bignum_t *dst)
{
    bignum_t g, q, t;
    uint32_t gb[512], qb[512], tb[512];
    int rc;

    if (a == 0 || b == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_zero(a) || bignum_is_zero(b)) {
        bignum_zero(dst);
        return BIGNUM_OK;
    }
    bignum_init(&g, gb, 512);
    bignum_init(&q, qb, 512);
    bignum_init(&t, tb, 512);
    rc = bignum_gcd(a, b, &g);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_div(a, &g, &q);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_mul(&q, b, &t);
    if (rc != BIGNUM_OK) return rc;
    return bignum_abs(&t, dst);
}

/* ---------- 同余（模运算） ---------- */

/*
 * mod_pos = 余数永远落在 [0, |m|)。
 * 走 bignum_mod 拿到 C 语义的余数（可能为负），负的就加上 |m|。
 */
int bignum_mod_pos(const bignum_t *a, const bignum_t *m, bignum_t *dst)
{
    bignum_t r, am;
    uint32_t rb[512], mb[512];
    int rc;

    if (a == 0 || m == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_zero(m)) return BIGNUM_ERR_DIVZERO;

    bignum_init(&r, rb, 512);
    bignum_init(&am, mb, 512);
    rc = bignum_mod(a, m, &r);
    if (rc != BIGNUM_OK) return rc;

    if (!bignum_is_neg(&r)) {
        return copy_into(&r, dst);
    }

    /* 把负余数抬回正区间：r += |m| */
    rc = bignum_abs(m, &am);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_add(&r, &am, &r);
    if (rc != BIGNUM_OK) return rc;
    return copy_into(&r, dst);
}

int bignum_addmod(const bignum_t *a, const bignum_t *b,
                  const bignum_t *m, bignum_t *dst)
{
    bignum_t t;
    uint32_t tb[512];
    int rc;

    if (a == 0 || b == 0 || m == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_zero(m)) return BIGNUM_ERR_DIVZERO;

    /* 先各自归约，再加 —— 否则 a+b 可能撑爆中转区 */
    bignum_init(&t, tb, 512);
    rc = bignum_mod_pos(a, m, &t);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_mod_pos(b, m, dst);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_add(&t, dst, &t);
    if (rc != BIGNUM_OK) return rc;
    return bignum_mod_pos(&t, m, dst);
}

int bignum_submod(const bignum_t *a, const bignum_t *b,
                  const bignum_t *m, bignum_t *dst)
{
    bignum_t t;
    uint32_t tb[512];
    int rc;

    if (a == 0 || b == 0 || m == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_zero(m)) return BIGNUM_ERR_DIVZERO;

    bignum_init(&t, tb, 512);
    rc = bignum_mod_pos(a, m, &t);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_mod_pos(b, m, dst);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_sub(&t, dst, &t);
    if (rc != BIGNUM_OK) return rc;
    return bignum_mod_pos(&t, m, dst);
}

int bignum_mulmod(const bignum_t *a, const bignum_t *b,
                  const bignum_t *m, bignum_t *dst)
{
    bignum_t t;
    uint32_t tb[512];
    int rc;

    if (a == 0 || b == 0 || m == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_zero(m)) return BIGNUM_ERR_DIVZERO;

    /* 先归约再相乘：a*b 的宽度压到 2*max(a,m) 位，够不着中转区上限 */
    bignum_init(&t, tb, 512);
    rc = bignum_mod_pos(a, m, &t);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_mod_pos(b, m, dst);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_mul(&t, dst, &t);
    if (rc != BIGNUM_OK) return rc;
    return bignum_mod_pos(&t, m, dst);
}

int bignum_powmod(const bignum_t *a, const bignum_t *exp,
                  const bignum_t *m, bignum_t *dst)
{
    bignum_t base, result, e;
    uint32_t bb[512], rb[512], eb[512];
    size_t nbits, i;
    int rc;

    if (a == 0 || exp == 0 || m == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_zero(m)) return BIGNUM_ERR_DIVZERO;
    if (bignum_is_neg(exp)) return BIGNUM_ERR_PARSE;

    bignum_init(&base, bb, 512);
    bignum_init(&result, rb, 512);
    bignum_init(&e, eb, 512);
    rc = copy_into(exp, &e);
    if (rc != BIGNUM_OK) return rc;

    rc = bignum_mod_pos(a, m, &base);
    if (rc != BIGNUM_OK) return rc;

    /* result = 1 mod m（m==1 时结果是 0，所以也得取模） */
    {
        int rc1 = bignum_from_i64(&result, 1);
        if (rc1 != BIGNUM_OK) return rc1;
        rc = bignum_mod_pos(&result, m, &result);
        if (rc != BIGNUM_OK) return rc;
    }

    /*
     * 二进制幂：从低位往上扫 exp，遇到 1 就把 result 乘上 base。
     * 每一步都取模，所以中间量永远不超过 2*m 的宽度。
     */
    nbits = bignum_bitlen(&e);
    for (i = 0; i < nbits; i++) {
        if (bignum_getbit(&e, i)) {
            rc = bignum_mulmod(&result, &base, m, &result);
            if (rc != BIGNUM_OK) return rc;
        }
        if (i + 1 < nbits) {   /* 最后一位不用再平方 */
            rc = bignum_mulmod(&base, &base, m, &base);
            if (rc != BIGNUM_OK) return rc;
        }
    }
    return copy_into(&result, dst);
}

/* ---------- 进制转换 ---------- */

/* 数字字符 -> 值；非法返回 -1 */
static int digit_val(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return -1;
}

/* 值 -> 字符（大写） */
static char val_digit(int v)
{
    return v < 10 ? (char)('0' + v) : (char)('A' + v - 10);
}

int bignum_from_base(bignum_t *n, const char *s, int base)
{
    int sign = 1;
    size_t i;
    int rc;

    if (n == 0 || s == 0) return BIGNUM_ERR_NULL;
    if (base < 2 || base > 36) return BIGNUM_ERR_PARSE;

    bignum_zero(n);
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
    if (*s == '+' || *s == '-') {
        if (*s == '-') sign = -1;
        s++;
    }
    if (*s == '\0') return BIGNUM_ERR_PARSE;

    for (i = 0; s[i] != '\0'; i++) {
        int d = digit_val((unsigned char)s[i]);
        uint64_t carry;
        size_t j;

        if (d < 0 || d >= base) return BIGNUM_ERR_PARSE;

        carry = (uint64_t)d;
        for (j = 0; j < n->len; j++) {
            uint64_t cur = (uint64_t)n->limbs[j] * (uint64_t)base + carry;
            n->limbs[j] = (uint32_t)(cur & 0xFFFFFFFFu);
            carry = cur >> 32;
        }
        while (carry) {
            if (n->len >= n->cap) return BIGNUM_ERR_NOSPACE;
            n->limbs[n->len] = (uint32_t)(carry & 0xFFFFFFFFu);
            n->len++;
            carry >>= 32;
        }
        if (n->len > 0) n->sign = 1;
    }
    trim(n);
    if (n->len == 0) {
        n->sign = 0;
    } else {
        n->sign = sign;
    }
    rc = BIGNUM_OK;
    return rc;
}

int bignum_to_base(const bignum_t *n, int base, char *out, size_t outlen)
{
    uint32_t tmp[512];
    size_t tlen, pos = 0, ndig = 0;
    char digits[4096];
    size_t i, need;
    int neg;

    if (n == 0 || out == 0) return BIGNUM_ERR_NULL;
    if (base < 2 || base > 36) return BIGNUM_ERR_PARSE;
    if (n->len > 512) return BIGNUM_ERR_OVERFLOW;
    if (outlen == 0) return BIGNUM_ERR_NOSPACE;

    for (i = 0; i < n->len; i++) tmp[i] = n->limbs[i];
    tlen = n->len;
    neg = (n->sign < 0 && n->len > 0);

    if (tlen == 0) {
        if (outlen < 2) return BIGNUM_ERR_NOSPACE;
        out[0] = '0';
        out[1] = '\0';
        return 1;
    }

    while (tlen > 0) {
        uint64_t rem = 0;
        size_t k;
        for (k = tlen; k-- > 0; ) {
            uint64_t cur = (rem << 32) | tmp[k];
            tmp[k] = (uint32_t)(cur / (uint64_t)base);
            rem = cur % (uint64_t)base;
        }
        if (ndig >= sizeof(digits)) return BIGNUM_ERR_OVERFLOW;
        digits[ndig++] = val_digit((int)rem);
        while (tlen > 0 && tmp[tlen - 1] == 0) tlen--;
    }

    need = ndig + (size_t)neg;
    if (need + 1 > outlen) return BIGNUM_ERR_NOSPACE;

    if (neg) out[pos++] = '-';
    for (i = ndig; i-- > 0; ) out[pos++] = digits[i];
    out[pos] = '\0';
    return (int)pos;
}

/* ---------- 素数与分解 ---------- */

/* 给一个数加上一个小整数（Pollard rho 里 x*x + c） */
static int add_small_to_bignum(bignum_t *n, uint32_t d)
{
    bignum_t t;
    uint32_t tb[4] = {0};
    int rc;

    bignum_init(&t, tb, 4);
    rc = set_u64(&t, (uint64_t)d);
    if (rc != BIGNUM_OK) return rc;
    return bignum_add(n, &t, n);
}

/*
 * 整数平方根 floor(sqrt(n))。
 *
 * 用 Newton 法：从 x = 2^(bitlen/2 + 1) 起（肯定 >= sqrt(n)），
 * 迭代 x = (x + n/x) / 2 直到不再变小。
 * 每步都是整数除法，所以只要收敛就一定是 floor。
 */
int bignum_sqrt(const bignum_t *n, bignum_t *dst)
{
    bignum_t x, y;
    uint32_t xb[512], yb[512];
    size_t bits;
    int rc;

    if (n == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_neg(n)) return BIGNUM_ERR_PARSE;

    if (bignum_is_zero(n)) {
        bignum_zero(dst);
        return BIGNUM_OK;
    }

    bignum_init(&x, xb, 512);
    bignum_init(&y, yb, 512);

    bits = bignum_bitlen(n);
    bits = bits / 2 + 1;
    rc = set_u64(&x, 1);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_shl(&x, bits, &x);
    if (rc != BIGNUM_OK) return rc;

    for (;;) {
        rc = bignum_div(n, &x, &y);
        if (rc != BIGNUM_OK) return rc;
        rc = bignum_add(&x, &y, &y);
        if (rc != BIGNUM_OK) return rc;
        rc = bignum_shr(&y, 1, &y);
        if (rc != BIGNUM_OK) return rc;
        if (bignum_cmp(&y, &x) >= 0) break;   /* 收敛了 */
        rc = copy_into(&y, &x);
        if (rc != BIGNUM_OK) return rc;
    }
    return copy_into(&x, dst);
}

/* 小素数表（试除用） */
static const uint32_t small_primes[] = {
    2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61,
    67, 71, 73, 79, 83, 89, 97, 101, 103, 107, 109, 113, 127, 131, 137,
    139, 149, 151, 157, 163, 167, 173, 179, 181, 191, 193, 197, 199
};

/* Miller-Rabin 的基（rounds<=0 时用这么多，前 12 个） */
static const uint32_t mr_bases[] = {
    2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37
};

/*
 * Miller-Rabin 单轮：判断 a 是否给出「n 是合数」的证据。
 * 返回 1 = 通过（可能是素数），0 = 反证了合数。
 */
static int mr_witness(const bignum_t *n, const bignum_t *n_minus_1,
                      const bignum_t *d, size_t s, uint32_t a)
{
    bignum_t x, tmp;
    uint32_t xb[512], tb[512];
    size_t r;
    int rc;

    bignum_init(&x, xb, 512);
    bignum_init(&tmp, tb, 512);

    rc = set_u64(&tmp, a);
    if (rc != BIGNUM_OK) return 1;
    rc = bignum_powmod(&tmp, d, n, &x);
    if (rc != BIGNUM_OK) return 1;

    if (bignum_is_one(&x) || bignum_cmp(&x, n_minus_1) == 0) return 1;

    for (r = 1; r < s; r++) {
        rc = bignum_mulmod(&x, &x, n, &x);
        if (rc != BIGNUM_OK) return 1;
        if (bignum_cmp(&x, n_minus_1) == 0) return 1;
        if (bignum_is_one(&x)) return 0;   /* 出现 1 但没到 n-1 → 合数 */
    }
    return 0;
}

int bignum_is_prime(const bignum_t *n, int rounds)
{
    bignum_t nm1, d;
    uint32_t b1[512], b2[512];
    size_t i, s = 0;
    int rc;

    if (n == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_neg(n)) return BIGNUM_ERR_PARSE;
    if (bignum_is_zero(n)) return 0;

    bignum_init(&nm1, b1, 512);
    bignum_init(&d, b2, 512);

    /* 特判 0/1 和 2/3 */
    {
        bignum_t small;
        uint32_t sb[4] = {0};
        bignum_init(&small, sb, 4);
        bignum_from_i64(&small, 2);
        if (bignum_cmp(n, &small) == 0) return 1;
        if (bignum_cmp(n, &small) < 0) return 0;      /* 0 或 1 */
        bignum_from_i64(&small, 3);
        if (bignum_cmp(n, &small) == 0) return 1;
    }

    for (i = 0; i < sizeof(small_primes) / sizeof(small_primes[0]); i++) {
        bignum_t p, rem;
        uint32_t pb[4] = {0}, rb[4] = {0};
        bignum_init(&p, pb, 4);
        bignum_init(&rem, rb, 4);
        set_u64(&p, small_primes[i]);
        rc = bignum_mod(n, &p, &rem);
        if (rc != BIGNUM_OK) return rc;
        if (bignum_is_zero(&rem)) {
            /* 只有它本身就是那个素数时才返回 1 */
            return bignum_cmp(n, &p) == 0 ? 1 : 0;
        }
    }

    rc = bignum_from_i64(&nm1, 1);
    if (rc != BIGNUM_OK) return rc;
    rc = bignum_sub(n, &nm1, &nm1);
    if (rc != BIGNUM_OK) return rc;
    rc = copy_into(&nm1, &d);
    if (rc != BIGNUM_OK) return rc;

    while (bignum_getbit(&d, 0) == 0) {
        rc = bignum_shr(&d, 1, &d);
        if (rc != BIGNUM_OK) return rc;
        s++;
    }

    if (rounds <= 0) rounds = (int)(sizeof(mr_bases) / sizeof(mr_bases[0]));

    for (i = 0; i < (size_t)rounds; i++) {
        uint32_t a = mr_bases[i % (sizeof(mr_bases) / sizeof(mr_bases[0]))];
        if (!mr_witness(n, &nm1, &d, s, a)) return 0;
    }
    return 1;
}

int bignum_factor(const bignum_t *n, bignum_t *dst)
{
    bignum_t p, rem, x, y, g, t, two;
    uint32_t pb[4] = {0}, rb[512], xb[512], yb[512], gb[512], tb[512], twob[4] = {0};
    size_t i;
    int rc;
    int round;

    if (n == 0 || dst == 0) return BIGNUM_ERR_NULL;
    if (bignum_is_neg(n)) return BIGNUM_ERR_PARSE;
    if (bignum_is_zero(n) || bignum_is_one(n)) return BIGNUM_ERR_PARSE;

    bignum_init(&p, pb, 4);
    bignum_init(&rem, rb, 512);
    bignum_init(&x, xb, 512);
    bignum_init(&y, yb, 512);
    bignum_init(&g, gb, 512);
    bignum_init(&t, tb, 512);
    bignum_init(&two, twob, 4);
    bignum_from_i64(&two, 2);

    /* 小素数试除：大部分合数在这里就抓到了 */
    for (i = 0; i < sizeof(small_primes) / sizeof(small_primes[0]); i++) {
        set_u64(&p, small_primes[i]);
        rc = bignum_mod(n, &p, &rem);
        if (rc != BIGNUM_OK) return rc;
        if (bignum_is_zero(&rem) && bignum_cmp(n, &p) != 0) {
            return copy_into(&p, dst);
        }
    }

    /* Pollard rho：x_{k+1} = x_k^2 + c (mod n)，求 gcd(|x - y|, n) */
    for (round = 1; round <= 3; round++) {
        rc = set_u64(&x, 2);
        if (rc != BIGNUM_OK) return rc;
        rc = copy_into(&x, &y);
        if (rc != BIGNUM_OK) return rc;

        for (;;) {
            /* x = (x*x + round) mod n */
            rc = bignum_mulmod(&x, &x, n, &x);
            if (rc != BIGNUM_OK) return rc;
            rc = add_small_to_bignum(&x, (uint32_t)round);
            if (rc != BIGNUM_OK) return rc;
            rc = bignum_mod_pos(&x, n, &x);
            if (rc != BIGNUM_OK) return rc;

            /* y 走两步 */
            rc = bignum_mulmod(&y, &y, n, &y);
            if (rc != BIGNUM_OK) return rc;
            rc = add_small_to_bignum(&y, (uint32_t)round);
            if (rc != BIGNUM_OK) return rc;
            rc = bignum_mod_pos(&y, n, &y);
            if (rc != BIGNUM_OK) return rc;
            rc = bignum_mulmod(&y, &y, n, &y);
            if (rc != BIGNUM_OK) return rc;
            rc = add_small_to_bignum(&y, (uint32_t)round);
            if (rc != BIGNUM_OK) return rc;
            rc = bignum_mod_pos(&y, n, &y);
            if (rc != BIGNUM_OK) return rc;

            /* g = gcd(|x - y|, n) */
            rc = bignum_sub(&x, &y, &t);
            if (rc != BIGNUM_OK) return rc;
            rc = bignum_abs(&t, &t);
            if (rc != BIGNUM_OK) return rc;
            if (bignum_is_zero(&t)) break;    /* 转圈了，换 c（下一轮） */
            rc = bignum_gcd(&t, n, &g);
            if (rc != BIGNUM_OK) return rc;
            if (!bignum_is_one(&g)) {
                if (bignum_cmp(&g, n) != 0) return copy_into(&g, dst);
                break;                        /* g == n，换 c */
            }
        }
    }
    return BIGNUM_ERR_PARSE;   /* 三轮都没找到，基本可以认为 n 是素数 */
}

/* ---------- 位操作 ---------- */

size_t bignum_bitlen(const bignum_t *n)
{
    uint32_t top;
    size_t bits = 0;

    if (n->len == 0) return 0;
    top = n->limbs[n->len - 1];
    while (top) {
        bits++;
        top >>= 1;
    }
    return (n->len - 1) * 32 + bits;
}

int bignum_getbit(const bignum_t *n, size_t idx)
{
    size_t word = idx / 32;
    size_t off = idx % 32;
    if (word >= n->len) return 0;
    return (int)((n->limbs[word] >> off) & 1u);
}
