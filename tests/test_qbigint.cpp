/*
 * test_qbigint.cpp - QBigInt 测试（Qt5）
 */
#include "qbigint.hpp"

#include <QCoreApplication>
#include <cstdio>

static int g_pass = 0, g_fail = 0;

static void checkEq(const char *expr, const QString &got, const char *want) {
    QString w = QString::fromUtf8(want);
    if (got == w) { ++g_pass; return; }
    ++g_fail;
    std::printf("FAIL: %s\n      got  %s\n      want %s\n",
                expr, qPrintable(got), want);
}

static void checkTrue(const char *expr, bool v) {
    if (v) { ++g_pass; return; }
    ++g_fail;
    std::printf("FAIL: %s\n", expr);
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);

    QBigInt a(QString::fromUtf8("123456789012345678901234567890"));
    QBigInt b(42);

    checkEq("toString", a.toString(), "123456789012345678901234567890");
    checkEq("b", b.toString(), "42");

    checkEq("a+b", (a + b).toString(), "123456789012345678901234567932");
    checkEq("a-b", (a - b).toString(), "123456789012345678901234567848");
    checkEq("a*b", (a * b).toString(), "5185185138518518513851851851380");
    checkEq("a/b", (a / b).toString(), "2939447357436801878600823045");
    checkEq("a%b", (a % b).toString(), "0");

    checkEq("-b", (-b).toString(), "-42");
    checkEq("(-b)+b", ((-b) + b).toString(), "0");

    checkTrue("a > b", a > b);
    checkTrue("b == 42", b == QBigInt(42));
    checkTrue("isZero", QBigInt(0).isZero());

    /* 20! */
    QBigInt f(1);
    for (int i = 2; i <= 20; ++i) f *= QBigInt(i);
    checkEq("20!", f.toString(), "2432902008176640000");

    /* 负数字符串 */
    checkEq("parse neg", QBigInt(QString("-98765432109876543210")).toString(),
            "-98765432109876543210");

    /* 前导空白 */
    checkEq("trim", QBigInt(QString("  42  ")).toString(), "42");

    /* 非法输入归零 */
    checkTrue("bad parse -> zero", QBigInt(QString("abc")).isZero());

    /* 幂 */
    checkEq("2^10", QBigInt(2).pow(10).toString(), "1024");

    /* 同余 */
    checkEq("modPos(-100,7)", QBigInt(-100).modPos(QBigInt(7)).toString(), "5");
    checkEq("mulMod(5,6,7)", QBigInt(5).mulMod(QBigInt(6), QBigInt(7)).toString(), "2");
    checkEq("powMod(2,10,1000)",
            QBigInt(2).powMod(QBigInt(10), QBigInt(1000)).toString(), "24");

    /* 进制转换 / 素数 / 分解 / 平方根 */
    checkEq("255 toBase 16", QBigInt(255).toBase(16), "FF");
    checkEq("fromBase FF", QBigInt::fromBase(QString("FF"), 16).toString(), "255");
    checkTrue("isPrime(1000000007)", QBigInt(1000000007).isPrime());
    checkTrue("!isPrime(561)", !QBigInt(561).isPrime());
    checkEq("sqrt(100)", QBigInt(100).sqrt().toString(), "10");

    std::printf("PASS %d FAIL %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
