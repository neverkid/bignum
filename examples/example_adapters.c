/*
 * example_adapters.c - 三条适配层各自长什么样
 *
 * 同一件事（算 100!）用三种写法。给「这库到底怎么用」这个问题看的。
 *
 * 编译（三选一）：
 *   gcc -std=c99 -DSHOW_EMBEDDED -I include src/bignum.c src/bignum_embedded.c \
 *       examples/example_adapters.c -o /tmp/ex_emb
 *   g++ -std=c++11 -DSHOW_CPP -I include examples/example_adapters.c \
 *       /tmp/bnobj/*.o -o /tmp/ex_cpp
 *   g++ -std=c++11 -fPIC -DSHOW_QT -I include examples/example_adapters.c \
 *       $(pkg-config --cflags --libs Qt5Core) /tmp/bnobj/*.o -o /tmp/ex_qt
 */

#ifdef SHOW_EMBEDDED
#include "bignum_embedded.h"
#include <stdio.h>

int main(void)
{
    BIGNUM_STATIC(f, 64);   /* 64 limb = 2048 位；100! 只要 525 位 */
    BIGNUM_STATIC(i, 4);

    eg_set_i(&f, 1);
    for (long k = 2; k <= 100; ++k) {
        eg_set_i(&i, k);
        eg_mul(&f, &i, &f);   /* dst 可以和输入是同一个 */
    }

    char buf[512];
    eg_to_str(&f, buf, sizeof buf);
    printf("%s\n", buf);
    return 0;
}
#endif

#ifdef SHOW_CPP
#include "bigint.hpp"
#include <iostream>

int main()
{
    bignum::BigInt f(1);
    for (int k = 2; k <= 100; ++k) {
        f *= bignum::BigInt(k);
    }
    std::cout << f << "\n";
    return 0;
}
#endif

#ifdef SHOW_QT
#include "qbigint.hpp"
#include <QTextStream>

int main()
{
    QBigInt f(1);
    for (int k = 2; k <= 100; ++k) {
        f *= QBigInt(k);
    }
    QTextStream out(stdout);
    out << f.toString() << "\n";
    return 0;
}
#endif
