/***************************************************************************************************************************************************************
 * @file    FieldBuiltinForFloatTest.cpp 2026-12-18 09:14:07
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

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

    using TempField     = FieldBuiltInType<&SensorReading::temperature, std::endian::big>;
    using PressureField = FieldBuiltInType<&SensorReading::pressure, std::endian::little>;
}

// 1. 静态尺寸与类型属性测试
TEST(FieldBuiltinTypeForFloatTest, StaticProperties)
{
    static_assert(TempField::size == 4);
    static_assert(PressureField::size == 8);
    SUCCEED();
}

// 2. 零拷贝单字段 get() 测试（含非对齐内存偏移）
TEST(FieldBuiltinTypeForFloatTest, ZeroCopyGetFromRawBuffer)
{
    // [1B channel] + [4B float -12.375f (BE: C1 46 00 00)] + [8B double 3.141592653589793 (LE: 18 2D 44 54 FB 21 09 40)]
    alignas(8) constexpr std::array<std::byte, 13> raw_buf = {
                std::byte { 0x01 },                                                                // offset 0
                std::byte { 0xC1 }, std::byte { 0x46 }, std::byte { 0x00 }, std::byte { 0x00 },             // offset 1 (unaligned)
                std::byte { 0x18 }, std::byte { 0x2D }, std::byte { 0x44 }, std::byte { 0x54 },
                std::byte { 0xFB }, std::byte { 0x21 }, std::byte { 0x09 }, std::byte { 0x40 }              // offset 5 (unaligned)
            };

    EXPECT_FLOAT_EQ(TempField::get(std::span<const std::byte>{raw_buf}.subspan(1)), -12.375f);
    EXPECT_DOUBLE_EQ(PressureField::get(std::span<const std::byte>{raw_buf}.subspan(5)), 3.141592653589793);
}

// 3. 完整序列化与反序列化闭环测试（含特殊浮点值 Inf / NaN / -0.0）
TEST(FieldBuiltinTypeForFloatTest, SerializeAndDeserializeRoundTrip)
{
    const SensorReading src {
                .channel     = 5,
                .temperature = -12.375f,
                .pressure    = 101325.75
            };

    std::array<std::byte, 12> wire_buf {}; // 仅测试两个浮点字段 (4 + 8)

    // 序列化
    {

        std::span<std::byte> sp { wire_buf };

        ASSERT_TRUE(TempField::serialize<UncheckedPolicy>(src, sp));
        ASSERT_TRUE(PressureField::serialize<UncheckedPolicy>(src, sp));
        EXPECT_TRUE(sp.empty());
    }

    // 验证大端 float 字节排布
    EXPECT_EQ(wire_buf[0], std::byte { 0xC1 });
    EXPECT_EQ(wire_buf[1], std::byte { 0x46 });
    EXPECT_EQ(wire_buf[2], std::byte { 0x00 });
    EXPECT_EQ(wire_buf[3], std::byte { 0x00 });

    // 反序列化
    {
        std::span<const std::byte> sp { wire_buf };
        SensorReading    dst {};

        ASSERT_TRUE(TempField::deserialize<UncheckedPolicy>(sp, dst));
        ASSERT_TRUE(PressureField::deserialize<UncheckedPolicy>(sp, dst));
        EXPECT_TRUE(sp.empty());

        EXPECT_FLOAT_EQ(dst.temperature, src.temperature);
        EXPECT_DOUBLE_EQ(dst.pressure, src.pressure);
    }

    // 特殊值（NaN 与 -Inf）无损保留测试
    {
        SensorReading special_src {
                    .channel     = 0,
                    .temperature = -std::numeric_limits<float>::infinity(),
                    .pressure    = std::numeric_limits<double>::quiet_NaN()
                };
        {
            std::span<std::byte> sp { wire_buf };
            ASSERT_TRUE(TempField::serialize<UncheckedPolicy>(special_src, sp));
            ASSERT_TRUE(PressureField::serialize<UncheckedPolicy>(special_src, sp));
        }

        {
            std::span<const std::byte> ssp { wire_buf };
            SensorReading    special_dst {};
            ASSERT_TRUE(TempField::deserialize<UncheckedPolicy>(ssp, special_dst));
            ASSERT_TRUE(PressureField::deserialize<UncheckedPolicy>(ssp, special_dst));

            EXPECT_TRUE(std::isinf(special_dst.temperature));
            EXPECT_LT(special_dst.temperature, 0.0f);
            EXPECT_TRUE(std::isnan(special_dst.pressure));
        }
    }
}

// 5. 缓冲区不足边界拦截测试
TEST(FieldBuiltinTypeForFloatTest, InsufficientBufferRejected)
{
    std::array<std::byte, 7> short_buf {}; // 7 字节，不足 8 字节 double
    SensorReading            msg {};

    std::span<const std::byte> ssp { short_buf };

    EXPECT_FALSE(PressureField::deserialize(ssp, msg));
    EXPECT_EQ(ssp.data(), short_buf.data());

    std::span<std::byte> sp { short_buf };
    EXPECT_FALSE(PressureField::serialize(msg, sp));
    EXPECT_EQ(sp.data(), short_buf.data());
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
