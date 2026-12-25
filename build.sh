#!/bin/sh
# 全量构建：5 个核心模块 + 3 个适配层，C99 / C++11 各跑一遍
set -e

CC=${CC:-gcc}
CXX=${CXX:-g++}
INC="-I include"
SRCS="src/bignum.c src/bigdec.c src/bigcomplex.c src/bigpoly.c src/bigmatrix.c src/bignum_embedded.c"
TESTS="test_bignum test_bigdec test_bigcomplex test_bigpoly test_bigmatrix test_mod test_prime"

mkdir -p /tmp/bnobj

echo "=== C99 ==="
for t in $TESTS; do
    $CC -std=c99 -O2 -Wall -Wextra -I include $SRCS tests/$t.c -o /tmp/bn_$t
    printf "  %-18s " "$t"
    /tmp/bn_$t | tail -1
done

echo "=== C++11 ==="
for t in $TESTS; do
    $CXX -std=c++11 -O2 -Wall -Wextra -I include -x c++ $SRCS tests/$t.c -o /tmp/bn_${t}_cpp
    printf "  %-18s " "$t"
    /tmp/bn_${t}_cpp | tail -1
done

echo "=== C++ 封装层 (bigint.hpp) ==="
for f in bignum bigdec bigcomplex bigpoly bigmatrix bignum_embedded; do
    $CC -std=c99 -O2 -I include -c src/$f.c -o /tmp/bnobj/$f.o
done
$CXX -std=c++11 -O2 -Wall -Wextra -I include tests/test_bigint.cpp /tmp/bnobj/*.o -o /tmp/bn_bigint
printf "  %-18s " test_bigint
/tmp/bn_bigint | tail -1

echo "=== BIGNUM_SLIM（嵌入式瘦身档）==="
for t in test_bignum test_bigdec test_bigcomplex test_bigpoly test_bigmatrix test_mod test_prime; do
    $CC -std=c99 -O2 -Wall -Wextra -DBIGNUM_SLIM -I include $SRCS tests/$t.c -o /tmp/bn_slim_$t
    printf "  %-18s " "slim/$t"
    /tmp/bn_slim_$t | tail -1
done

echo "=== BIGNUM_SLIM 栈用量（-fstack-usage）==="
$CC -std=c99 -O2 -DBIGNUM_SLIM -fstack-usage -I include -c src/bignum.c -o /tmp/bn_sl_su.o
sort -t"	" -k2 -rn /tmp/bn_sl_su.su | head -4 | awk -F'	' '{n=$1; sub(/.*:/,"",n); printf "  %-20s %s bytes\n", n, $2}'

echo "=== 三个承诺宏（核心库必须编过，符号里不许有堆）==="
for m in BIGNUM_NO_STL BIGNUM_NO_EXCEPTIONS BIGNUM_NO_ALLOC; do
    $CC -std=c99 -O2 -Wall -Wextra -D$m -I include -c src/bignum.c -o /tmp/bn_$m.o || exit 1
    printf "  %-22s 核心库 PASS  " "$m"
    if nm -u /tmp/bn_$m.o | grep -qE "malloc|calloc|realloc"; then
        echo "但发现堆符号！"; exit 1
    else
        echo "无堆符号"
    fi
done

echo "=== 承诺宏必须挡住 C++ 适配层（应当编译失败）==="
for m in BIGNUM_NO_STL BIGNUM_NO_EXCEPTIONS BIGNUM_NO_ALLOC; do
    printf "  %-22s bigint.hpp " "$m"
    if $CXX -std=c++11 -O2 -D$m -I include -x c++ -c - -o /tmp/bn_ph.o \
        <<< '#include "bigint.hpp"' 2>/dev/null; then
        echo "竟然编过了（不该）"; exit 1
    else
        echo "按预期被拒"
    fi
done

echo "=== C++11 -fno-exceptions -fno-rtti ==="
$CXX -std=c++11 -O2 -fno-exceptions -fno-rtti -Wall -Wextra -I include -x c++ $SRCS tests/test_bignum.c -o /tmp/bn_noexc
printf "  %-18s " test_bignum
/tmp/bn_noexc | tail -1

echo "=== 嵌入式：零堆分配验证 ==="
$CC -std=c99 -O2 -Wall -Wextra -I include -Wl,--wrap=malloc \
    src/bignum.c src/bignum_embedded.c tests/test_embedded.c -o /tmp/bn_embwrap
printf "  %-18s " test_embedded_wrap
/tmp/bn_embwrap | tail -1

echo "=== Qt 适配层（没装 Qt 就跳过） ==="
if pkg-config --exists Qt5Core 2>/dev/null; then
    $CXX -std=c++11 -fPIC -O2 -Wall -Wextra -I include \
        $(pkg-config --cflags Qt5Core) \
        tests/test_qbigint.cpp /tmp/bnobj/*.o \
        $(pkg-config --libs Qt5Core) -o /tmp/bn_qbigint
    printf "  %-18s " test_qbigint
    /tmp/bn_qbigint | tail -1
else
    echo "  跳过：pkg-config 找不到 Qt5Core"
fi

echo "=== Karatsuba：阈值边界 225 组 ==="
$CC -std=c99 -O2 -Wall -Wextra -I include src/bignum.c tests/test_kara_boundary.c -o /tmp/bn_kb
/tmp/bn_kb > /tmp/kb.out
python3 - <<'EOF'
import sys
sys.set_int_max_str_digits(50000)
bad = n = err = 0
for ln in open('/tmp/kb.out'):
    p = ln.split()
    if p[0] == 'ERR': err += 1; continue
    if len(p) != 3: continue
    a, b, c = int(p[0]), int(p[1]), int(p[2]); n += 1
    if a * b != c: bad += 1
print("  checked=%d  bad=%d  err=%d" % (n, bad, err))
EOF

echo "=== Karatsuba：随机长度组合 156 组 ==="
$CC -std=c99 -O2 -Wall -Wextra -I include src/bignum.c tests/test_karatsuba.c -o /tmp/bn_kara
/tmp/bn_kara random > /tmp/kara.out
python3 - <<'EOF'
import sys
sys.set_int_max_str_digits(50000)
bad = n = 0
for ln in open('/tmp/kara.out'):
    p = ln.split()
    if len(p) != 3: continue
    a, b, c = int(p[0]), int(p[1]), int(p[2]); n += 1
    if a * b != c: bad += 1
print("  checked=%d  bad=%d" % (n, bad))
EOF

echo "=== Knuth D 除法 130 组 ==="
$CC -std=c99 -O2 -Wall -Wextra -I include src/bignum.c tests/test_div_big.c -o /tmp/bn_tdb
/tmp/bn_tdb > /tmp/tdb.out
python3 - <<'EOF'
import sys
sys.set_int_max_str_digits(50000)
bad = n = 0
for ln in open('/tmp/tdb.out'):
    p = ln.split()
    if p[0] == 'ERR' or len(p) != 4: continue
    a, b, q, r = int(p[0]), int(p[1]), int(p[2]), int(p[3]); n += 1
    if a // b != q or a % b != r: bad += 1
print("  checked=%d  bad=%d" % (n, bad))
EOF

echo "=== fuzz (200 组随机 vs Python 对照) ==="
$CC -std=c99 -O2 -Wall -Wextra -I include src/bignum.c tests/fuzz.c -o /tmp/bn_fuzz
/tmp/bn_fuzz 200 > /tmp/bn_fuzz.out
python3 - <<'EOF'
bad = 0
lines = open('/tmp/bn_fuzz.out').read().splitlines()
for i, ln in enumerate(lines):
    p = ln.split()
    a, b = int(p[0]), int(p[1])
    exp = [str(a+b), str(a-b), str(a*b), str(a//b), str(a%b)]
    for k, (g, e) in enumerate(zip(p[2:], exp)):
        if g != e:
            bad += 1
            if bad < 4: print("  MISMATCH", i, k, g[:30], e[:30])
print("  lines=%d  bad=%d" % (len(lines), bad))
EOF

echo "=== 同余 fuzz (200 组随机 vs Python 对照) ==="
$CC -std=c99 -O2 -Wall -Wextra -I include src/bignum.c tests/fuzz_mod.c -o /tmp/bn_fuzzmod
/tmp/bn_fuzzmod 200 > /tmp/bn_fuzzmod.out
python3 - <<'EOF'
bad = n = 0
for ln in open('/tmp/bn_fuzzmod.out'):
    p = ln.split()
    if len(p) != 8: continue
    a, b, m, e = int(p[0]), int(p[1]), int(p[2]), int(p[3])
    exp = [(a+b) % m, (a-b) % m, (a*b) % m, pow(a, e, m)]
    got = [int(x) for x in p[4:]]
    n += 1
    for k, (g, ee) in enumerate(zip(got, exp)):
        if g != ee:
            bad += 1
            if bad < 4: print("  MISMATCH", n, k, g, ee)
print("  checked=%d  bad=%d" % (n, bad))
EOF

echo "=== example ==="
$CC -std=c99 -O2 -Wall -Wextra -I include $SRCS examples/example.c -o /tmp/bn_example
/tmp/bn_example
