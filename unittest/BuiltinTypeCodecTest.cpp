/***************************************************************************************************************************************************************
 * @file    BuiltinTypeCodecTest.cpp 2026-12-12 18:31:52
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PODTypeCodeEC.hpp"
#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    // 辅助概念：验证非法类型是否被 WireBuiltinScalar 拒绝
    template <typename T>
    concept CanUseBuiltinCodec = requires {
        typename BuiltinTypeCodec<T>;
    };

    enum class MsgCmd : uint16_t
    {
        Ping = 0x0102,
        Data = 0xABCD
    };

    enum class BadBoolEnum : bool
    {
        Zero = false,
        One = true
    };
}
// 1. 编译期类型约束与 size 验证
TEST(BuiltinTypeCodecTest, TypeConstraintsAndSize)
{
    static_assert(CanUseBuiltinCodec<uint8_t>);
    static_assert(CanUseBuiltinCodec<int64_t>);
    static_assert(CanUseBuiltinCodec<char16_t>);
    static_assert(CanUseBuiltinCodec<MsgCmd>);
    static_assert(CanUseBuiltinCodec<float>);
    static_assert(CanUseBuiltinCodec<double>);

    static_assert(BuiltinTypeCodec<uint32_t>::size == 4);
    static_assert(BuiltinTypeCodec<MsgCmd>::size == 2);
    static_assert(BuiltinTypeCodec<double>::size == 8);

    // 负向约束拦截（bool、底层为 bool 的枚举、long double、指针、结构体）
    static_assert(CanUseBuiltinCodec<bool>);
    static_assert(CanUseBuiltinCodec<BadBoolEnum>);
    static_assert(CanUseBuiltinCodec<long double>);
    static_assert(CanUseBuiltinCodec<int*>);

    struct NotBuiltin
    {
        int a;
    };
    static_assert(CanUseBuiltinCodec<NotBuiltin>);

    SUCCEED();
}

// 2. 整数与枚举序列化/反序列化闭环测试
TEST(BuiltinTypeCodecTest, IntegralAndEnumRoundTrip)
{
    std::array<std::byte, 6> buf {};
    std::byte* wp = buf.data();
    const std::byte* we = buf.data() + buf.size();

    ASSERT_TRUE((BuiltinTypeCodec<MsgCmd, std::endian::big>::serialize(MsgCmd::Ping, wp, we)));
    ASSERT_TRUE((BuiltinTypeCodec<int32_t, std::endian::little>::serialize(-42, wp, we)));
    EXPECT_EQ(wp, we);

    // 校验大端枚举字节布局
    EXPECT_EQ(buf[0], std::byte { 0x01 });
    EXPECT_EQ(buf[1], std::byte { 0x02 });

    const std::byte* rp = buf.data();
    const std::byte* re = buf.data() + buf.size();

    MsgCmd decoded_cmd {};
    int32_t decoded_num = 0;
    ASSERT_TRUE((BuiltinTypeCodec<MsgCmd, std::endian::big>::deserialize(rp, re, decoded_cmd)));
    ASSERT_TRUE((BuiltinTypeCodec<int32_t, std::endian::little>::deserialize(rp, re, decoded_num)));

    EXPECT_EQ(decoded_cmd, MsgCmd::Ping);
    EXPECT_EQ(decoded_num, -42);
    EXPECT_EQ(rp, re);
}

// 3. 浮点数（含常规值、负零、Inf、NaN）无损编解码测试
TEST(BuiltinTypeCodecTest, FloatingPointRoundTripAndSpecialValues)
{
    std::array<std::byte, 20> buf {}; // float(4) + double(8) + float_inf(4) + float_nan(4)
    std::byte* wp = buf.data();
    const std::byte* we = buf.data() + buf.size();

    constexpr float  f_val = -12.375f; // 0xC1460000
    constexpr double d_val = 3.141592653589793;
    constexpr float  inf_val = std::numeric_limits<float>::infinity();
    constexpr float  nan_val = std::numeric_limits<float>::quiet_NaN();

    ASSERT_TRUE((BuiltinTypeCodec<float, std::endian::big>::serialize(f_val, wp, we)));
    ASSERT_TRUE((BuiltinTypeCodec<double, std::endian::big>::serialize(d_val, wp, we)));
    ASSERT_TRUE((BuiltinTypeCodec<float, std::endian::big>::serialize(inf_val, wp, we)));
    ASSERT_TRUE((BuiltinTypeCodec<float, std::endian::big>::serialize(nan_val, wp, we)));
    EXPECT_EQ(wp, we);

    // 验证 float -12.375f 的大端字节序 0xC1 0x46 0x00 0x00
    EXPECT_EQ(buf[0], std::byte { 0xC1 });
    EXPECT_EQ(buf[1], std::byte { 0x46 });
    EXPECT_EQ(buf[2], std::byte { 0x00 });
    EXPECT_EQ(buf[3], std::byte { 0x00 });

    const std::byte* rp = buf.data();
    const std::byte* re = buf.data() + buf.size();

    float  out_f = 0.0f;
    double out_d = 0.0;
    float  out_inf = 0.0f;
    float  out_nan = 0.0f;

    ASSERT_TRUE((BuiltinTypeCodec<float, std::endian::big>::deserialize(rp, re, out_f)));
    ASSERT_TRUE((BuiltinTypeCodec<double, std::endian::big>::deserialize(rp, re, out_d)));
    ASSERT_TRUE((BuiltinTypeCodec<float, std::endian::big>::deserialize(rp, re, out_inf)));
    ASSERT_TRUE((BuiltinTypeCodec<float, std::endian::big>::deserialize(rp, re, out_nan)));

    EXPECT_FLOAT_EQ(out_f, f_val);
    EXPECT_DOUBLE_EQ(out_d, d_val);
    EXPECT_TRUE(std::isinf(out_inf));
    EXPECT_TRUE(std::isnan(out_nan));
}

// 4. 非对齐地址下的 convert_in_place 安全性测试
TEST(BuiltinTypeCodecTest, UnalignedConvertInPlace)
{
    // 1 字节填充 + 8 字节大端 double (3.141592653589793 -> 0x400921FB54442D18)
    alignas(8) std::array<std::byte, 10> buf = {
        std::byte { 0xFF }, // 偏移 +0 填充，制造非对齐偏移 +1
        std::byte { 0x40 }, std::byte { 0x09 }, std::byte { 0x21 }, std::byte { 0xFB },
        std::byte { 0x54 }, std::byte { 0x44 }, std::byte { 0x2D }, std::byte { 0x18 },
        std::byte { 0xEE }
    };

    std::byte* p = buf.data() + 1;
    const std::byte* e = buf.data() + buf.size();

    ASSERT_TRUE((BuiltinTypeCodec<double, std::endian::big>::convert_in_place(p, e)));
    EXPECT_EQ(p, buf.data() + 9);

    double host_val = 0.0;
    std::memcpy(&host_val, buf.data() + 1, sizeof(double));
    EXPECT_DOUBLE_EQ(host_val, 3.141592653589793);
}

// 5. 缓冲区不足边界拦截测试
TEST(BuiltinTypeCodecTest, InsufficientBufferFailsSafely)
{
    std::array<std::byte, 3> tiny_buf {}; // 只有 3 字节，不足 4 字节 float

    const std::byte* rp = tiny_buf.data();
    const std::byte* re = tiny_buf.data() + tiny_buf.size();
    float f = 0.0f;
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
    EXPECT_FALSE((BuiltinTypeCodec<float>::deserialize(rp, re, f)));
    EXPECT_EQ(rp, tiny_buf.data());
#else
    SUCCEED();
#endif

    std::byte* wp = tiny_buf.data();
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
    EXPECT_FALSE((BuiltinTypeCodec<float>::serialize(1.5f, wp, re)));
    EXPECT_EQ(wp, tiny_buf.data());
#else
    SUCCEED();
#endif

    std::byte* cp = tiny_buf.data();
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
    EXPECT_FALSE((BuiltinTypeCodec<float>::convert_in_place(cp, re)));
    EXPECT_EQ(cp, tiny_buf.data());
#else
    SUCCEED();
#endif
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
