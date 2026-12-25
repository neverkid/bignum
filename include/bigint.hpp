/*
 * bigint.hpp - 面向对象的任意精度整数（经典 C++ 用法）
 *
 * 给不接受「缓冲区自己给」那一套的人用的糖。
 * 底下仍然是 bignum.c，没有任何一份算法被复制。
 *
 * 只依赖 C++11，不碰 STL 容器（除了你传进来的 std::string）。
 *
 * 作者：Gitry_sort
 * 许可：MIT
 */
#ifndef BIGINT_HPP
#define BIGINT_HPP

/*
 * 这一层是 C++ 的糖：std::string 进出、new[] 自己管缓冲。
 * 所以它跟三个承诺宏是互斥的——开了任意一个就拒绝编译，
 * 而不是让你以为「用了 -DBIGNUM_NO_ALLOC 就零分配」，
 * 结果半路还是 new 了一块。
 */
#if defined(BIGNUM_NO_ALLOC) || defined(BIGNUM_NO_EXCEPTIONS) || defined(BIGNUM_NO_STL)
#  error "bigint.hpp 需要堆/异常/STL（std::string、new[]）。要用承诺宏请走 C 接口 bignum.h + bignum_embedded.h。"
#endif

#include "bignum.h"

#include <string>
#include <ostream>
#include <cstddef>

namespace bignum {

/*
 * BigInt —— 值语义，会自己管内存。
 *
 * 为什么不用 vector：这个类要能在 -fno-exceptions 下编译，
 * vector 在抛异常路径上会炸。所以裸指针 + new[]，失败就 abort 以外
 * 的路径——这里选择「不检查 new 的返回值」，因为这是 C++ 侧
 * 给 PC 玩家的糖，不是嵌入式那档。
 */
class BigInt {
public:
    static const size_t kDefaultCap = 64;   /* 64 limb = 2048 位 */

    BigInt() : buf_(0), cap_(0) { init(kDefaultCap); }

    BigInt(long long v) : buf_(0), cap_(0) {   /* NOLINT */
        init(kDefaultCap);
        bignum_from_i64(&n_, v);
    }

    /* 没有这个重载的话，BigInt(0) 会跟 BigInt(const char*) 撞 —— 0 是空指针常量 */
    BigInt(int v) : buf_(0), cap_(0) {
        init(kDefaultCap);
        bignum_from_i64(&n_, v);
    }

    BigInt(const char *s) : buf_(0), cap_(0) {
        init(kDefaultCap);
        bignum_from_str(&n_, s);
    }

    BigInt(const std::string &s) : buf_(0), cap_(0) {
        init(kDefaultCap);
        bignum_from_str(&n_, s.c_str());
    }

    BigInt(const BigInt &o) : buf_(0), cap_(0) {
        init(o.cap_);
        copy_from(o);
    }

    BigInt &operator=(const BigInt &o) {
        if (this != &o) {
            ensure(o.cap_);
            copy_from(o);
        }
        return *this;
    }

    ~BigInt() { delete[] buf_; }

    /* ---------- 转字符串 ---------- */

    std::string str() const {
        /* 每 limb 最多 10 位十进制（log10(2^32) ≈ 9.63），保守按 11 */
        size_t need = n_.len * 11 + 3;
        std::string out(need, '\0');
        int r = bignum_to_str(&n_, &out[0], out.size());
        if (r < 0) return std::string("<error>");
        out.resize(static_cast<size_t>(r));
        return out;
    }

    /* ---------- 算术 ---------- */

    BigInt operator+(const BigInt &o) const { return binop(bignum_add, o); }
    BigInt operator-(const BigInt &o) const { return binop(bignum_sub, o); }
    BigInt operator*(const BigInt &o) const { return binop(bignum_mul, o); }
    BigInt operator/(const BigInt &o) const { return binop(bignum_div, o); }
    BigInt operator%(const BigInt &o) const { return binop(bignum_mod, o); }

    BigInt operator-() const {
        BigInt r = with_cap(cap_);
        bignum_neg(&n_, &r.n_);
        return r;
    }

    BigInt &operator+=(const BigInt &o) { return *this = *this + o; }
    BigInt &operator-=(const BigInt &o) { return *this = *this - o; }
    BigInt &operator*=(const BigInt &o) { return *this = *this * o; }
    BigInt &operator/=(const BigInt &o) { return *this = *this / o; }

    /* ---------- 比较 ---------- */

    int cmp(const BigInt &o) const { return bignum_cmp(&n_, &o.n_); }

    bool operator==(const BigInt &o) const { return cmp(o) == 0; }
    bool operator!=(const BigInt &o) const { return cmp(o) != 0; }
    bool operator<(const BigInt &o) const  { return cmp(o) < 0; }
    bool operator<=(const BigInt &o) const { return cmp(o) <= 0; }
    bool operator>(const BigInt &o) const  { return cmp(o) > 0; }
    bool operator>=(const BigInt &o) const { return cmp(o) >= 0; }

    /* ---------- 别的 ---------- */

    BigInt abs() const {
        BigInt r = with_cap(cap_);
        bignum_abs(&n_, &r.n_);
        return r;
    }

    bool is_zero() const { return bignum_is_zero(&n_) != 0; }
    bool is_neg() const { return bignum_is_neg(&n_) != 0; }

    BigInt pow(unsigned e) const {
        BigInt r = with_cap(cap_);
        bignum_pow(&n_, e, &r.n_);
        return r;
    }

    BigInt gcd(const BigInt &o) const {
        BigInt r = with_cap(cap_);
        bignum_gcd(&n_, &o.n_, &r.n_);
        return r;
    }

    /* 同余 —— 注意 % 是 C 语义（余数跟被除数符号），这里是「数学 mod」 */
    BigInt mod_pos(const BigInt &m) const {
        BigInt r = with_cap(m.cap_);
        bignum_mod_pos(&n_, &m.n_, &r.n_);
        return r;
    }

    BigInt addmod(const BigInt &o, const BigInt &m) const {
        BigInt r = with_cap(m.cap_);
        bignum_addmod(&n_, &o.n_, &m.n_, &r.n_);
        return r;
    }

    BigInt submod(const BigInt &o, const BigInt &m) const {
        BigInt r = with_cap(m.cap_);
        bignum_submod(&n_, &o.n_, &m.n_, &r.n_);
        return r;
    }

    BigInt mulmod(const BigInt &o, const BigInt &m) const {
        BigInt r = with_cap(m.cap_);
        bignum_mulmod(&n_, &o.n_, &m.n_, &r.n_);
        return r;
    }

    /* (*this ^ e) mod m —— e 也是 BigInt（RSA 指数动辄上千位） */
    BigInt powmod(const BigInt &e, const BigInt &m) const {
        BigInt r = with_cap(m.cap_);
        bignum_powmod(&n_, &e.n_, &m.n_, &r.n_);
        return r;
    }

    size_t bitlen() const { return bignum_bitlen(&n_); }

    /* ---------- 进制转换 ---------- */

    /* 从 base 进制的字符串建（2~36） */
    static BigInt from_base(const char *s, int base) {
        BigInt r;
        bignum_from_base(&r.n_, s, base);
        return r;
    }

    /* 转成 base 进制的字符串（2~36），大写字母 */
    std::string to_base(int base) const {
        char buf[4096];
        int r = bignum_to_base(&n_, base, buf, sizeof buf);
        if (r < 0) return std::string("<error>");
        return std::string(buf);
    }

    /* ---------- 素数与分解 ---------- */

    /* 整数平方根 floor(sqrt(*this)) */
    BigInt sqrt() const {
        BigInt r = with_cap(cap_);
        bignum_sqrt(&n_, &r.n_);
        return r;
    }

    /* Miller-Rabin，返回 1 = 素数 / 0 = 合数 */
    bool is_prime() const { return bignum_is_prime(&n_, 0) == 1; }

    /* 找一个非平凡因子；n 是素数时返回 0 */
    bool factor(BigInt &out) const {
        out = with_cap(cap_);
        return bignum_factor(&n_, &out.n_) == BIGNUM_OK;
    }

    /* 拿到裸的 bignum_t，给需要直接调 C 接口的人 */
    const bignum_t *raw() const { return &n_; }

private:
    /* 私有构造走静态工厂，避免 size_t / long long 重载歧义 */
    BigInt(size_t cap, int /*tag*/) : buf_(0), cap_(0) { init(cap); }
    static BigInt with_cap(size_t cap) { return BigInt(cap, 0); }

    typedef int (*BinFn)(const bignum_t *, const bignum_t *, bignum_t *);

    BigInt binop(BinFn f, const BigInt &o) const {
        BigInt r = with_cap(cap_ > o.cap_ ? cap_ : o.cap_);
        f(&n_, &o.n_, &r.n_);
        return r;
    }

    void init(size_t cap) {
        buf_ = new uint32_t[cap];
        cap_ = cap;
        bignum_init(&n_, buf_, cap_);
    }

    /* 保证容量够用；结果对象自己的值会被重写，所以调用方负责 copy_from */
    void ensure(size_t cap) {
        if (cap <= cap_) return;
        delete[] buf_;
        init(cap);
    }

    void copy_from(const BigInt &o) {
        size_t k = o.n_.len < n_.cap ? o.n_.len : n_.cap;
        for (size_t i = 0; i < k; ++i) n_.limbs[i] = o.n_.limbs[i];
        n_.len = k;
        n_.sign = o.n_.sign;
    }

    uint32_t *buf_;
    size_t    cap_;
    bignum_t  n_;
};

inline std::ostream &operator<<(std::ostream &os, const BigInt &v) {
    return os << v.str();
}

}  /* namespace bignum */

#endif /* BIGINT_HPP */
