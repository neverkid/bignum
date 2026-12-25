cmake_minimum_required(VERSION 3.10)
project(bignum C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(bignum STATIC
    src/bignum.c
    src/bigdec.c
    src/bigcomplex.c
    src/bigpoly.c
    src/bigmatrix.c
    src/bignum_embedded.c
)
target_include_directories(bignum PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

enable_testing()

# 五个核心模块（C99 编）
foreach(t test_bignum test_bigdec test_bigcomplex test_bigpoly test_bigmatrix test_mod test_prime)
    add_executable(${t} tests/${t}.c)
    target_link_libraries(${t} bignum)
    add_test(NAME ${t} COMMAND ${t})
endforeach()

# 嵌入式适配层：--wrap=malloc 验证零堆分配
add_executable(test_embedded tests/test_embedded.c)
target_link_libraries(test_embedded bignum)
target_link_options(test_embedded PRIVATE -Wl,--wrap=malloc)
add_test(NAME test_embedded COMMAND test_embedded)

# C++ 封装层
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_executable(test_bigint tests/test_bigint.cpp)
    target_link_libraries(test_bigint bignum)
    set_property(TARGET test_bigint PROPERTY CXX_STANDARD 11)
    add_test(NAME test_bigint COMMAND test_bigint)

    # Qt 适配层：找得到 Qt5 才编
    find_package(Qt5Core QUIET)
    if(Qt5Core_FOUND)
        add_executable(test_qbigint tests/test_qbigint.cpp)
        target_link_libraries(test_qbigint bignum Qt5::Core)
        add_test(NAME test_qbigint COMMAND test_qbigint)
    else()
        message(STATUS "Qt5Core not found - skipping test_qbigint")
    endif()
endif()

add_executable(test_div_big tests/test_div_big.c)
target_link_libraries(test_div_big bignum)

add_executable(test_kara_boundary tests/test_kara_boundary.c)
target_link_libraries(test_kara_boundary bignum)

add_executable(test_karatsuba tests/test_karatsuba.c)
target_link_libraries(test_karatsuba bignum)

add_executable(fuzz tests/fuzz.c)
target_link_libraries(fuzz bignum)

add_executable(example examples/example.c)
target_link_libraries(example bignum)
