/***************************************************************************************************************************************************************
 * @file    ArrayTraitsTest.cpp 2026-12-12 17:47:20
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PODTypeCodeEC.hpp"
#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    // 辅助概念：检测类型是否能成功实例化 ArrayTraits
    template <typename T>
    concept HasArrayTraits = requires {
        typename ArrayTraits<T>::value_type;
        ArrayTraits<T>::count;
    };
}

// 1. std::array 正向萃取测试（含常规、嵌套、零长度及 const 修饰）
TEST(ArrayTraitsTest, StdArrayTraits)
{
    using ArrTraits = ArrayTraits<std::array<uint32_t, 5>>;
    static_assert(std::is_same_v<ArrTraits::value_type, uint32_t>);
    static_assert(ArrTraits::count == 5);

    // const std::array 测试
    using ConstArrTraits = ArrayTraits<const std::array<int16_t, 3>>;
    static_assert(std::is_same_v<ConstArrTraits::value_type, const int16_t>);
    static_assert(ConstArrTraits::count == 3);

    // 零长度 std::array<T, 0> 测试
    using EmptyArrTraits = ArrayTraits<std::array<std::byte, 0>>;
    static_assert(std::is_same_v<EmptyArrTraits::value_type, std::byte>);
    static_assert(EmptyArrTraits::count == 0);

    SUCCEED();
}

// 2. C 风格原生数组 T[N] 正向萃取测试
TEST(ArrayTraitsTest, CStyleArrayTraits)
{
    using RawTraits = ArrayTraits<char[16]>;
    static_assert(std::is_same_v<RawTraits::value_type, char>);
    static_assert(RawTraits::count == 16);

    // const 原生数组测试
    using ConstRawTraits = ArrayTraits<const double[4]>;
    static_assert(std::is_same_v<ConstRawTraits::value_type, const double>);
    static_assert(ConstRawTraits::count == 4);

    // 二维原生数组测试（外层维度萃取）
    using MatrixTraits = ArrayTraits<int[3][4]>;
    static_assert(std::is_same_v<MatrixTraits::value_type, int[4]>);
    static_assert(MatrixTraits::count == 3);

    SUCCEED();
}

// 3. 负向拦截测试（确保指针、动态容器、无界数组、标量均被拒绝）
TEST(ArrayTraitsTest, NonFixedArraysRejected)
{
    static_assert(!HasArrayTraits<int>);
    static_assert(!HasArrayTraits<int*>);
    static_assert(!HasArrayTraits<const char*>);
    static_assert(!HasArrayTraits<int[]>);               // 无界不完整数组类型
    static_assert(!HasArrayTraits<std::vector<int>>);    // 动态容器

    // WireArray 概念验证
    static_assert(WireArray<uint8_t[8]>);
    static_assert(WireArray<std::array<uint8_t, 8>>);
    static_assert(WireArray<const std::array<uint8_t, 8>&>);
    static_assert(!WireArray<std::vector<uint8_t>>);
    static_assert(!WireArray<uint8_t*>);

    SUCCEED();
}

double dot_product(const std::vector<double>& a, const std::vector<double>& b);

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
