/***************************************************************************************************************************************************************
 * @file    FieldEnumTest.cpp 2026-12-12 20:15:42
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldEnum.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    enum class OrderSide : uint8_t
    {
        Buy = 1,
        Sell = 2
    };

    enum class OrderType : uint16_t
    {
        Limit = 0x0102,
        Market = 0x1234
    };

    enum class ErrorCode : int32_t
    {
        Ok = 0,
        Timeout = -1001
    };

    struct OrderPacket
    {
        OrderSide side;
        OrderType type;
        ErrorCode code;
    };

    using SideField = FieldEnum<&OrderPacket::side, std::endian::big>;
    using TypeField = FieldEnum<&OrderPacket::type, std::endian::big>;
    using CodeField = FieldEnum<&OrderPacket::code, std::endian::little>;
}
// 1. 静态尺寸与底层类型属性检查
TEST(FieldEnumTest, StaticProperties)
{
    static_assert(SideField::size == 1);
    static_assert(TypeField::size == 2);
    static_assert(CodeField::size == 4);
    SUCCEED();
}

// 2. 零拷贝单字段 get() 测试（含非对齐偏移）
TEST(FieldEnumTest, ZeroCopyGetFromRawBuffer)
{
    // [1B side=Sell(2)] + [2B type=Market(0x1234 BE)] + [4B code=Timeout(-1001 LE: 0x17 0xFC 0xFF 0xFF)]
    alignas(4) constexpr std::array<std::byte, 7> buf = {
        std::byte { 0x02 },
        std::byte { 0x12 }, std::byte { 0x34 },
        std::byte { 0x17 }, std::byte { 0xFC }, std::byte { 0xFF }, std::byte { 0xFF }
    };

    EXPECT_EQ(SideField::get(buf.data() + 0), OrderSide::Sell);
    EXPECT_EQ(TypeField::get(buf.data() + 1), OrderType::Market);
    EXPECT_EQ(CodeField::get(buf.data() + 3), ErrorCode::Timeout);
}

// 3. 完整序列化与反序列化闭环测试（含负数有符号枚举）
TEST(FieldEnumTest, SerializeAndDeserializeRoundTrip)
{
    const OrderPacket src {
        .side = OrderSide::Buy,
        .type = OrderType::Limit,
        .code = ErrorCode::Timeout
    };

    std::array<std::byte, 7> wire_buf {};

    // 序列化
    {
        std::byte* wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();

        ASSERT_TRUE(SideField::serialize<UncheckedPolicy>(src, wp, we));
        ASSERT_TRUE(TypeField::serialize<UncheckedPolicy>(src, wp, we));
        ASSERT_TRUE(CodeField::serialize<UncheckedPolicy>(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 验证大端字节序排布（OrderType::Limit = 0x0102）
    EXPECT_EQ(wire_buf[0], std::byte { 0x01 });
    EXPECT_EQ(wire_buf[1], std::byte { 0x01 });
    EXPECT_EQ(wire_buf[2], std::byte { 0x02 });

    // 反序列化
    {
        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        OrderPacket dst {};

        ASSERT_TRUE(SideField::deserialize<UncheckedPolicy>(rp, re, dst));
        ASSERT_TRUE(TypeField::deserialize<UncheckedPolicy>(rp, re, dst));
        ASSERT_TRUE(CodeField::deserialize<UncheckedPolicy>(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(dst.side, src.side);
        EXPECT_EQ(dst.type, src.type);
        EXPECT_EQ(dst.code, src.code);
    }
}

// 4. 非对齐缓冲区原地转换（convert_in_place）测试
TEST(FieldEnumTest, UnalignedConvertInPlace)
{
    alignas(4) std::array<std::byte, 3> buf = {
        std::byte { 0x02 },                 // offset 0: OrderSide::Sell (1B)
        std::byte { 0x12 }, std::byte { 0x34 } // offset 1: OrderType::Market (2B BE, unaligned)
    };

    std::byte* p = buf.data();
    const std::byte* e = buf.data() + buf.size();

    ASSERT_TRUE(SideField::convert_in_place<UncheckedPolicy>(p, e));
    ASSERT_TRUE(TypeField::convert_in_place<UncheckedPolicy>(p, e));
    EXPECT_EQ(p, e);

    uint16_t raw_type = 0;
    std::memcpy(&raw_type, buf.data() + 1, sizeof(raw_type));
    EXPECT_EQ(static_cast<OrderType>(raw_type), OrderType::Market);
}

// 5. 缓冲区不足边界拦截测试
TEST(FieldEnumTest, InsufficientBufferRejected)
{
    std::array<std::byte, 1> tiny_buf {}; // 仅 1 字节，不足 2 字节 OrderType
    OrderPacket pkt {};
    const std::byte* rp = tiny_buf.data();
    const std::byte* re = tiny_buf.data() + tiny_buf.size();
    EXPECT_FALSE(TypeField::deserialize(rp, re, pkt));
    EXPECT_EQ(rp, tiny_buf.data());

    std::byte* wp = tiny_buf.data();
    EXPECT_FALSE(TypeField::serialize(pkt, wp, re));
    EXPECT_EQ(wp, tiny_buf.data());

    std::byte* cp = tiny_buf.data();
    EXPECT_FALSE(TypeField::convert_in_place(cp, re));
    EXPECT_EQ(cp, tiny_buf.data());
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------