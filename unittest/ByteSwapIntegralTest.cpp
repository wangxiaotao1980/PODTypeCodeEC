/***************************************************************************************************************************************************************
 * @file    ByteSwapIntegralTest.cpp 2026-12-12 16:40:52
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PODTypeCodeEC.hpp"
#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    template <typename T>
    concept CanByteSwap = requires(T v)
    {
        byte_swap_integral(v);
    };
}

TEST(ByteSwapIntegralTest, ConceptConstraints)
{
    // 合法的整数类型
    static_assert(CanByteSwap<int8_t>);
    static_assert(CanByteSwap<uint8_t>);
    static_assert(CanByteSwap<int16_t>);
    static_assert(CanByteSwap<uint16_t>);
    static_assert(CanByteSwap<int32_t>);
    static_assert(CanByteSwap<uint32_t>);
    static_assert(CanByteSwap<int64_t>);
    static_assert(CanByteSwap<uint64_t>);

    // 合法的字符类型（满足 std::integral）
    static_assert(CanByteSwap<char>);
    static_assert(CanByteSwap<char16_t>);
    static_assert(CanByteSwap<char32_t>);

    // 非法类型（应被 WireInteger 拒绝）
    static_assert(!CanByteSwap<bool>);
    static_assert(!CanByteSwap<float>);
    static_assert(!CanByteSwap<double>);
    static_assert(!CanByteSwap<void*>);
    static_assert(!CanByteSwap<int*>);

    enum Color : uint32_t
    {
        Red = 1
    };
    static_assert(!CanByteSwap<Color>);
}

// 2. 编译期求值测试（验证 std::is_constant_evaluated() 的 true 分支）
TEST(ByteSwapIntegralTest, CompileTimeConstexprEvaluation)
{
    constexpr uint8_t  u8 = byte_swap_integral(uint8_t { 0xAB });
    constexpr uint16_t u16 = byte_swap_integral(uint16_t { 0x1234 });
    constexpr uint32_t u32 = byte_swap_integral(uint32_t { 0x12345678 });
    constexpr uint64_t u64 = byte_swap_integral(uint64_t { 0x0123456789ABCDEFULL });

    

    static_assert(u8 == 0xAB);
    static_assert(u16 == 0x3412);
    static_assert(u32 == 0x78563412);
    static_assert(u64 == 0xEFCDAB8967452301ULL);
    
    constexpr int32_t  i32 = byte_swap_integral(static_cast<int32_t>(0x80000001));
    static_assert(i32 == static_cast<int32_t>(0x01000080));
}

// 3. 运行期 1 字节类型测试（验证编译器内置指令路径）
TEST(ByteSwapIntegralTest, Runtime8Bit)
{
    volatile uint8_t u8 = 0x5A; // 使用 volatile 强制走运行期路径
    ASSERT_EQ(byte_swap_integral(static_cast<uint8_t>(u8)), 0x5A);

    volatile int8_t i8 = -42;
    ASSERT_EQ(byte_swap_integral(static_cast<int8_t>(i8)), -42);
}

// 4. 运行期 2 字节类型测试（含 uint16_t, int16_t, char16_t）
TEST(ByteSwapIntegralTest, Runtime16Bit)
{
    volatile uint16_t u16 = 0x0001;
    ASSERT_EQ(byte_swap_integral(static_cast<uint16_t>(u16)), 0x0100);

    u16 = 0xABCD;
    ASSERT_EQ(byte_swap_integral(static_cast<uint16_t>(u16)), 0xCDAB);

    // 负数边界测试
    volatile int16_t i16 = static_cast<int16_t>(0x8001);
    ASSERT_EQ(byte_swap_integral(static_cast<int16_t>(i16)), static_cast<int16_t>(0x0180));

    // char16_t 测试（例如 UTF-16 BOM 0xFEFF <-> 0xFFFE）
    volatile char16_t bom = u'\uFEFF';
    ASSERT_EQ(byte_swap_integral(static_cast<char16_t>(bom)), static_cast<char16_t>(0xFFFE));
}

// 5. 运行期 4 字节类型测试（含 uint32_t, int32_t, char32_t）
TEST(ByteSwapIntegralTest, Runtime32Bit)
{
    volatile uint32_t u32 = 0x12345678u;
    ASSERT_EQ(byte_swap_integral(static_cast<uint32_t>(u32)), 0x78563412u);

    volatile int32_t i32 = -1; // 0xFFFFFFFF 翻转后仍为 -1
    ASSERT_EQ(byte_swap_integral(static_cast<int32_t>(i32)), -1);

    i32 = std::numeric_limits<int32_t>::min(); // 0x80000000 -> 0x00000080 (128)
    ASSERT_EQ(byte_swap_integral(static_cast<int32_t>(i32)), 0x00000080);

    volatile char32_t c32 = U'\U0001F600'; // 0x0001F600 -> 0x00F60100
    ASSERT_EQ(byte_swap_integral(static_cast<char32_t>(c32)), static_cast<char32_t>(0x00F60100));
}

// 6. 运行期 8 字节类型测试
TEST(ByteSwapIntegralTest, Runtime64Bit)
{
    volatile uint64_t u64 = 0x0000000012345678ULL;
    ASSERT_EQ(byte_swap_integral(static_cast<uint64_t>(u64)), 0x7856341200000000ULL);

    u64 = 0x0102030405060708ULL;
    ASSERT_EQ(byte_swap_integral(static_cast<uint64_t>(u64)), 0x0807060504030201ULL);

    volatile int64_t i64 = std::numeric_limits<int64_t>::min(); // 0x8000000000000000 -> 0x80 (128)
    ASSERT_EQ(byte_swap_integral(static_cast<int64_t>(i64)), 0x80LL);
}

// 7. 对称性（幂等还原）测试：连续两次 byte_swap 必须等于原值
TEST(ByteSwapIntegralTest, RoundTripSymmetry)
{
    const uint64_t orig = 0xDEADBEEFCAFEBABEULL;
    const uint64_t swapped = byte_swap_integral(orig);
    ASSERT_NE(orig, swapped);
    ASSERT_EQ(byte_swap_integral(swapped), orig);
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
