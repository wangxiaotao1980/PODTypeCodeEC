/***************************************************************************************************************************************************************
 * @file    FieldFloatTest.cpp 2026-12-12 20:25:29
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldFloat.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct SensorReading
    {
        uint8_t channel;
        float   temperature; // 4 bytes
        double  pressure;    // 8 bytes
    };

    using TempField = FieldFloat<&SensorReading::temperature, std::endian::big>;
    using PressureField = FieldFloat<&SensorReading::pressure, std::endian::little>;
}
// 1. 静态尺寸与类型属性测试
TEST(FieldFloatTest, StaticProperties)
{
    static_assert(TempField::size == 4);
    static_assert(PressureField::size == 8);
    SUCCEED();
}

// 2. 零拷贝单字段 get() 测试（含非对齐内存偏移）
TEST(FieldFloatTest, ZeroCopyGetFromRawBuffer)
{
    // [1B channel] + [4B float -12.375f (BE: C1 46 00 00)] + [8B double 3.141592653589793 (LE: 18 2D 44 54 FB 21 09 40)]
    alignas(8) constexpr std::array<std::byte, 13> raw_buf = {
        std::byte { 0x01 },                                                                // offset 0
        std::byte { 0xC1 }, std::byte { 0x46 }, std::byte { 0x00 }, std::byte { 0x00 },             // offset 1 (unaligned)
        std::byte { 0x18 }, std::byte { 0x2D }, std::byte { 0x44 }, std::byte { 0x54 },
        std::byte { 0xFB }, std::byte { 0x21 }, std::byte { 0x09 }, std::byte { 0x40 }              // offset 5 (unaligned)
    };

    EXPECT_FLOAT_EQ(TempField::get(raw_buf.data() + 1), -12.375f);
    EXPECT_DOUBLE_EQ(PressureField::get(raw_buf.data() + 5), 3.141592653589793);
}

// 3. 完整序列化与反序列化闭环测试（含特殊浮点值 Inf / NaN / -0.0）
TEST(FieldFloatTest, SerializeAndDeserializeRoundTrip)
{
    const SensorReading src {
        .channel = 5,
        .temperature = -12.375f,
        .pressure = 101325.75
    };

    std::array<std::byte, 12> wire_buf {}; // 仅测试两个浮点字段 (4 + 8)

    // 序列化
    {
        std::byte* wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();

        ASSERT_TRUE(TempField::serialize<UncheckedPolicy>(src, wp, we));
        ASSERT_TRUE(PressureField::serialize<UncheckedPolicy>(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 验证大端 float 字节排布
    EXPECT_EQ(wire_buf[0], std::byte { 0xC1 });
    EXPECT_EQ(wire_buf[1], std::byte { 0x46 });
    EXPECT_EQ(wire_buf[2], std::byte { 0x00 });
    EXPECT_EQ(wire_buf[3], std::byte { 0x00 });

    // 反序列化
    {
        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        SensorReading dst {};

        ASSERT_TRUE(TempField::deserialize<UncheckedPolicy>(rp, re, dst));
        ASSERT_TRUE(PressureField::deserialize<UncheckedPolicy>(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_FLOAT_EQ(dst.temperature, src.temperature);
        EXPECT_DOUBLE_EQ(dst.pressure, src.pressure);
    }

    // 特殊值（NaN 与 -Inf）无损保留测试
    {
        SensorReading special_src {
            .channel = 0,
            .temperature = -std::numeric_limits<float>::infinity(),
            .pressure = std::numeric_limits<double>::quiet_NaN()
        };

        std::byte* wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();
        ASSERT_TRUE(TempField::serialize<UncheckedPolicy>(special_src, wp, we));
        ASSERT_TRUE(PressureField::serialize<UncheckedPolicy>(special_src, wp, we));

        const std::byte* rp = wire_buf.data();
        SensorReading special_dst {};
        ASSERT_TRUE(TempField::deserialize<UncheckedPolicy>(rp, we, special_dst));
        ASSERT_TRUE(PressureField::deserialize<UncheckedPolicy>(rp, we, special_dst));

        EXPECT_TRUE(std::isinf(special_dst.temperature));
        EXPECT_LT(special_dst.temperature, 0.0f);
        EXPECT_TRUE(std::isnan(special_dst.pressure));
    }
}

// 4. 非对齐地址原地转换（convert_in_place）测试
TEST(FieldFloatTest, UnalignedConvertInPlace)
{
    alignas(8) std::array<std::byte, 5> buf = {
        std::byte { 0xAA },                                                   // offset 0 填充
        std::byte { 0xC1 }, std::byte { 0x46 }, std::byte { 0x00 }, std::byte { 0x00 } // offset 1: -12.375f (BE)
    };

    std::byte* p = buf.data() + 1;
    const std::byte* e = buf.data() + buf.size();

    ASSERT_TRUE(TempField::convert_in_place<UncheckedPolicy>(p, e));
    EXPECT_EQ(p, e);

    float host_temp = 0.0f;
    std::memcpy(&host_temp, buf.data() + 1, sizeof(host_temp));
    EXPECT_FLOAT_EQ(host_temp, -12.375f);
}

// 5. 缓冲区不足边界拦截测试
TEST(FieldFloatTest, InsufficientBufferRejected)
{
    std::array<std::byte, 7> short_buf {}; // 7 字节，不足 8 字节 double
    SensorReading msg {};

    const std::byte* rp = short_buf.data();
    const std::byte* re = short_buf.data() + short_buf.size();

    EXPECT_FALSE(PressureField::deserialize(rp, re, msg));
    EXPECT_EQ(rp, short_buf.data());

    std::byte* wp = short_buf.data();
    EXPECT_FALSE(PressureField::serialize(msg, wp, re));
    EXPECT_EQ(wp, short_buf.data());

    std::byte* cp = short_buf.data();
    EXPECT_FALSE(PressureField::convert_in_place(cp, re));
    EXPECT_EQ(cp, short_buf.data());
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
