/*
 * test_bigint.cpp - BigInt 类测试
 */
#include "bigint.hpp"

#include <cstdio>
#include <sstream>

using bignum::BigInt;

static int g_pass = 0, g_fail = 0;

static void check_eq(const char *expr, const std::string &got, const char *want) {
    if (got == want) {
        ++g_pass;
        return;
    }
    ++g_fail;
    std::printf("FAIL: %s\n      got  %s\n      want %s\n",
                expr, got.c_str(), want);
}

static void check_true(const char *expr, bool v) {
    if (v) { ++g_pass; return; }
    ++g_fail;
    std::printf("FAIL: %s\n", expr);
}

int main() {
    /* 构造 */
    BigInt a("123456789012345678901234567890");
    BigInt b(42);
    check_eq("a.str()", a.str(), "123456789012345678901234567890");
    check_eq("b.str()", b.str(), "42");

    /* 四则 */
    check_eq("a + b", (a + b).str(), "123456789012345678901234567932");
    check_eq("a - b", (a - b).str(), "123456789012345678901234567848");
    check_eq("a * b", (a * b).str(), "5185185138518518513851851851380");
    check_eq("a / b", (a / b).str(), "2939447357436801878600823045");
    check_eq("a % b", (a % b).str(), "0");

    /* 负号 */
    BigInt neg = -b;
    check_eq("-b.str()", neg.str(), "-42");
    check_eq("-b + b", (neg + b).str(), "0");
    check_eq("(-b) * b", (neg * b).str(), "-1764");

    /* 复合赋值 */
    BigInt c = a;
    c += b;
    check_eq("a += b", c.str(), "123456789012345678901234567932");
    c -= b;
    check_eq("c -= b", c.str(), "123456789012345678901234567890");

    /* 比较 */
    check_true("a > b", a > b);
    check_true("b < a", b < a);
    check_true("b == 42", b == BigInt(42));
    check_true("b != a", b != a);

    /* 阶乘 20! */
    BigInt f(1);
    for (int i = 2; i <= 20; ++i) f *= BigInt(i);
    check_eq("20!", f.str(), "2432902008176640000");

    /* 幂 */
    BigInt t(2);
    check_eq("2^10", t.pow(10).str(), "1024");

    /* gcd */
    check_eq("gcd(1071,462)", BigInt(1071).gcd(BigInt(462)).str(), "21");

    /* 位长 */
    check_true("bitlen(2^10) == 11", BigInt(1024).bitlen() == 11);

    /* 绝对值和符号 */
    check_true("is_neg(-42)", (-b).is_neg());
    check_true("is_zero(0)", BigInt(0).is_zero());
    check_eq("abs(-42)", (-b).abs().str(), "42");

    /* 流输出 */
    std::ostringstream os;
    os << a;
    check_eq("operator<<", os.str(), "123456789012345678901234567890");

    /* 抄一份，改副本不影响原件 */
    BigInt d = a;
    d += 1;
    check_eq("a unchanged", a.str(), "123456789012345678901234567890");

    /* 同余：% 是 C 语义，(mod_pos) 是数学 mod —— 两者在负数上不同 */
    check_eq("(-100) % 7 == -2", (BigInt(-100) % BigInt(7)).str(), "-2");
    check_eq("mod_pos(-100,7) == 5",
             BigInt(-100).mod_pos(BigInt(7)).str(), "5");
    check_eq("mulmod(5,6,7) == 2",
             BigInt(5).mulmod(BigInt(6), BigInt(7)).str(), "2");
    check_eq("powmod(2,10,1000) == 24",
             BigInt(2).powmod(BigInt(10), BigInt(1000)).str(), "24");

    /* 进制转换 / 素数 / 分解 / 平方根 */
    check_eq("255 to_base 16", BigInt(255).to_base(16), "FF");
    check_eq("from_base FF", BigInt::from_base("FF", 16).str(), "255");
    check_true("is_prime(1000000007)", BigInt(1000000007).is_prime());
    check_true("!is_prime(561)", !BigInt(561).is_prime());
    check_eq("sqrt(100)", BigInt(100).sqrt().str(), "10");
    {
        BigInt f;
        check_true("factor(15)", BigInt(15).factor(f));
        check_true("factor(15) is 3 or 5",
                   f.str() == "3" || f.str() == "5");
    }

    std::printf("PASS %d FAIL %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
