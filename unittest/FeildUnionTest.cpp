/***************************************************************************************************************************************************************
 * @file    FeildUnionTest.cpp 2026-12-13 12:54:58
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"
#include "ForFieldUnion.hpp"
#include "ForFieldEnum.hpp"
#include "PodCodeEC.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    enum class BodyTag : uint8_t
    {
        Heartbeat = 1,
        Order     = 2
    };

    struct HeartbeatBody
    {
        uint32_t seq;
    };

    struct OrderBody
    {
        uint16_t symbol_id;
        int64_t  quantity;
    };

    union MsgPayloadUnion
    {
        HeartbeatBody hb;
        OrderBody     order;
    };

    // 模拟两个分支的子 Schema
    struct HeartbeatSchema
    {
        static constexpr std::size_t size = 4;

        template<WirePolicy Policy = CheckedPolicy>
        static bool deserialize(const std::byte*& p, const std::byte* end, HeartbeatBody& m) noexcept
        {
            return FieldInteger<&HeartbeatBody::seq, std::endian::big>::template deserialize<Policy>(p, end, m);
        }

        template<WirePolicy Policy = CheckedPolicy>
        static bool serialize(const HeartbeatBody& m, std::byte*& p, const std::byte* end) noexcept
        {
            return FieldInteger<&HeartbeatBody::seq, std::endian::big>::template serialize<Policy>(m, p, end);
        }

        template<WirePolicy Policy = CheckedPolicy>
        static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
        {
            return FieldInteger<&HeartbeatBody::seq, std::endian::big>::template convert_in_place<Policy>(p, end);
        }
    };

    struct OrderSchema
    {
        static constexpr std::size_t size = 10;

        template<WirePolicy Policy = CheckedPolicy>
        static bool deserialize(const std::byte*& p, const std::byte* end, OrderBody& m) noexcept
        {
            return FieldInteger<&OrderBody::symbol_id, std::endian::big>::template deserialize<Policy>(p, end, m) &&
                    FieldInteger<&OrderBody::quantity, std::endian::big>::template deserialize<Policy>(p, end, m);
        }

        template<WirePolicy Policy = CheckedPolicy>
        static bool serialize(const OrderBody& m, std::byte*& p, const std::byte* end) noexcept
        {
            return FieldInteger<&OrderBody::symbol_id, std::endian::big>::template serialize<Policy>(m, p, end) &&
                    FieldInteger<&OrderBody::quantity, std::endian::big>::template serialize<Policy>(m, p, end);
        }

        template<WirePolicy Policy = CheckedPolicy>
        static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
        {
            return FieldInteger<&OrderBody::symbol_id, std::endian::big>::template convert_in_place<Policy>(p, end) &&
                    FieldInteger<&OrderBody::quantity, std::endian::big>::template convert_in_place<Policy>(p, end);
        }
    };

    using HeartbeatCase = CaseStruct<BodyTag::Heartbeat, &MsgPayloadUnion::hb, HeartbeatSchema>;
    using OrderCase     = CaseStruct<BodyTag::Order, &MsgPayloadUnion::order, OrderSchema>;
}

// 1. 静态属性（tag、size、类型萃取）验证
TEST(CaseStructTest, StaticProperties)
{
    static_assert(HeartbeatCase::tag == BodyTag::Heartbeat);
    static_assert(HeartbeatCase::size == 4);
    static_assert(std::is_same_v<HeartbeatCase::ElementType, HeartbeatBody>);

    static_assert(OrderCase::tag == BodyTag::Order);
    static_assert(OrderCase::size == 10);
    static_assert(std::is_same_v<OrderCase::ElementType, OrderBody>);

    SUCCEED();
}

// 2. 分支序列化与反序列化闭环测试
TEST(CaseStructTest, SerializeAndDeserializeBranch)
{
    MsgPayloadUnion src {};
    src.order = OrderBody { .symbol_id = 0x1234, .quantity = -500 };

    std::array<std::byte, 10> wire_buf {};

    // 序列化 Order 分支
    {
        std::byte*       wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();
        ASSERT_TRUE(OrderCase::serialize(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 验证大端字节排布
    EXPECT_EQ(wire_buf[0], std::byte { 0x12 });
    EXPECT_EQ(wire_buf[1], std::byte { 0x34 });

    // 反序列化到新的 Union（先激活另一个成员，验证切换安全性）
    {
        MsgPayloadUnion dst {};
        dst.hb.seq = 0xFFFFFFFFu;

        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        ASSERT_TRUE(OrderCase::deserialize(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(dst.order.symbol_id, 0x1234);
        EXPECT_EQ(dst.order.quantity, -500);
    }
}

// 3. 分支原地转换测试
TEST(CaseStructTest, ConvertInPlaceBranch)
{
    std::array<std::byte, 4> buf = {
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x01 }, std::byte { 0x02 } // seq = 0x0102 (BE)
            };

    std::byte*       p = buf.data();
    const std::byte* e = buf.data() + buf.size();

    ASSERT_TRUE(HeartbeatCase::convert_in_place(p, e));
    EXPECT_EQ(p, e);

    uint32_t host_seq = 0;
    std::memcpy(&host_seq, buf.data(), sizeof(host_seq));
    EXPECT_EQ(host_seq, 0x0102u);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
    enum class ValueTag : uint8_t
    {
        Int32Val  = 1,
        DoubleVal = 2,
        StatusVal = 3
    };

    enum class DeviceStatus : uint16_t
    {
        Online  = 0x0102,
        Offline = 0xDEAD
    };

    union ScalarPayloadUnion
    {
        int32_t      i32;
        double       f64;
        DeviceStatus status;
    };

    using Int32Case  = CaseBuiltin<ValueTag::Int32Val, &ScalarPayloadUnion::i32, std::endian::big>;
    using DoubleCase = CaseBuiltin<ValueTag::DoubleVal, &ScalarPayloadUnion::f64, std::endian::big>;
    using StatusCase = CaseBuiltin<ValueTag::StatusVal, &ScalarPayloadUnion::status, std::endian::little>;
}

// 1. 静态属性（tag、size、类型萃取）验证
TEST(CaseBuiltinTest, StaticProperties)
{
    static_assert(Int32Case::tag == ValueTag::Int32Val);
    static_assert(Int32Case::size == 4);
    static_assert(std::is_same_v<Int32Case::ElementType, int32_t>);

    static_assert(DoubleCase::tag == ValueTag::DoubleVal);
    static_assert(DoubleCase::size == 8);
    static_assert(std::is_same_v<DoubleCase::ElementType, double>);

    static_assert(StatusCase::tag == ValueTag::StatusVal);
    static_assert(StatusCase::size == 2);
    static_assert(std::is_same_v<StatusCase::ElementType, DeviceStatus>);

    SUCCEED();
}

// 2. 整数、浮点数与枚举分支序列化及反序列化闭环测试（无 Strict Aliasing UB）
TEST(CaseBuiltinTest, SerializeAndDeserializeAllScalarKinds)
{
    // 1) 测试 double 分支
    {
        ScalarPayloadUnion src {};
        src.f64 = 3.141592653589793; // 0x400921FB54442D18

        std::array<std::byte, 8> buf {};
        std::byte*               wp = buf.data();
        const std::byte*         we = buf.data() + buf.size();
        ASSERT_TRUE(DoubleCase::serialize(src, wp, we));
        EXPECT_EQ(wp, we);
        EXPECT_EQ(buf[0], std::byte { 0x40 });
        EXPECT_EQ(buf[7], std::byte { 0x18 });

        ScalarPayloadUnion dst {};
        dst.i32             = -1; // 先激活其他成员
        const std::byte* rp = buf.data();
        ASSERT_TRUE(DoubleCase::deserialize(rp, we, dst));
        EXPECT_EQ(rp, we);
        EXPECT_DOUBLE_EQ(dst.f64, 3.141592653589793);
    }

    // 2) 测试小端枚举分支
    {
        ScalarPayloadUnion src {};
        src.status = DeviceStatus::Online; // 0x0102 -> LE: 0x02, 0x01

        std::array<std::byte, 2> buf {};
        std::byte*               wp = buf.data();
        const std::byte*         we = buf.data() + buf.size();
        ASSERT_TRUE(StatusCase::serialize(src, wp, we));
        EXPECT_EQ(buf[0], std::byte { 0x02 });
        EXPECT_EQ(buf[1], std::byte { 0x01 });

        ScalarPayloadUnion dst {};
        const std::byte*   rp = buf.data();
        ASSERT_TRUE(StatusCase::deserialize(rp, we, dst));
        EXPECT_EQ(dst.status, DeviceStatus::Online);
    }
}

// 3. 原地转换（convert_in_place）与缓冲区不足边界测试
TEST(CaseBuiltinTest, ConvertInPlaceAndBoundsCheck)
{
    std::array<std::byte, 4> buf = {
                std::byte { 0xFF }, std::byte { 0xFF }, std::byte { 0xFF }, std::byte { 0x9C } // -100 (BE)
            };

    std::byte*       p = buf.data();
    const std::byte* e = buf.data() + buf.size();
    ASSERT_TRUE(Int32Case::convert_in_place(p, e));
    EXPECT_EQ(p, e);

    int32_t host_val = 0;
    std::memcpy(&host_val, buf.data(), sizeof(host_val));
    EXPECT_EQ(host_val, -100);

    // 缓冲区不足 4 字节拦截
    std::array<std::byte, 2> short_buf {};
    const std::byte*         rp = short_buf.data();
    const std::byte*         re = short_buf.data() + short_buf.size();
    ScalarPayloadUnion       out {};
    EXPECT_FALSE(Int32Case::deserialize(rp, re, out));
    EXPECT_EQ(rp, short_buf.data());
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    enum class ArrayBranchTag : uint8_t
    {
        RawPrices     = 1,
        StdQuantities = 2
    };

    union ArrayPayloadUnion
    {
        uint32_t               raw_prices[3];       // C 风格定长数组：3 * 4 = 12 字节
        std::array<int16_t, 4> std_quantities;      // std::array 定长数组：4 * 2 = 8 字节
    };

    using RawPricesCase = CaseArrayImpl<
        ArrayBranchTag::RawPrices,
        &ArrayPayloadUnion::raw_prices,
        BuiltinTypeCodec<uint32_t, std::endian::big>
    >;

    using StdQuantitiesCase = CaseArrayImpl<
        ArrayBranchTag::StdQuantities,
        &ArrayPayloadUnion::std_quantities,
        BuiltinTypeCodec<int16_t, std::endian::little>
    >;
}

// 1. 静态属性（tag、count、size、元素类型）检查
TEST(CaseArrayImplTest, StaticProperties)
{
    static_assert(RawPricesCase::tag == ArrayBranchTag::RawPrices);
    static_assert(RawPricesCase::count == 3);
    static_assert(RawPricesCase::size == 12);
    static_assert(std::is_same_v<RawPricesCase::ElementType, uint32_t>);

    static_assert(StdQuantitiesCase::tag == ArrayBranchTag::StdQuantities);
    static_assert(StdQuantitiesCase::count == 4);
    static_assert(StdQuantitiesCase::size == 8);
    static_assert(std::is_same_v<StdQuantitiesCase::ElementType, int16_t>);

    SUCCEED();
}

// 2. C 风格原生数组（T[N]）序列化、反序列化及 get_element<I> 测试
TEST(CaseArrayImplTest, CStyleArrayRoundTripAndGetElement)
{
    ArrayPayloadUnion src {};
    src.raw_prices[0] = 0x00000064u; // 100
    src.raw_prices[1] = 0x12345678u;
    src.raw_prices[2] = 0xABCDEF01u;

    std::array<std::byte, 12> buf {};

    // 序列化
    {
        std::byte*       wp = buf.data();
        const std::byte* we = buf.data() + buf.size();
        ASSERT_TRUE(RawPricesCase::serialize(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 零拷贝按索引随机读取单个元素
    EXPECT_EQ(RawPricesCase::get_element<0>(buf.data()), 0x00000064u);
    EXPECT_EQ(RawPricesCase::get_element<1>(buf.data()), 0x12345678u);
    EXPECT_EQ(RawPricesCase::get_element<2>(buf.data()), 0xABCDEF01u);

    // 反序列化
    {
        ArrayPayloadUnion dst {};
        const std::byte*  rp = buf.data();
        const std::byte*  re = buf.data() + buf.size();
        ASSERT_TRUE(RawPricesCase::deserialize(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(dst.raw_prices[0], 0x00000064u);
        EXPECT_EQ(dst.raw_prices[1], 0x12345678u);
        EXPECT_EQ(dst.raw_prices[2], 0xABCDEF01u);
    }
}

// 3. std::array<T, N> 序列化、反序列化及 get_element<I> 测试
TEST(CaseArrayImplTest, StdArrayRoundTripAndGetElement)
{
    ArrayPayloadUnion src {};
    src.std_quantities = { -10, 0, 256, -32000 };

    std::array<std::byte, 8> buf {};

    // 序列化
    {
        std::byte*       wp = buf.data();
        const std::byte* we = buf.data() + buf.size();
        ASSERT_TRUE(StdQuantitiesCase::serialize(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 按索引零拷贝读取
    EXPECT_EQ(StdQuantitiesCase::get_element<0>(buf.data()), -10);
    EXPECT_EQ(StdQuantitiesCase::get_element<1>(buf.data()), 0);
    EXPECT_EQ(StdQuantitiesCase::get_element<2>(buf.data()), 256);
    EXPECT_EQ(StdQuantitiesCase::get_element<3>(buf.data()), -32000);

    // 反序列化
    {
        ArrayPayloadUnion dst {};
        const std::byte*  rp = buf.data();
        const std::byte*  re = buf.data() + buf.size();
        ASSERT_TRUE(StdQuantitiesCase::deserialize(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(dst.std_quantities, (std::array<int16_t, 4>{-10, 0, 256, -32000}));
    }
}

// 4. 原地转换（convert_in_place）与缓冲区不足边界拦截测试
TEST(CaseArrayImplTest, ConvertInPlaceAndInsufficientBuffer)
{
    // 3 个大端 uint32_t: {1, 2, 3}
    std::array<std::byte, 12> buf = {
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x01 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x02 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x03 }
            };

    std::byte*       p = buf.data();
    const std::byte* e = buf.data() + buf.size();
    ASSERT_TRUE(RawPricesCase::convert_in_place(p, e));
    EXPECT_EQ(p, e);

    uint32_t v0 = 0, v1 = 0, v2 = 0;
    std::memcpy(&v0, buf.data() + 0, 4);
    std::memcpy(&v1, buf.data() + 4, 4);
    std::memcpy(&v2, buf.data() + 8, 4);
    EXPECT_EQ(v0, 1u);
    EXPECT_EQ(v1, 2u);
    EXPECT_EQ(v2, 3u);
    // 缓冲区不足 12 字节拦截（仅 10 字节）
    std::array<std::byte, 10> short_buf {};
    const std::byte*          rp = short_buf.data();
    const std::byte*          re = short_buf.data() + short_buf.size();
    ArrayPayloadUnion         out {};
    EXPECT_FALSE(RawPricesCase::deserialize(rp, re, out));
    EXPECT_EQ(rp, short_buf.data());
}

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
    static bool deserialize(const std::byte*& p, const std::byte* end, SubPoint& pt) noexcept
    {
        return FieldInteger<&SubPoint::x, std::endian::big>::template deserialize<Policy>(p, end, pt) &&
                FieldInteger<&SubPoint::y, std::endian::big>::template deserialize<Policy>(p, end, pt);
    }

    template<WirePolicy Policy = CheckedPolicy>
    static bool serialize(const SubPoint& pt, std::byte*& p, const std::byte* end) noexcept
    {
        return FieldInteger<&SubPoint::x, std::endian::big>::template serialize<Policy>(pt, p, end) &&
                FieldInteger<&SubPoint::y, std::endian::big>::template serialize<Policy>(pt, p, end);
    }

    template<WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        return FieldInteger<&SubPoint::x, std::endian::big>::template convert_in_place<Policy>(p, end) &&
                FieldInteger<&SubPoint::y, std::endian::big>::template convert_in_place<Policy>(p, end);
    }
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
    enum class GeoTag : uint8_t
    {
        PolygonPoints = 1,
        WeightsFloat  = 2
    };

    union GeoPayload
    {
        SubPoint             points[2]; // 2 * 4 = 8 字节
        std::array<float, 3> weights;   // 3 * 4 = 12 字节
        uint32_t             not_array; // 非数组成员，用于负向约束测试
    };

    using PolygonCase = CaseStructArray<GeoTag::PolygonPoints, &GeoPayload::points, SubPointSchema>;
    using WeightsCase = CaseBuiltinArray<GeoTag::WeightsFloat, &GeoPayload::weights, std::endian::big>;
}

// 1. 编译期类型萃取与静态属性检查
TEST(CaseArrayAliasesTest, TypeDeductionAndStaticProperties)
{
    static_assert(std::is_same_v<array_element_type_t<&GeoPayload::points>, SubPoint>);
    static_assert(std::is_same_v<array_element_type_t<&GeoPayload::weights>, float>);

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
    std::byte*               wp = buf.data();
    const std::byte*         we = buf.data() + buf.size();

    ASSERT_TRUE(PolygonCase::serialize(src, wp, we));
    EXPECT_EQ(wp, we);

    // 零拷贝按索引读取单个结构体元素
    const SubPoint second = PolygonCase::get_element<1>(buf.data());
    EXPECT_EQ(second.x, 300);
    EXPECT_EQ(second.y, 400);

    // 完整反序列化
    GeoPayload       dst {};
    const std::byte* rp = buf.data();
    ASSERT_TRUE(PolygonCase::deserialize(rp, we, dst));
    EXPECT_EQ(rp, we);
    EXPECT_EQ(dst.points[0].x, 10);
    EXPECT_EQ(dst.points[0].y, -20);
    EXPECT_EQ(dst.points[1].x, 300);
    EXPECT_EQ(dst.points[1].y, 400);
}

// 3. CaseBuiltinArray（浮点数数组）编解码与原地转换验证
TEST(CaseArrayAliasesTest, CaseBuiltinArrayRoundTripAndInPlace)
{
    GeoPayload src {};
    src.weights = { -12.375f, 0.0f, 1.5f };

    std::array<std::byte, 12> buf {};
    std::byte*                wp = buf.data();
    const std::byte*          we = buf.data() + buf.size();

    ASSERT_TRUE(WeightsCase::serialize(src, wp, we));
    EXPECT_EQ(wp, we);

    // 验证首个元素 -12.375f 的大端字节布局（0xC1 0x46 0x00 0x00）
    EXPECT_EQ(buf[0], std::byte { 0xC1 });
    EXPECT_EQ(buf[1], std::byte { 0x46 });

    // 零拷贝读取单个元素
    EXPECT_FLOAT_EQ(WeightsCase::get_element<0>(buf.data()), -12.375f);
    EXPECT_FLOAT_EQ(WeightsCase::get_element<2>(buf.data()), 1.5f);

    // 反序列化
    GeoPayload       dst {};
    const std::byte* rp = buf.data();
    ASSERT_TRUE(WeightsCase::deserialize(rp, we, dst));
    EXPECT_FLOAT_EQ(dst.weights[0], -12.375f);
    EXPECT_FLOAT_EQ(dst.weights[1], 0.0f);
    EXPECT_FLOAT_EQ(dst.weights[2], 1.5f);

    // 原地字节序转换
    std::byte* cp = buf.data();
    ASSERT_TRUE(WeightsCase::convert_in_place(cp, we));
    EXPECT_EQ(cp, we);

    float host_first = 0.0f;
    std::memcpy(&host_first, buf.data(), sizeof(float));
    EXPECT_FLOAT_EQ(host_first, -12.375f);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    enum class EventType : uint8_t
    {
        Ping    = 1, // 负载 2 字节 (uint16_t)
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

    using EventTypeField  = FieldEnum<&EventMessage::type, std::endian::big>;
    using EventUnionField = FieldUnion<
        &EventMessage::payload,
        [](const EventMessage& m)
        {
            return m.type;
        },
        CaseBuiltin<EventType::Ping, &EventPayload::ping_seq, std::endian::big>,
        CaseBuiltin<EventType::Metrics, &EventPayload::cpu_load, std::endian::big>
    >;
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
    src.type             = EventType::Ping;
    src.payload.ping_seq = 0x1234;

    // 序列化
    {
        std::byte*       wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();

        ASSERT_TRUE(EventTypeField::serialize(src, wp, we));
        ASSERT_TRUE(EventUnionField::serialize(src, wp, we));
        EXPECT_EQ(wp, we);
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
        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        EventMessage     dst {};

        ASSERT_TRUE(EventTypeField::deserialize(rp, re, dst));
        ASSERT_TRUE(EventUnionField::deserialize(rp, re, dst));
        EXPECT_EQ(rp, re);
        EXPECT_EQ(dst.type, EventType::Ping);
        EXPECT_EQ(dst.payload.ping_seq, 0x1234);
    }
}

// 3. 长分支（占满 8 字节）编解码与原始字节 get() 测试
TEST(FieldUnionTest, FullSizeBranchAndRawGet)
{
    EventMessage src {};
    src.type             = EventType::Metrics;
    src.payload.cpu_load = 3.141592653589793; // 0x400921FB54442D18

    std::array<std::byte, 9> wire_buf {};
    std::byte*               wp = wire_buf.data();
    const std::byte*         we = wire_buf.data() + wire_buf.size();

    ASSERT_TRUE(EventTypeField::serialize(src, wp, we));
    ASSERT_TRUE(EventUnionField::serialize(src, wp, we));

    // 验证 get() 返回完整 8 字节原始数组
    const auto raw_slot = EventUnionField::get(wire_buf.data() + 1);
    EXPECT_EQ(raw_slot[0], std::byte { 0x40 });
    EXPECT_EQ(raw_slot[7], std::byte { 0x18 });

    const std::byte* rp = wire_buf.data();
    EventMessage     dst {};
    ASSERT_TRUE(EventTypeField::deserialize(rp, we, dst));
    ASSERT_TRUE(EventUnionField::deserialize(rp, we, dst));
    EXPECT_DOUBLE_EQ(dst.payload.cpu_load, 3.141592653589793);
}

// 4. 未知非法 Tag 拦截与缓冲区不足边界测试
TEST(FieldUnionTest, UnknownTagAndBoundsCheck)
{
    std::array<std::byte, 9> buf {};

    // 1) 未知 Tag 序列化拦截
    {

        EventMessage bad_msg {};
        bad_msg.type        = EventType::Unknown;
        std::byte*       wp = buf.data();
        const std::byte* we = buf.data() + buf.size();
        EXPECT_FALSE(EventUnionField::serialize(bad_msg, wp, we));
        EXPECT_EQ(wp, buf.data());
    }

    // 2) 未知 Tag 反序列化拦截
    {

        EventMessage dst {};
        dst.type            = EventType::Unknown;
        const std::byte* rp = buf.data();
        const std::byte* re = buf.data() + buf.size();
        EXPECT_FALSE(EventUnionField::deserialize(rp, re, dst));
        EXPECT_EQ(rp, buf.data());
    }

    // 3) 缓冲区不足 8 字节拦截（仅 6 字节）
    {
        std::array<std::byte, 6> short_buf {};
        EventMessage             msg {};
        msg.type            = EventType::Ping;
        const std::byte* rp = short_buf.data();
        const std::byte* re = short_buf.data() + short_buf.size();
        EXPECT_FALSE(EventUnionField::deserialize(rp, re, msg));
        EXPECT_EQ(rp, short_buf.data());
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
