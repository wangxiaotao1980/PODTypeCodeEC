/***************************************************************************************************************************************************************
 * @file    IsFixedArrayTest.cpp 2026-12-12 17:49:05
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"
#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 1. 正向测试：std::array 与 C 风格定长原生数组
TEST(IsFixedArrayTest, PositiveFixedArrays)
{
    // std::array（含常规、嵌套、零长度及 const/volatile 修饰）
    static_assert(is_fixed_array_v<std::array<int, 4>>);
    static_assert(is_fixed_array_v<const std::array<uint8_t, 16>>);
    static_assert(is_fixed_array_v<volatile std::array<double, 2>>);
    static_assert(is_fixed_array_v<std::array<char, 0>>);
    static_assert(is_fixed_array_v<std::array<std::array<int, 2>, 3>>);

    // C 风格定长原生数组（含一维、多维、const 修饰）
    static_assert(is_fixed_array_v<int[4]>);
    static_assert(is_fixed_array_v<const char[32]>);
    static_assert(is_fixed_array_v<uint16_t[2][3]>);

    // 验证 Concept 约束
    static_assert(FixedArray<std::array<int, 8>>);
    static_assert(FixedArray<int[8]>);

    SUCCEED();
}

// 2. 负向测试：指针、动态容器、视图、引用及无界数组均应返回 false
TEST(IsFixedArrayTest, NegativeNonFixedArrays)
{
    // 基础标量与结构体
    static_assert(!is_fixed_array_v<int>);
    static_assert(!is_fixed_array_v<double>);
    struct Dummy
    {
        int a[4];
    };
    static_assert(!is_fixed_array_v<Dummy>);

    // 指针（数组退化后的类型必须返回 false）
    static_assert(!is_fixed_array_v<int*>);
    static_assert(!is_fixed_array_v<const char*>);
    static_assert(!is_fixed_array_v<std::array<int, 4>*>);

    // 引用类型（若需支持引用，调用侧应先 remove_cvref_t）
    static_assert(!is_fixed_array_v<int(&)[4]>);
    static_assert(!is_fixed_array_v<std::array<int, 4>&>);

    // 无界不完整数组、动态容器与视图
    static_assert(!is_fixed_array_v<int[]>);
    static_assert(!is_fixed_array_v<std::vector<int>>);
    static_assert(!is_fixed_array_v<std::string>);
    static_assert(!is_fixed_array_v<std::span<int, 4>>); // std::span 是非拥有视图而非数组实体

    static_assert(!FixedArray<std::vector<int>>);
    static_assert(!FixedArray<int*>);

    SUCCEED();
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
