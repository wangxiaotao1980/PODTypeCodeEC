/***************************************************************************************************************************************************************
 * @file    FloatBitsTraitsTest.cpp 2026-12-12 17:45:54
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 辅助概念：检测类型是否能成功实例化 FloatBitsTraits
template <typename T>
concept HasFloatBitsTraits = requires {
    typename FloatBitsTraits<T>::type;
};

// 1. 正向类型映射与大小校验测试
TEST(FloatBitsTraitsTest, SupportedTypesMapping)
{
    static_assert(std::is_same_v<FloatBitsTraits<float>::type, std::uint32_t>);
    static_assert(std::is_same_v<FloatBitsTraits<double>::type, std::uint64_t>);

    static_assert(sizeof(float) == sizeof(FloatBitsTraits<float>::type));
    static_assert(sizeof(double) == sizeof(FloatBitsTraits<double>::type));

    // 验证便捷别名 float_bits_t（含 const/volatile 修饰）
    static_assert(std::is_same_v<float_bits_t<float>, std::uint32_t>);
    static_assert(std::is_same_v<float_bits_t<const float>, std::uint32_t>);
    static_assert(std::is_same_v<float_bits_t<const volatile double>, std::uint64_t>);

    // 验证 WireFloat 概念
    static_assert(WireFloat<float>);
    static_assert(WireFloat<double>);
    static_assert(WireFloat<const double>);

    SUCCEED();
}

// 2. 负向拦截测试（确保整数、bool、long double 等类型无法匹配）
TEST(FloatBitsTraitsTest, UnsupportedTypesRejected)
{
    static_assert(!HasFloatBitsTraits<int>);
    static_assert(!HasFloatBitsTraits<uint32_t>);
    static_assert(!HasFloatBitsTraits<bool>);
    static_assert(!HasFloatBitsTraits<long double>); // 跨平台位宽不固定，应被拦截
    static_assert(!HasFloatBitsTraits<float*>);

    static_assert(!WireFloat<int>);
    static_assert(!WireFloat<long double>);

    SUCCEED();
}

// 3. 配合 std::bit_cast 验证 IEEE 754 比特位无损往返转换
TEST(FloatBitsTraitsTest, BitCastRoundTrip)
{
    constexpr float f_orig = -12.375f; // IEEE 754 Hex: 0xC1460000
    constexpr auto  f_bits = std::bit_cast<float_bits_t<float>>(f_orig);
    static_assert(f_bits == 0xC1460000u);
    constexpr float f_restored = std::bit_cast<float>(f_bits);
    EXPECT_FLOAT_EQ(f_restored, f_orig);

    constexpr double d_orig = 3.141592653589793; // IEEE 754 Hex: 0x400921FB54442D18
    constexpr auto   d_bits = std::bit_cast<float_bits_t<double>>(d_orig);
    static_assert(d_bits == 0x400921FB54442D18ULL);
    constexpr double d_restored = std::bit_cast<double>(d_bits);
    EXPECT_DOUBLE_EQ(d_restored, d_orig);
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
