/***************************************************************************************************************************************************************
 * @file    FieldUnionCaseForStructTest.cpp 2026-12-20 21:27:53
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldUnionType.hpp"
#include "ForFieldBuiltInType.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct SubPoint
    {
        int16_t x;
        int16_t y;
    };


    //using SubPointSchema = Schema<
    //    FieldInteger<&SubPoint::x>,
    //    FieldInteger<&SubPoint::y>
    //>;



    struct SubPointSchema
    {
        static constexpr std::size_t size = 4;

        template<WirePolicy Policy = CheckedPolicy>
        static bool deserialize(std::span<const std::byte>& sp, SubPoint& pt) noexcept
        {
            return FieldBuiltInType<&SubPoint::x, std::endian::big>::template deserialize<Policy>(sp, pt) &&
                FieldBuiltInType<&SubPoint::y, std::endian::big>::template deserialize<Policy>(sp, pt);
        }

        template<WirePolicy Policy = CheckedPolicy>
        static bool serialize(const SubPoint& pt, std::span<std::byte>& sp) noexcept
        {
            return FieldBuiltInType<&SubPoint::x, std::endian::big>::template serialize<Policy>(pt, sp) &&
                FieldBuiltInType<&SubPoint::y, std::endian::big>::template serialize<Policy>(pt, sp);
        }
    };


    enum class GeoTag : uint8_t
    {
        PolygonPoints = 1,
        WeightsFloat = 2
    };

    union GeoPayload
    {
        SubPoint             points[2]; // 2 * 4 = 8 字节
        std::array<float, 3> weights;   // 3 * 4 = 12 字节
        uint32_t             not_array; // 非数组成员，用于负向约束测试
    };

    using PolygonCase = CaseStruct<GeoTag::PolygonPoints, &GeoPayload::points, SubPointSchema>;
    using WeightsCase = CaseBuiltin<GeoTag::WeightsFloat, &GeoPayload::weights, std::endian::big>;
}

// 1. 编译期类型萃取与静态属性检查
TEST(CaseArrayAliasesTest, TypeDeductionAndStaticProperties)
{
    static_assert(PolygonCase::tag == GeoTag::PolygonPoints);
    static_assert(PolygonCase::count == 2);
    static_assert(PolygonCase::size == 8);

    static_assert(WeightsCase::tag == GeoTag::WeightsFloat);
    static_assert(WeightsCase::count == 3);
    static_assert(WeightsCase::size == 12);

    SUCCEED();
}

// 2. CaseStructArray 编解码与按索引读取验证
TEST(CaseArrayAliasesTest, CaseStructArrayRoundTrip)
{
    GeoPayload src {};
    src.points[0] = SubPoint { .x = 10, .y = -20 };
    src.points[1] = SubPoint { .x = 300, .y = 400 };

    std::array<std::byte, 8> buf {};
    {
        std::span<std::byte>  sp { buf };
        ASSERT_TRUE(PolygonCase::serialize(src, sp));
        EXPECT_TRUE(sp.empty());
    }
    {
        std::span<const std::byte>  sp { buf };
        // 零拷贝按索引读取单个结构体元素
        const SubPoint second = PolygonCase::get_element<1>(sp);
        EXPECT_EQ(second.x, 300);
        EXPECT_EQ(second.y, 400);
    }
    {
        // 完整反序列化
        GeoPayload       dst {};
        std::span<const std::byte>  sp { buf };
        ASSERT_TRUE(PolygonCase::deserialize(sp, dst));
        EXPECT_TRUE(sp.empty());
        EXPECT_EQ(dst.points[0].x, 10);
        EXPECT_EQ(dst.points[0].y, -20);
        EXPECT_EQ(dst.points[1].x, 300);
        EXPECT_EQ(dst.points[1].y, 400);
    }
}

// 3. CaseBuiltinArray（浮点数数组）编解码与原地转换验证
TEST(CaseArrayAliasesTest, CaseBuiltinArrayRoundTripAndInPlace)
{
    GeoPayload src {};
    src.weights = { -12.375f, 0.0f, 1.5f };

    std::array<std::byte, 12> buf {};
    {
        std::span<std::byte>  sp { buf };

        ASSERT_TRUE(WeightsCase::serialize(src, sp));
        EXPECT_TRUE(sp.empty());

        // 验证首个元素 -12.375f 的大端字节布局（0xC1 0x46 0x00 0x00）
        EXPECT_EQ(buf[0], std::byte { 0xC1 });
        EXPECT_EQ(buf[1], std::byte { 0x46 });
    }

    {
        std::span<const std::byte>  sp { buf };
        // 零拷贝读取单个元素
        EXPECT_FLOAT_EQ(WeightsCase::get_element<0>(sp), -12.375f);
        EXPECT_FLOAT_EQ(WeightsCase::get_element<2>(sp), 1.5f);
    }
    {
        // 反序列化
        GeoPayload       dst {};
        std::span<const std::byte>  sp { buf };
        ASSERT_TRUE(WeightsCase::deserialize(sp, dst));
        EXPECT_FLOAT_EQ(dst.weights[0], -12.375f);
        EXPECT_FLOAT_EQ(dst.weights[1], 0.0f);
        EXPECT_FLOAT_EQ(dst.weights[2], 1.5f);
    }
}
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

namespace
{
    enum class EventType : uint8_t
    {
        Ping = 1, // 负载 2 字节 (uint16_t)
        Metrics = 2, // 负载 8 字节 (double)
        Unknown = 99
    };

    union EventPayload
    {
        uint16_t ping_seq;
        double   cpu_load;
    };

    struct EventMessage
    {
        EventType    type;
        EventPayload payload;
    };

    using EventTypeField = FieldBuiltInType<&EventMessage::type, std::endian::big>;
    using EventUnionField = FieldUnion <
        &EventMessage::payload,
        [](const EventMessage& m)
        {
            return m.type;
        },
        CaseBuiltin<EventType::Ping, &EventPayload::ping_seq, std::endian::big>,
        CaseBuiltin<EventType::Metrics, &EventPayload::cpu_load, std::endian::big>
    > ;
}

// 1. 编译期最大槽位尺寸计算验证（max(2, 8) == 8）
TEST(FieldUnionTest, MaxSlotSizeCalculation)
{
    static_assert(EventUnionField::size == 8);
    SUCCEED();
}

// 2. 短分支序列化尾部自动补零（Zero-Padding）与反序列化跳过填充测试
TEST(FieldUnionTest, ShortBranchZeroPaddingAndRoundTrip)
{
    // 预先用 0xFF 填满缓冲区，验证短分支（2 字节）序列化后剩余 6 字节确实被清零
    std::array<std::byte, 9> wire_buf; // 1B type + 8B union slot
    wire_buf.fill(std::byte { 0xFF });

    EventMessage src {};
    src.type = EventType::Ping;
    src.payload.ping_seq = 0x1234;

    // 序列化
    {
        std::span<std::byte> sp { wire_buf };

        ASSERT_TRUE(EventTypeField::serialize(src, sp));
        ASSERT_TRUE(EventUnionField::serialize(src, sp));
        EXPECT_TRUE(sp.empty());
    }

    // 检查字节流布局：[0x01] + [0x12, 0x34] + [0x00 x 6]
    EXPECT_EQ(wire_buf[0], std::byte { 0x01 });
    EXPECT_EQ(wire_buf[1], std::byte { 0x12 });
    EXPECT_EQ(wire_buf[2], std::byte { 0x34 });
    for (std::size_t i = 3; i < 9; ++i)
    {
        EXPECT_EQ(wire_buf[i], std::byte { 0x00 }) << "Padding byte not zeroed at index " << i;
    }

    // 反序列化（故意把尾部填充字节改成脏数据 0xAA，验证反序列化正常跳过并消耗满 8 字节）
    wire_buf[8] = std::byte { 0xAA };
    {
        std::span<const std::byte> sp { wire_buf };
        EventMessage     dst {};

        ASSERT_TRUE(EventTypeField::deserialize(sp, dst));
        ASSERT_TRUE(EventUnionField::deserialize(sp, dst));
        EXPECT_TRUE(sp.empty());
        EXPECT_EQ(dst.type, EventType::Ping);
        EXPECT_EQ(dst.payload.ping_seq, 0x1234);
    }
}

// 3. 长分支（占满 8 字节）编解码与原始字节 get() 测试
TEST(FieldUnionTest, FullSizeBranchAndRawGet)
{
    EventMessage src {};
    src.type = EventType::Metrics;
    src.payload.cpu_load = 3.141592653589793; // 0x400921FB54442D18

    std::array<std::byte, 9> wire_buf {};
    {
        std::span< std::byte> sp { wire_buf };
        ASSERT_TRUE(EventTypeField::serialize(src, sp));
        ASSERT_TRUE(EventUnionField::serialize(src, sp));
    }
    {
        std::span<const std::byte> sp { wire_buf };
        // 验证 get() 返回完整 8 字节原始数组
        const auto raw_slot = EventUnionField::get(sp.subspan(1));
        EXPECT_EQ(raw_slot[0], std::byte { 0x40 });
        EXPECT_EQ(raw_slot[7], std::byte { 0x18 });
    }
    {
        std::span<const std::byte> sp { wire_buf };
        EventMessage     dst {};
        ASSERT_TRUE(EventTypeField::deserialize(sp, dst));
        ASSERT_TRUE(EventUnionField::deserialize(sp, dst));
        EXPECT_DOUBLE_EQ(dst.payload.cpu_load, 3.141592653589793);
    }
}

// 4. 未知非法 Tag 拦截与缓冲区不足边界测试
TEST(FieldUnionTest, UnknownTagAndBoundsCheck)
{
    std::array<std::byte, 9> buf {};

    // 1) 未知 Tag 序列化拦截
    {

        EventMessage bad_msg {};
        bad_msg.type = EventType::Unknown;
        std::span< std::byte> sp { buf };
        EXPECT_FALSE(EventUnionField::serialize(bad_msg, sp));
        EXPECT_EQ(buf.data(), sp.data());
    }

    // 2) 未知 Tag 反序列化拦截
    {

        EventMessage dst {};
        dst.type = EventType::Unknown;
        std::span< const std::byte> sp { buf };
        EXPECT_FALSE(EventUnionField::deserialize(sp, dst));
        EXPECT_EQ(buf.data(), sp.data());
    }

    // 3) 缓冲区不足 8 字节拦截（仅 6 字节）
    {
        std::array<std::byte, 6> short_buf {};
        EventMessage             msg {};
        msg.type = EventType::Ping;
        std::span< const std::byte> sp { short_buf };
        EXPECT_FALSE(EventUnionField::deserialize(sp, msg));
        EXPECT_EQ(short_buf.data(), sp.data());
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
