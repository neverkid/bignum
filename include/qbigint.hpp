/*
 * qbigint.hpp - Qt 适配层（Qt5 / Qt6 通用）
 *
 * 给用 Qt 的人用的糖：进出都是 QString，不用操心缓冲区。
 *
 * 只依赖 QtCore。不依赖 QtTest、不依赖 QWidget。
 * 底下仍然是 bignum.c，算法一份没复制。
 *
 * 作者：Gitry_sort
 * 许可：MIT
 */
#ifndef QBIGINT_HPP
#define QBIGINT_HPP

/*
 * 这一层用 QString 进出、new[] 管缓冲，所以跟 BIGNUM_NO_ALLOC 互斥。
 * 它本身不碰 STL、也不抛 C++ 异常（QString 的接口就是返回值型），
 * 但底层会有堆分配，所以 NO_ALLOC 一定不能同时开。
 */
#if defined(BIGNUM_NO_ALLOC)
#  error "qbigint.hpp 用 QString + new[]，会分配堆。要用 BIGNUM_NO_ALLOC 请走 C 接口 bignum.h + bignum_embedded.h。"
#endif

#include "bignum.h"

#include <QString>
#include <QByteArray>

/*
 * 为什么不是 QObject 子类：
 *   这个东西是值类型，不是对象树的一员。有人想把它塞进 QVariant，
 *   那还要注册 metatype —— 那是调用方的事，库不替你做决定。
 *
 * 为什么用 QByteArray 兜中转：
 *   bignum_to_str 要一块连续裸缓冲。QString 的 UTF-16 不能直接传给
 *   C 的 char*，绕一趟 UTF-8 最省事，也避免编码问题。
 */
class QBigInt {
public:
    QBigInt() : m_buf(0), m_cap(0) { init(kDefaultCap); }

    QBigInt(int v) : m_buf(0), m_cap(0) {
        init(kDefaultCap);
        bignum_from_i64(&m_n, v);
    }

    QBigInt(qlonglong v) : m_buf(0), m_cap(0) {
        init(kDefaultCap);
        bignum_from_i64(&m_n, v);
    }

    explicit QBigInt(const QString &s) : m_buf(0), m_cap(0) {
        init(kDefaultCap);
        QByteArray u = s.trimmed().toUtf8();
        if (bignum_from_str(&m_n, u.constData()) != BIGNUM_OK) {
            bignum_zero(&m_n);
        }
    }

    QBigInt(const QBigInt &o) : m_buf(0), m_cap(0) {
        init(o.m_cap);
        copyFrom(o);
    }

    QBigInt &operator=(const QBigInt &o) {
        if (this != &o) {
            ensure(o.m_cap);
            copyFrom(o);
        }
        return *this;
    }

    ~QBigInt() { delete[] m_buf; }

    /* ---------- 进出 Qt 世界 ---------- */

    QString toString() const {
        /* log10(2^32) ≈ 9.63，按 11 位留余量 */
        size_t need = m_n.len * 11 + 4;
        QByteArray buf(static_cast<int>(need), '\0');
        int r = bignum_to_str(&m_n, buf.data(), static_cast<size_t>(buf.size()));
        if (r < 0) return QString();
        buf.resize(r);
        return QString::fromUtf8(buf);
    }

    static QBigInt fromString(const QString &s) { return QBigInt(s); }

    /* ---------- 算术 ---------- */

    QBigInt operator+(const QBigInt &o) const { return binop(bignum_add, o); }
    QBigInt operator-(const QBigInt &o) const { return binop(bignum_sub, o); }
    QBigInt operator*(const QBigInt &o) const { return binop(bignum_mul, o); }
    QBigInt operator/(const QBigInt &o) const { return binop(bignum_div, o); }
    QBigInt operator%(const QBigInt &o) const { return binop(bignum_mod, o); }

    QBigInt operator-() const {
        QBigInt r = withCap(m_cap);
        bignum_neg(&m_n, &r.m_n);
        return r;
    }

    QBigInt &operator+=(const QBigInt &o) { return *this = *this + o; }
    QBigInt &operator-=(const QBigInt &o) { return *this = *this - o; }
    QBigInt &operator*=(const QBigInt &o) { return *this = *this * o; }

    /* ---------- 比较 ---------- */

    int cmp(const QBigInt &o) const { return bignum_cmp(&m_n, &o.m_n); }

    bool operator==(const QBigInt &o) const { return cmp(o) == 0; }
    bool operator!=(const QBigInt &o) const { return cmp(o) != 0; }
    bool operator<(const QBigInt &o) const  { return cmp(o) < 0; }
    bool operator>(const QBigInt &o) const  { return cmp(o) > 0; }

    /* ---------- 别的 ---------- */

    bool isZero() const { return bignum_is_zero(&m_n) != 0; }
    QBigInt abs() const {
        QBigInt r = withCap(m_cap);
        bignum_abs(&m_n, &r.m_n);
        return r;
    }

    QBigInt pow(uint e) const {
        QBigInt r = withCap(m_cap);
        bignum_pow(&m_n, e, &r.m_n);
        return r;
    }

    /* 同余 —— `%` 是 C 语义（余数跟被除数符号），这里是「数学 mod」 */
    QBigInt modPos(const QBigInt &m) const {
        QBigInt r = withCap(m.m_cap);
        bignum_mod_pos(&m_n, &m.m_n, &r.m_n);
        return r;
    }

    QBigInt addMod(const QBigInt &o, const QBigInt &m) const {
        QBigInt r = withCap(m.m_cap);
        bignum_addmod(&m_n, &o.m_n, &m.m_n, &r.m_n);
        return r;
    }

    QBigInt subMod(const QBigInt &o, const QBigInt &m) const {
        QBigInt r = withCap(m.m_cap);
        bignum_submod(&m_n, &o.m_n, &m.m_n, &r.m_n);
        return r;
    }

    QBigInt mulMod(const QBigInt &o, const QBigInt &m) const {
        QBigInt r = withCap(m.m_cap);
        bignum_mulmod(&m_n, &o.m_n, &m.m_n, &r.m_n);
        return r;
    }

    /* (*this ^ e) mod m —— e 也是 QBigInt */
    QBigInt powMod(const QBigInt &e, const QBigInt &m) const {
        QBigInt r = withCap(m.m_cap);
        bignum_powmod(&m_n, &e.m_n, &m.m_n, &r.m_n);
        return r;
    }

    const bignum_t *raw() const { return &m_n; }

    /* ---------- 进制转换 ---------- */

    static QBigInt fromBase(const QString &s, int base) {
        QBigInt r;
        bignum_from_base(&r.m_n, s.toLocal8Bit().constData(), base);
        return r;
    }

    QString toBase(int base) const {
        char buf[4096];
        int r = bignum_to_base(&m_n, base, buf, sizeof buf);
        if (r < 0) return QString();
        return QString::fromLatin1(buf);
    }

    /* ---------- 素数与分解 ---------- */

    QBigInt sqrt() const {
        QBigInt r = withCap(m_cap);
        bignum_sqrt(&m_n, &r.m_n);
        return r;
    }

    bool isPrime() const { return bignum_is_prime(&m_n, 0) == 1; }

    /* 找一个非平凡因子；素数时返回 false */
    bool factor(QBigInt &out) const {
        out = withCap(m_cap);
        return bignum_factor(&m_n, &out.m_n) == BIGNUM_OK;
    }

private:
    static const size_t kDefaultCap = 64;

    QBigInt(size_t cap, int) : m_buf(0), m_cap(0) { init(cap); }
    static QBigInt withCap(size_t cap) { return QBigInt(cap, 0); }

    typedef int (*BinFn)(const bignum_t *, const bignum_t *, bignum_t *);

    QBigInt binop(BinFn f, const QBigInt &o) const {
        QBigInt r = withCap(m_cap > o.m_cap ? m_cap : o.m_cap);
        f(&m_n, &o.m_n, &r.m_n);
        return r;
    }

    void init(size_t cap) {
        m_buf = new uint32_t[cap];
        m_cap = cap;
        bignum_init(&m_n, m_buf, m_cap);
    }

    void ensure(size_t cap) {
        if (cap <= m_cap) return;
        delete[] m_buf;
        init(cap);
    }

    void copyFrom(const QBigInt &o) {
        size_t k = o.m_n.len < m_n.cap ? o.m_n.len : m_n.cap;
        for (size_t i = 0; i < k; ++i) m_n.limbs[i] = o.m_n.limbs[i];
        m_n.len = k;
        m_n.sign = o.m_n.sign;
    }

    uint32_t *m_buf;
    size_t    m_cap;
    bignum_t  m_n;
};

#endif /* QBIGINT_HPP */
