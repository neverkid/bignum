# bignum

任意精度数值运算库。C99 写的，C++11 直接能用，**不依赖 STL、不抛异常、不分配堆内存**。

五个模块 + 三条适配层：

| 模块 | 文件 | 说明 |
|---|---|---|
| 整数 | `bignum.h` | 任意精度整数，加减乘除、幂、移位、gcd、位操作 |
| 十进制浮点 | `bigdec.h` | `mantissa / 10^scale`，`0.1+0.2 == 0.3` |
| 复数 | `bigcomplex.h` | `re + i·im`，实部虚部都是 bigdec |
| 多项式 | `bigpoly.h` | 系数是 bigdec，含求值、除法、求导 |
| 矩阵 | `bigmatrix.h` | up to 16×16，含行列式、求逆、迹 |

同一套内核，三条用法：

| 适配层 | 文件 | 谁用 |
|---|---|---|
| C / 嵌入式 | `bignum_embedded.h` | 裸机、RTOS、不想碰堆的人。`BIGNUM_STATIC(a, 32)` 声明即用 |
| C++ 面向对象 | `bigint.hpp` | `BigInt a("123"); a + b; cout << a;` 运算符重载 |
| Qt | `qbigint.hpp` | `QBigInt`，进出都是 `QString`，只依赖 QtCore |

**三边都是同一份 `bignum.c`，算法没复制。**

## 为什么这么设计

| 要求 | 做法 |
|---|---|
| C 和 C++ 都能编 | 全用 C99 语法，头文件加 `extern "C"` |
| 嵌入式也能用 | 缓冲区由调用者给，库不 `new`/`malloc`；再加 `-DBIGNUM_SLIM` 把栈压回原位（见下） |
| 不要异常 | 错误用返回值，`BIGNUM_ERR_*` 常量 |
| 不要 STL | 一个 include 都不带（只有 `stddef.h` `stdint.h`） |
| 不要编译器扩展 | 不用 `__int128`，32×32→64 全靠 `uint64_t` |

## 文件

```
bignum/
├── include/
│   ├── bignum.h          # 整数
│   ├── bigdec.h          # 十进制浮点
│   ├── bigcomplex.h      # 复数
│   ├── bigpoly.h         # 多项式
│   ├── bigmatrix.h       # 矩阵
│   ├── bignum_embedded.h # 适配层 1：C / 嵌入式
│   ├── bigint.hpp        # 适配层 2：C++ 面向对象
│   └── qbigint.hpp       # 适配层 3：Qt
├── src/          # 对应 6 个 .c（5 核心 + embedded）
├── tests/        # 8 个测试 + fuzz 随机对照
├── examples/
│   ├── example.c          # C 用法
│   └── example_adapters.c # 三条适配层各写一遍 100!
├── CMakeLists.txt
└── build.sh
```

## 编译

```bash
sh build.sh              # 全量：C99 / C++11 / 三条适配层 / 零堆分配 / fuzz / example
cmake -B build -S . && cmake --build build && ctest --test-dir build
```

**实测结果**（本机 gcc 13.3 / g++ 13.3）：

```
=== C99 ===                  === C++11 ===
test_bignum        27/27      test_bignum        27/27
test_bigdec        17/17      test_bigdec        17/17
test_bigcomplex    15/15      test_bigcomplex    15/15
test_bigpoly       17/17      test_bigpoly       17/17
test_bigmatrix     14/14      test_bigmatrix     14/14

=== 适配层 ===
test_bigint        25/25      (C++ 类封装)
test_qbigint       17/17      (Qt, 实链 Qt5Core)
test_embedded      26/26      (--wrap=malloc 实计：零次分配)

=== Karatsuba 专项 ===
边界 225 组（1/2/4/8/16/31/32/33/63/64/65/127/128/129/200 limb 全交叉）  0 失配
随机长度组合 156 组（32~400 limb）                                    0 失配

=== Knuth D 除法 130 组 ===
长度组合（1~200 limb）+ a==b / a<b / qhat 估大构造                 0 失配

=== fuzz: 200 组随机，与 Python 逐位对照，0 失配 ===
=== ctest: 8/8 passed ===
```

## 用法

```c
#include "bignum.h"

uint32_t buf_a[64], buf_b[64], buf_c[64];
bignum_t a, b, c;

bignum_init(&a, buf_a, 64);      /* 内存自己给，库不分配 */
bignum_init(&b, buf_b, 64);
bignum_init(&c, buf_c, 64);

bignum_from_str(&a, "123456789012345678901234567890");
bignum_from_str(&b, "987654321098765432109876543210");
bignum_mul(&a, &b, &c);

char s[128];
bignum_to_str(&c, s, sizeof s);
printf("%s\n", s);
```

浮点：

```c
#include "bigdec.h"
uint32_t a[512], b[512], c[512];
bigdec_t x, y, z;
bigdec_init(&x, a, 512); bigdec_init(&y, b, 512); bigdec_init(&z, c, 512);
bigdec_from_str(&x, "0.1");
bigdec_from_str(&y, "0.2");
bigdec_add(&x, &y, &z);
bigdec_to_str(&z, s, sizeof s);   /* "0.3" —— 二进制浮点做不到 */
```

## 三种写法

同一件事（算 100!），三条适配层各写一遍：

```c
/* ---- 1. 嵌入式 / C：缓冲是变量自己的一部分 ---- */
#include "bignum_embedded.h"
BIGNUM_STATIC(f, 64);          /* 64 limb = 2048 位 */
BIGNUM_STATIC(i, 4);
eg_set_i(&f, 1);
for (long k = 2; k <= 100; ++k) {
    eg_set_i(&i, k);
    eg_mul(&f, &i, &f);        /* dst 可等于输入 */
}
char buf[512];
eg_to_str(&f, buf, sizeof buf);
```

```cpp
// ---- 2. 经典 C++：运算符重载 ----
#include "bigint.hpp"
bignum::BigInt f(1);
for (int k = 2; k <= 100; ++k) f *= bignum::BigInt(k);
std::cout << f << "\n";
```

```cpp
// ---- 3. Qt：进出都是 QString ----
#include "qbigint.hpp"
QBigInt f(1);
for (int k = 2; k <= 100; ++k) f *= QBigInt(k);
QString s = f.toString();
```

## 接口一览

### 整数 `bignum.h`
| 类别 | 函数 |
|---|---|
| 生命周期 | `bignum_init` `bignum_zero` `bignum_from_i64` |
| 解析/格式化 | `bignum_from_str` `bignum_to_str` |
| 比较 | `bignum_cmp` `bignum_is_zero` `bignum_is_neg` `bignum_is_one` |
| 四则 | `bignum_add` `bignum_sub` `bignum_mul` `bignum_divmod` `bignum_div` `bignum_mod` |
| 幂/移位 | `bignum_pow` `bignum_shl` `bignum_shr` |
| 符号/数论 | `bignum_abs` `bignum_neg` `bignum_gcd` `bignum_lcm` |
| 同余 | `bignum_mod_pos` `bignum_addmod` `bignum_submod` `bignum_mulmod` `bignum_powmod` |
| 进制 | `bignum_from_base` `bignum_to_base`（2~36） |
| 素数 | `bignum_sqrt` `bignum_is_prime` `bignum_factor` |
| 位 | `bignum_bitlen` `bignum_getbit` |

### 浮点 `bigdec.h`
`bigdec_init` `bigdec_zero` `bigdec_from_str` `bigdec_to_str` `bigdec_from_i64` `bigdec_to_i64`
`bigdec_cmp` `bigdec_add` `bigdec_sub` `bigdec_mul` `bigdec_div(digits)` `bigdec_abs` `bigdec_neg` `bigdec_scale`

### 复数 `bigcomplex.h`
`bigcomplex_init` `bigcomplex_from_str` `bigcomplex_to_str` `bigcomplex_add` `bigcomplex_sub`
`bigcomplex_mul` `bigcomplex_div` `bigcomplex_conj` `bigcomplex_norm`

### 多项式 `bigpoly.h`
`bigpoly_init` `bigpoly_from_str` `bigpoly_to_str` `bigpoly_degree` `bigpoly_eval`
`bigpoly_add` `bigpoly_sub` `bigpoly_mul` `bigpoly_divmod` `bigpoly_deriv`

### 矩阵 `bigmatrix.h`
`bigmat_init` `bigmat_set_shape` `bigmat_from_str` `bigmat_to_str` `bigmat_identity` `bigmat_transpose`
`bigmat_add` `bigmat_sub` `bigmat_mul` `bigmat_scale` `bigmat_det` `bigmat_inv` `bigmat_trace`

### 适配层 `bignum_embedded.h`
`BIGNUM_STATIC(name, nlimbs)` 宏 + `eg_zero` `eg_set_str` `eg_set_i` `eg_to_str`
`eg_add` `eg_sub` `eg_mul` `eg_divmod` `eg_cmp` `eg_is_zero` `eg_pow` `eg_gcd`

### 适配层 `bigint.hpp`
`bignum::BigInt` 类：构造（`long long` / `int` / `const char*` / `std::string`）
`+ - * / %` 与 `+= -= *= /=`、`< <= > >= == !=`、`str()` `abs()` `pow()` `gcd()`
`is_zero()` `is_neg()` `bitlen()` `raw()`、`operator<<`

### 适配层 `qbigint.hpp`
`QBigInt` 类：`QBigInt(int)` `QBigInt(qlonglong)` `QBigInt(QString)`
`toString()` `fromString()`、同样的运算符重载、`isZero()` `abs()` `pow()` `raw()`

## 同余：两种 mod 语义别混

库里现在有**两个**取模函数，它们是两套语义，名字里都有 mod：

| | 结果落在 | `-100 ? 7` |
|---|---|---|
| `bignum_mod` | 跟随被除数符号（C 语义） | `-2` |
| `bignum_mod_pos` | 永远 `[0, \|m\|)`（数学同余） | `5` |

`bignum_mod` 没动过（C 语义是它的默认用法）。同余那几个函数**全部建立在
`bignum_mod_pos` 上** —— 因为 `(-2)^3 mod 5` 这种式子，中间结果一负就全乱。

```c
int bignum_mod_pos(const bignum_t *a, const bignum_t *m, bignum_t *dst);
int bignum_addmod(const bignum_t *a, const bignum_t *b, const bignum_t *m, bignum_t *dst);
int bignum_submod(const bignum_t *a, const bignum_t *b, const bignum_t *m, bignum_t *dst);
int bignum_mulmod(const bignum_t *a, const bignum_t *b, const bignum_t *m, bignum_t *dst);
int bignum_powmod(const bignum_t *a, const bignum_t *exp, const bignum_t *m, bignum_t *dst);
```

`powmod` 的指数用 `bignum_t` 传而不是 `uint32_t` —— RSA 的指数动辄上千位。
它是二进制幂（平方-乘）法，每步先取模再相乘，中间量不会超过 `2*m` 的宽度：

```c
/* 2^(10^9+6) mod (10^9+7) == 1 —— 费马小定理 */
bignum_from_i64(&a, 2);
bignum_from_i64(&e, 1000000006);
bignum_from_str(&m, "1000000007");
bignum_powmod(&a, &e, &m, &r);        /* r = 1 */
```

几条边界：

- 模数传负数 → 按 `|m|` 算（模数不带符号）
- `m == 0` → `BIGNUM_ERR_DIVZERO`
- 负指数 → `BIGNUM_ERR_PARSE`
- `m == 1` → 结果永远是 0（`powmod` 里 `1 mod 1 = 0` 这一步也是做过的）
- 底数是负数 → 先归约成正数再算（`(-2)^3 mod 5 = 2`）

**测试**：`tests/test_mod.c` 27 条断言（手写边界 + 费马小定理 + 分配律）+
`tests/fuzz_mod.c` 200 组随机数跟 Python 的 `%` / `pow(a,e,m)` 逐条对照，0 失配。

## 进制转换与素数分解

**进制**（2~36，`from_str`/`to_str` 是十进制专用，没动）：

```c
int bignum_from_base(bignum_t *n, const char *s, int base);
int bignum_to_base(const bignum_t *n, int base, char *out, size_t outlen);
```

输出大写 `A`~`Z`，**不自动加 `0x` 前缀**（那是调用方的事，库里不猜）。
负数带 `-` 号。

**素数**：

```c
int bignum_sqrt(const bignum_t *n, bignum_t *dst);      /* floor(sqrt(n)) */
int bignum_is_prime(const bignum_t *n, int rounds);     /* 1=素数 0=合数 */
int bignum_factor(const bignum_t *n, bignum_t *dst);    /* 找一个非平凡因子 */
```

- `is_prime` 先用小素数表试除（抓掉大部分合数），剩下的走 **Miller-Rabin**。
  `rounds <= 0` 用默认 12 个素数基（2..37）；< 2^64 的结果是确定的。
- `factor` 先用同一张表试除，再走 **Pollard rho**（3 轮不同 c 值）。
  **n 是素数时返回 `BIGNUM_ERR_PARSE`**（找不到因子就是找不到，不瞎编）。
- `sqrt` 是 Newton 法，起点 `2^(bitlen/2+1)`，每次整除收敛，结果必是 floor。

实测：2^127-1（梅森素数）判素数通过，`2^127-1-2` 判合数通过，
`1000003 × 1000033` 的半素数能被 rho 拆开。

**这两个模块不进嵌入式适配层**（`bignum_embedded.h` 没有 `eg_*` 对应函数）：
32 位 MCU 上用不到素性测试和进制转换，放进去只是白占 flash。
嵌入式那一档到同余为止。

> ⚠️ 挖出一个**老 bug**：`bignum_gcd` 里的 `x = y; y = r;` 是**结构体赋值**，
> 它只复制 `limbs` 指针 —— 三个变量指向同一块 buffer，下一轮 `divmod`
> 写 `r` 就把 `x`/`y` 也踩了。表现：`gcd(|x−y|, n)` 给出 `20` 这种不整除 n 的「因子」。
> 改成交换整个结构体 `{ tmp = x; x = y; y = r; r = tmp; }` 才对。
> 之前 `gcd(1071,462)=21` 侥幸通过（只转了两轮），是 Pollard rho 先把它撞出来的。

## 乘法为什么上 Karatsuba

`umul()` 原来只有学校算法（`O(n²)`）。现在超过 32 limb 就切 Karatsuba：

```
a = a1·B + a0        b = b1·B + b0          （B = 2^(32·half)，half = max(an,bn)/2）
a·b = z2·B² + ((a1+a0)(b1+b0) − z2 − z0)·B + z0
```

三块乘法换四块，代价是一次加法两次减法。小规模上这些加减的开销盖过了省下的乘法，
所以 `an < 64 || bn < 64` 时直接回落学校算法。

栈用量：每层 `sa/sb` 各 1025 limb、`z0/z1/z2` 各 2049 limb，
深度 = log2(n/64)。512 limb 输入时深度 3 —— 不碰堆，也在嵌入式栈的余量以内。

实测（`-O2`，本机 gcc 13.3）：

| limb | Karatsuba | 学校算法 | 加速 |
|---|---|---|---|
| 32 | 1.14 µs | 0.87 µs | 0.76×（还没到阈值，两边同一路径） |
| 64 | 2.62 µs | 3.08 µs | 1.18× |
| 128 | 8.37 µs | 10.93 µs | 1.31× |
| 256 | 27.67 µs | 41.87 µs | 1.51× |
| 512 | 93.35 µs | 156.80 µs | 1.68× |
| 1024 | 267.06 µs | 630.37 µs | 2.36× |

学校算法那列是 `-DKARA_THRESHOLD=100000` 编出来的对照版（`tests/bench.c` 里写了怎么跑）。
32 limb 那行两边一样是因为还没到阈值 —— Karatsuba 的收益从 128 limb 开始才明显。

## 除法：Knuth Algorithm D

原来是「逐位长除」：从 a 的最高位往下，每读一位做一次 `ucmp` + `usub`，
复杂度 O(a 的位数 × b 的长度)。现在分两档：

| 除数 | 走哪条路 |
|---|---|
| 1 limb | `udivmod_1` —— 一条 64/32 硬件除法指令，最省 |
| 2+ limb | Knuth Algorithm D |

Knuth D 的「空间换时间」：先把除数左移 d 位归一化（最高位 ≥ 2^31），
然后每步用 `(u[j+n]·2^32 + u[j+n-1]) / v[n-1]` 估一位商 q̂（最多差 1），
用一次 mult-sub 减掉 `b·q̂`，再加一次高位校验。换掉的是一整套试商循环。

实测（`-O2`，本机 gcc 13.3）：

| 长度 | 逐位长除 | Knuth D | 加速 |
|---|---|---|---|
| 64 / 32 | 53.78 µs | 1.49 µs | **36×** |
| 128 / 64 | 183.49 µs | 4.86 µs | **38×** |
| 256 / 128 | 635.62 µs | 17.60 µs | **36×** |
| 384 / 192 | 1402.59 µs | 40.18 µs | **35×** |

调试时撞到的坑（写下来免得下次再踩）：

- `qhat` 的分子下标是 `u[jj+bn]` 和 `u[jj+bn-1]`，不是 `u[jj+bn-1]` / `u[jj+bn-2]`
- 循环起点是 `an - bn`，不是 `un - bn`（`u` 多了一个高位 limb）
- 余数长度取 `min(an+1, bn)`，写死 `bn` 会在 `a < b` 时读到垃圾
- **减法的借位会超过 32 位**（`p_hi` 可以到 2^32-1），必须用 `int64_t`；
  写成 `cur >= plo+borrow ? ... : ...` 那套，`plo+borrow` 可到 2^33，借 2^32 还是负

## 三个承诺宏：不是开关，是编译期保证

头文件里一直写着这行「约束」：

```
不依赖 STL（BIGNUM_NO_STL）
不抛异常（BIGNUM_NO_EXCEPTIONS）
不分配堆内存（BIGNUM_NO_ALLOC）
```

它们**以前只是注释**——代码本来就没碰 STL 和堆，所以谁也没当真。现在真做出来了，
做法是**让编译器替我拦住违规**：

```bash
gcc -std=c99 -DBIGNUM_NO_STL        ...   # 核心库照常编过
gcc -std=c99 -DBIGNUM_NO_EXCEPTIONS ...   # 同上
gcc -std=c99 -DBIGNUM_NO_ALLOC      ...   # 同上
```

**核心算术对这三个宏完全不理**（五个 `.c` 本来就干净的），但会被加一道守门：

| 头文件 | 开对应宏之后 |
|---|---|
| `src/bignum.c` | 再出现 `<stdlib.h>` / STL 头 → **编译失败** |
| 编完的 `.o` | `nm -u` 里出现 `malloc`/`calloc`/`realloc` → 构建脚本直接报错 |
| `bigint.hpp` | 三个宏任意一个 → `#error` 拒绝编译 |
| `qbigint.hpp` | `BIGNUM_NO_ALLOC` → `#error` 拒绝编译 |

`bigint.hpp` 被拒是因为它要 `std::string`（STL）+ `new[]`（堆）；`qbigint.hpp`
被拒是因为它要 `QString`（堆）。**开了承诺宏，就走 C 接口 `bignum.h` +
`bignum_embedded.h`** —— 那正是它们要的服务对象。

```bash
$ gcc -std=c99 -DBIGNUM_NO_ALLOC -I include -c src/bignum.c   # ✓
$ nm -u bignum.o | grep malloc                                # 什么都没有 ✓
$ g++ -std=c++11 -DBIGNUM_NO_ALLOC -I include -c - <<< '#include "bigint.hpp"'
# error: bigint.hpp 需要堆/异常/STL（std::string、new[]）。要用承诺宏请走 C 接口 bignum.h + bignum_embedded.h。
```

一句话：**以前是「我保证」，现在是「编译器保证」。**

## `BIGNUM_SLIM` —— 嵌入式别再背优化的栈

Karatsuba 和 Knuth D 是给 PC 那档的，代价是**栈**：

| 函数 | 完整版 | `-DBIGNUM_SLIM` |
|---|---|---|
| `umul_rec` | **33 072 B** | 不存在（不编译） |
| `bignum_divmod` | 16 544 B | 5 280 B |
| `bignum_to_str` | 16 432 B | 2 096 B |
| `bignum_mul` | 8 288 B | 4 192 B |

`umul_rec` 还会递归（深度 log2(n/64)），33 KB × 3 层 = 100 KB —— **STM32 默认栈才 1~2 KB**。

所以加了一个开关：

```bash
gcc -std=c99 -DBIGNUM_SLIM -I include ...
```

开了之后：
- 乘法只有 `umul_school`（无递归、无 33 KB 栈）
- 除法只有 `udivmod_school`（逐位长除，原版代码原样留着）
- `bignum_to_str` 回到 256 limb / 1024 位十进制
- 上限跟着回到原来那档（512 limb 加减、512 limb 除、200 limb 转字符串）

代价是慢（除法差 35 倍左右）。**功能不变，只是慢。**
默认不开 —— 32 位 MCU 上要用的，记得加这个 flag。

## 几个约定

- **商的符号**：向零取整，同 C 语言（`-100 / 7 = -14`）。
- **余数的符号**：跟随被除数（`-100 % 7 = -2`）。
- **`dst` 可以和 `a`/`b` 是同一个对象**（内部用临时缓冲中转）。
- **容量不够返回 `BIGNUM_ERR_NOSPACE`**，不静默截断。
- **`bigdec_to_str` 会去掉小数尾零**（`1.0000` → `1`，`3.140` → `3.14`）。
- 内部用 `uint32_t` limb，小端存。

## 已知边界

- 除法是 **Knuth D**（除数 1 limb 走硬件除法快路），比逐位长除快 35~38×。
- **乘法用的是 Karatsuba**（`KARA_THRESHOLD = 32` 起切换，64 limb 以下走学校算法）。
  - 实测见下表，1024 limb 时 2.36×
  - 对照跑法：`gcc -std=c99 -O2 -DKARA_THRESHOLD=100000 -I include src/bignum.c tests/bench.c`
  - 递归用栈上临时区（每层 3 个 ZBUF 数组），深度 = log2(n/64)，不碰堆
- 内部临时缓冲：`bignum_mul` 的中转区 2048 limb（支持 1024×1024 limb 相乘 ≈ 33000 位）；`bignum_to_str` 的临时区 2048 limb / 8192 位十进制。加减、除法仍是 512 limb 的上限。
- 矩阵上限 16×16，多项式上限 64 项，都是编译期常量。
- `bigmat_det` 用无除法消元，结果是**精确值**；`bigmat_inv` 仍是浮点近似。
- 不支持科学计数法输入（`1e5` 这种）。
- 适配层是薄糖，不新增算法；`bigint.hpp` / `qbigint.hpp` 用 `new[]` 兜缓冲（它们面向 PC，不是嵌入式那档）。嵌入式请用 `bignum_embedded.h`，那条路实测零堆分配。
- Qt 适配层 16 位 `QChar` 与 `bignum_to_str` 的 `char*` 之间经 UTF-8 中转，**不要**把 `QString::utf16()` 直接塞进去。

## 许可

MIT
