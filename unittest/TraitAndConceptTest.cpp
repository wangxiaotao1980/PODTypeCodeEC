/***************************************************************************************************************************************************************
 * @file    TraitAndConceptTest.cpp 2026-12-20 20:50:52
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "CodeECBasic.hpp"
#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    // 辅助概念：检测类型是否能成功实例化 ArrayTraits
    template <typename T>
    concept HasArrayTraits = requires
    {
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
    {
        using RawTraits = ArrayTraits<char[16]>;
        static_assert(std::is_same_v<RawTraits::value_type, char>);
        static_assert(RawTraits::count == 16);
    }

    {
        using HalfTraits = ArrayTraits<char[]>;
        static_assert(std::is_same_v<HalfTraits::value_type, char>);
        static_assert(HalfTraits::count == 0);
    }

    {
        // const 原生数组测试
        using ConstRawTraits = ArrayTraits<const double[4]>;
        static_assert(std::is_same_v<ConstRawTraits::value_type, const double>);
        static_assert(ConstRawTraits::count == 4);
    }
    {
        // 二维原生数组测试（外层维度萃取）
        using MatrixTraits = ArrayTraits<int[3][4]>;
        static_assert(std::is_same_v<MatrixTraits::value_type, int[4]>);
        static_assert(MatrixTraits::count == 3);
    }

    SUCCEED();
}

// 3. 负向拦截测试（确保指针、动态容器、无界数组、标量均被拒绝）
TEST(ArrayTraitsTest, NonFixedArraysRejected)
{
    static_assert(!HasArrayTraits<int>);
    static_assert(!HasArrayTraits<int*>);
    static_assert(!HasArrayTraits<const char*>);

    static_assert(!HasArrayTraits<std::vector<int>>);    // 动态容器

    // WireArray 概念验证

    static_assert(HasArrayTraits<int[]>);               // 无界不完整数组类型

    static_assert(WireArray<uint8_t[8]>);
    static_assert(WireArray<std::array<uint8_t, 8>>);
    static_assert(!WireArray<const std::array<uint8_t, 8>&>);
    static_assert(!WireArray<std::vector<uint8_t>>);
    static_assert(!WireArray<uint8_t*>);

    SUCCEED();
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 辅助概念：检测类型是否能成功实例化 MemberTraits
namespace
{
    template <typename T>
    concept HasMemberTraits = requires
    {
        typename MemberTraits<T>::class_type;
        typename MemberTraits<T>::member_type;
    };

    struct SamplePacket
    {
        uint8_t        version;
        const uint16_t magic;
        int64_t        timestamp;
        int            arr[4];

        static void reset()
        {}
    };
}

// 1. 常规数据成员指针萃取测试
TEST(MemberTraitsTest, DataMemberPointers)
{
    using VersionTraits = MemberTraits<decltype(&SamplePacket::version)>;
    static_assert(std::is_same_v<VersionTraits::class_type, SamplePacket>);
    static_assert(std::is_same_v<VersionTraits::member_type, uint8_t>);

    using TimestampTraits = MemberTraits<decltype(&SamplePacket::timestamp)>;
    static_assert(std::is_same_v<TimestampTraits::class_type, SamplePacket>);
    static_assert(std::is_same_v<TimestampTraits::member_type, int64_t>);

    // 数组成员指针测试
    using ArrayTraits = MemberTraits<decltype(&SamplePacket::arr)>;
    static_assert(std::is_same_v<ArrayTraits::class_type, SamplePacket>);
    static_assert(std::is_same_v<ArrayTraits::member_type, int[4]>);

    SUCCEED();
}

// 2. const 成员与便捷别名（_t）测试（含带 const 修饰的成员指针变量）
TEST(MemberTraitsTest, ConstMembersAndAliases)
{
    // 成员本身是 const
    using MagicTraits = MemberTraits<decltype(&SamplePacket::magic)>;
    static_assert(std::is_same_v<MagicTraits::class_type, SamplePacket>);
    static_assert(std::is_same_v<MagicTraits::member_type, const uint16_t>);

    // 成员指针变量本身带有 const / 引用修饰
    constexpr auto ptr = &SamplePacket::timestamp;
    static_assert(std::is_same_v<MemberTraits<std::remove_cvref_t<decltype(ptr)>>::class_type, SamplePacket>);
    static_assert(std::is_same_v<MemberTraits<std::remove_cvref_t<decltype(ptr)>>::member_type, int64_t>);
}

// 3. 负向约束测试：非成员指针与成员函数指针均应被拦截
TEST(MemberTraitsTest, InvalidTypesRejected)
{
    static_assert(!HasMemberTraits<int>);
    static_assert(!HasMemberTraits<int*>);
    static_assert(!HasMemberTraits<SamplePacket>);
    static_assert(!HasMemberTraits<SamplePacket*>);

    // 成员函数指针应被 (!std::is_function_v<Member>) 排除
    static_assert(!HasMemberTraits<decltype(&SamplePacket::reset)>);

    SUCCEED();
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 辅助概念：检测类型是否能成功实例化 FloatBitsTraits
template <typename T>
concept HasFloatBitsTraits = requires
{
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
    static_assert(std::is_same_v<FloatBitsTraits<std::remove_cv_t<float>>::type, std::uint32_t>);
    static_assert(std::is_same_v<FloatBitsTraits<std::remove_cv_t<const float>>::type, std::uint32_t>);
    static_assert(std::is_same_v<FloatBitsTraits<std::remove_cv_t<const volatile double>>::type, std::uint64_t>);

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

    SUCCEED();
}

// 3. 配合 std::bit_cast 验证 IEEE 754 比特位无损往返转换
TEST(FloatBitsTraitsTest, BitCastRoundTrip)
{
    constexpr float f_orig = -12.375f; // IEEE 754 Hex: 0xC1460000
    constexpr auto  f_bits = std::bit_cast<FloatBitsTraits<std::remove_cv_t<float>>::type>(f_orig);
    static_assert(f_bits == 0xC1460000u);
    constexpr float f_restored = std::bit_cast<float>(f_bits);
    EXPECT_FLOAT_EQ(f_restored, f_orig);

    constexpr double d_orig = 3.141592653589793; // IEEE 754 Hex: 0x400921FB54442D18
    constexpr auto   d_bits = std::bit_cast<FloatBitsTraits<std::remove_cv_t<double>>::type>(d_orig);
    static_assert(d_bits == 0x400921FB54442D18ULL);
    constexpr double d_restored = std::bit_cast<double>(d_bits);
    EXPECT_DOUBLE_EQ(d_restored, d_orig);
}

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
    constexpr uint8_t  u8  = byte_swap_integral(uint8_t { 0xAB });
    constexpr uint16_t u16 = byte_swap_integral(uint16_t { 0x1234 });
    constexpr uint32_t u32 = byte_swap_integral(uint32_t { 0x12345678 });
    constexpr uint64_t u64 = byte_swap_integral(uint64_t { 0x0123456789ABCDEFULL });

    static_assert(u8 == 0xAB);
    static_assert(u16 == 0x3412);
    static_assert(u32 == 0x78563412);
    static_assert(u64 == 0xEFCDAB8967452301ULL);

    constexpr int32_t i32 = byte_swap_integral(static_cast<int32_t>(0x80000001));
    static_assert(i32 == 0x01000080);
}

// 3. 运行期 1 字节类型测试（验证编译器内置指令路径）
TEST(ByteSwapIntegralTest, Runtime8Bit)
{
    const volatile uint8_t u8 = 0x5A; // 使用 volatile 强制走运行期路径
    ASSERT_EQ(byte_swap_integral(u8), 0x5A);

    const volatile int8_t i8 = -42;
    ASSERT_EQ(byte_swap_integral(i8), -42);
}

// 4. 运行期 2 字节类型测试（含 uint16_t, int16_t, char16_t）
TEST(ByteSwapIntegralTest, Runtime16Bit)
{
    volatile uint16_t u16 = 0x0001;
    ASSERT_EQ(byte_swap_integral(u16), 0x0100);

    u16 = 0xABCD;
    ASSERT_EQ(byte_swap_integral(u16), 0xCDAB);

    // 负数边界测试
    const volatile int16_t i16 = static_cast<int16_t>(0x8001);
    ASSERT_EQ(byte_swap_integral(i16), static_cast<int16_t>(0x0180));

    // char16_t 测试（例如 UTF-16 BOM 0xFEFF <-> 0xFFFE）
    const volatile char16_t bom = u'\uFEFF';
    ASSERT_EQ(byte_swap_integral(bom), static_cast<char16_t>(0xFFFE));
}

// 5. 运行期 4 字节类型测试（含 uint32_t, int32_t, char32_t）
TEST(ByteSwapIntegralTest, Runtime32Bit)
{
    const volatile uint32_t u32 = 0x12345678u;
    ASSERT_EQ(byte_swap_integral(u32), 0x78563412u);

    volatile int32_t i32 = -1; // 0xFFFFFFFF 翻转后仍为 -1
    ASSERT_EQ(byte_swap_integral(i32), -1);

    i32 = std::numeric_limits<int32_t>::min(); // 0x80000000 -> 0x00000080 (128)
    ASSERT_EQ(byte_swap_integral(i32), 0x00000080);

    const volatile char32_t c32 = U'\U0001F600'; // 0x0001F600 -> 0x00F60100
    ASSERT_EQ(byte_swap_integral(c32), static_cast<char32_t>(0x00F60100));
}

// 6. 运行期 8 字节类型测试
TEST(ByteSwapIntegralTest, Runtime64Bit)
{
    volatile uint64_t u64 = 0x0000000012345678ULL;
    ASSERT_EQ(byte_swap_integral(u64), 0x7856341200000000ULL);

    u64 = 0x0102030405060708ULL;
    ASSERT_EQ(byte_swap_integral(u64), 0x0807060504030201ULL);

    const volatile int64_t i64 = std::numeric_limits<int64_t>::min(); // 0x8000000000000000 -> 0x80 (128)
    ASSERT_EQ(byte_swap_integral(i64), 0x80LL);
}

// 7. 对称性（幂等还原）测试：连续两次 byte_swap 必须等于原值
TEST(ByteSwapIntegralTest, RoundTripSymmetry)
{
    const uint64_t orig    = 0xDEADBEEFCAFEBABEULL;
    const uint64_t swapped = byte_swap_integral(orig);
    ASSERT_NE(orig, swapped);
    ASSERT_EQ(byte_swap_integral(swapped), orig);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 1. 大端序（网络序）写入及字节布局与游标推进测试
TEST(WriteIntegralTest, WriteBigEndian)
{
    std::array<std::byte, 15> buf {};

    std::span<std::byte> sp { buf };



    write_integral_to_memory<std::endian::big>(uint8_t { 0x12 }, sp);
    EXPECT_EQ(sp.data(), buf.data() + 1);

    write_integral_to_memory<std::endian::big>(uint16_t { 0x3456 }, sp);
    EXPECT_EQ(sp.data(), buf.data() + 3);

    write_integral_to_memory<std::endian::big>(uint32_t { 0x789ABCDEu }, sp);
    EXPECT_EQ(sp.data(), buf.data() + 7);

    write_integral_to_memory<std::endian::big>(uint64_t { 0x0102030405060708ULL }, sp);
    EXPECT_EQ(sp.data(), buf.data() + buf.size());

    constexpr std::array<uint8_t, 15> expected = {
                0x12,
                0x34, 0x56,
                0x78, 0x9A, 0xBC, 0xDE,
                0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08
            };
    for (std::size_t i = 0; i < buf.size(); ++i)
    {
        EXPECT_EQ(buf[i], std::byte { expected[i] }) << "Mismatch at index " << i;
    }
}

// 2. 小端序写入及字节布局测试
TEST(WriteIntegralTest, WriteLittleEndian)
{
    std::array<std::byte, 14> buf {};
    std::span<std::byte> sp { buf };

    write_integral_to_memory<std::endian::little>(uint16_t { 0x1234 }, sp);
    write_integral_to_memory<std::endian::little>(uint32_t { 0x12345678u }, sp);
    write_integral_to_memory<std::endian::little>(uint64_t { 0x0123456789ABCDEFULL }, sp);

    EXPECT_EQ(sp.data(), buf.data() + buf.size());

    constexpr std::array<uint8_t, 14> expected = {
                0x34, 0x12,
                0x78, 0x56, 0x34, 0x12,
                0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01
            };
    for (std::size_t i = 0; i < buf.size(); ++i)
    {
        EXPECT_EQ(buf[i], std::byte { expected[i] }) << "Mismatch at index " << i;
    }
}

// 3. 有符号负数补码写入测试
TEST(WriteIntegralTest, SignedNegativeValues)
{
    std::array<std::byte, 6> buf {};
    std::span<std::byte> sp { buf };

    write_integral_to_memory<std::endian::big>(int16_t { -2 }, sp);       // 0xFF, 0xFE
    write_integral_to_memory<std::endian::big>(int32_t { -100000 }, sp);  // 0xFF, 0xFE, 0x79, 0x60

    EXPECT_EQ(buf[0], std::byte { 0xFF });
    EXPECT_EQ(buf[1], std::byte { 0xFE });
    EXPECT_EQ(buf[2], std::byte { 0xFF });
    EXPECT_EQ(buf[3], std::byte { 0xFE });
    EXPECT_EQ(buf[4], std::byte { 0x79 });
    EXPECT_EQ(buf[5], std::byte { 0x60 });
}

// 4. 非对齐（Unaligned）内存偏移写入安全性测试
TEST(WriteIntegralTest, UnalignedMemoryAccess)
{
    alignas(8) std::array<std::byte, 16> buf {};
    std::span<std::byte> sp { buf };
    sp = sp.subspan(1);

    write_integral_to_memory<std::endian::big>(uint64_t { 0x0000'0000'1234'5678ULL }, sp);

    EXPECT_EQ(sp.data(), buf.data() + 9);
    EXPECT_EQ(buf[0], std::byte { 0x00 }); // 前一字节未被破坏
    EXPECT_EQ(buf[1], std::byte { 0x00 });
    EXPECT_EQ(buf[5], std::byte { 0x12 });
    EXPECT_EQ(buf[8], std::byte { 0x78 });
}

// 5. 端到端闭环测试（Round-Trip）：write_integral_to_memory 序列化后用 read_integral_from_memory 还原
TEST(WriteIntegralTest, EncodeDecodeRoundTrip)
{
    std::array<std::byte, 15> wire_buf {};

    // 发送端打包
    {
        std::span<std::byte> sp { wire_buf };

        ASSERT_TRUE(wire_has_bytes(sp, 1 + 2 + 4 + 8));

        write_integral_to_memory<std::endian::big>(uint8_t { 0x07  }, sp);
        write_integral_to_memory<std::endian::big>(int16_t { -1234 }, sp);
        write_integral_to_memory<std::endian::little>(uint32_t { 0xDEADBEEFu }, sp);
        write_integral_to_memory<std::endian::big>(int64_t { -987654321012345LL }, sp);
        EXPECT_EQ(0, sp.size_bytes());
    }

    // 接收端解包
    {
        std::span<const std::byte> sp { wire_buf };
        ASSERT_TRUE(wire_has_bytes(sp, 1 + 2 + 4 + 8));

        uint8_t  v1 = 0;
        int16_t  v2 = 0;
        uint32_t v3 = 0;
        int64_t  v4 = 0;

        read_integral_from_memory<std::endian::big>(sp, v1);
        read_integral_from_memory<std::endian::big>(sp, v2);
        read_integral_from_memory<std::endian::little>(sp, v3);
        read_integral_from_memory<std::endian::big>(sp, v4);

        EXPECT_EQ(v1, 0x07);
        EXPECT_EQ(v2, -1234);
        EXPECT_EQ(v3, 0xDEADBEEFu);
        EXPECT_EQ(v4, -987654321012345LL);
        EXPECT_EQ(0, sp.size_bytes());
    }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    // 辅助工具：构造测试字节数组
    template <typename... Bytes>
    constexpr auto make_bytes(Bytes... b)
    {
        return std::array<std::byte, sizeof...(Bytes)> { static_cast<std::byte>(b)... };
    }
}

// 1. 大端序（网络序）读取及游标推进测试
TEST(ReadIntegralTest, ReadBigEndian)
{
    constexpr std::array<std::byte, 15> buf = make_bytes(
                                                         0x12,                                           // uint8_t  : 0x12
                                                         0x34, 0x56,                                     // uint16_t : 0x3456
                                                         0x78, 0x9A, 0xBC, 0xDE,                         // uint32_t : 0x789ABCDE
                                                         0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08  // uint64_t : 0x0102030405060708
                                                        );

    std::span<const std::byte> sp { buf };

    uint8_t u8 = 0;
    read_integral_from_memory<std::endian::big>(sp, u8);
    EXPECT_EQ(u8, 0x12);
    EXPECT_EQ(sp.data(), buf.data() + 1);

    uint16_t u16 = 0;
    read_integral_from_memory<std::endian::big>(sp, u16);
    EXPECT_EQ(u16, 0x3456);
    EXPECT_EQ(sp.data(), buf.data() + 3);

    uint32_t u32 = 0;
    read_integral_from_memory<std::endian::big>(sp, u32);
    EXPECT_EQ(u32, 0x789ABCDEu);
    EXPECT_EQ(sp.data(), buf.data() + 7);

    uint64_t u64 = 0;
    read_integral_from_memory<std::endian::big>(sp, u64);
    EXPECT_EQ(u64, 0x0102030405060708ULL);
    EXPECT_EQ(sp.data(), buf.data() + buf.size());
}

// 2. 小端序读取及游标推进测试
TEST(ReadIntegralTest, ReadLittleEndian)
{
    constexpr auto buf = make_bytes(
                                    0x34, 0x12,                                     // uint16_t : 0x1234
                                    0x78, 0x56, 0x34, 0x12,                         // uint32_t : 0x12345678
                                    0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01  // uint64_t : 0x0123456789ABCDEF
                                   );

    std::span<const std::byte> sp { buf };

    uint16_t u16 = 0;
    read_integral_from_memory<std::endian::little>(sp, u16);
    EXPECT_EQ(u16, 0x1234);

    uint32_t u32 = 0;
    read_integral_from_memory<std::endian::little>(sp, u32);
    EXPECT_EQ(u32, 0x12345678u);

    uint64_t u64 = 0;
    read_integral_from_memory<std::endian::little>(sp, u64);
    EXPECT_EQ(u64, 0x0123456789ABCDEFULL);

    EXPECT_EQ(sp.data(), buf.data() + buf.size());
}

// 3. 有符号负数补码读取测试
TEST(ReadIntegralTest, SignedNegativeValues)
{
    // 大端表示：int16_t(-2 = 0xFFFE), int32_t(-100000 = 0xFFFE7960)
    constexpr auto buf = make_bytes(
                                    0xFF, 0xFE,
                                    0xFF, 0xFE, 0x79, 0x60
                                   );

    std::span<const std::byte> sp { buf };

    int16_t i16 = 0;
    read_integral_from_memory<std::endian::big>(sp, i16);
    EXPECT_EQ(i16, -2);

    int32_t i32 = 0;
    read_integral_from_memory<std::endian::big>(sp, i32);
    EXPECT_EQ(i32, -100000);
}

// 4. 非对齐（Unaligned）内存地址读取安全性测试
TEST(ReadIntegralTest, UnalignedMemoryAccess)
{
    // 故意构造大于 8 字节的缓冲区，并从奇数地址偏移 +1、+3 开始读取 64 位整数
    alignas(8) constexpr auto buf = make_bytes(
                                               0xAA,                                           // 1 字节填充，制造非对齐偏移
                                               0x00, 0x00, 0x00, 0x00, 0x12, 0x34, 0x56, 0x78, // 偏移 +1 处的 64 位大端数
                                               0xBB, 0xCC                                      // 尾部填充
                                              );
    std::span<const std::byte> sp { buf };
    sp = sp.subspan(1); // 刻意破坏 8 字节内存对齐
    uint64_t         val = 0;
    read_integral_from_memory<std::endian::big>(sp, val);

    EXPECT_EQ(val, 0x0000000012345678ULL);
    EXPECT_EQ(sp.data(), buf.data() + 9);
}

// 5. 端到端组合测试：配合 wire_has_bytes 模拟真实协议解包
TEST(ReadIntegralTest, CombinedWithWireHasBytes)
{
    // 模拟协议格式：[1B version] + [2B msg_id (BE)] + [4B timestamp (LE)]
    constexpr std::array<std::byte, 7> packet = make_bytes(
                                                           0x01,                   // version = 1
                                                           0x00, 0x2A,             // msg_id  = 42 (Big-Endian)
                                                           0x40, 0xE2, 0x01, 0x00  // ts      = 123456 (Little-Endian, 0x0001E240)
                                                          );

    std::span<const std::byte> sp { packet };

    ASSERT_TRUE(wire_has_bytes(sp, 1 + 2 + 4));

    uint8_t  version   = 0;
    uint16_t msg_id    = 0;
    uint32_t timestamp = 0;

    read_integral_from_memory<std::endian::big>(sp, version);
    read_integral_from_memory<std::endian::big>(sp, msg_id);
    read_integral_from_memory<std::endian::little>(sp, timestamp);

    EXPECT_EQ(version, 1);
    EXPECT_EQ(msg_id, 42);
    EXPECT_EQ(timestamp, 123456u);
    EXPECT_EQ(0, sp.size_bytes());
    EXPECT_FALSE(wire_has_bytes(sp, 1)); // 验证缓冲区已完全消耗完毕
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
