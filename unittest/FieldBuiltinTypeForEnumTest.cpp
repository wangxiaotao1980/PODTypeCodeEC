/***************************************************************************************************************************************************************
 * @file    FieldBuiltinForEnumTest.cpp 2026-12-18 14:03:36
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    enum class OrderSide : uint8_t
    {
        Buy  = 1,
        Sell = 2
    };

    enum class OrderType : uint16_t
    {
        Limit  = 0x0102,
        Market = 0x1234
    };

    enum class ErrorCode : int32_t
    {
        Ok      = 0,
        Timeout = -1001
    };

    struct OrderPacket
    {
        OrderSide side;
        OrderType type;
        ErrorCode code;
    };

    using SideField = FieldBuiltInType<&OrderPacket::side, std::endian::big>;
    using TypeField = FieldBuiltInType<&OrderPacket::type, std::endian::big>;
    using CodeField = FieldBuiltInType<&OrderPacket::code, std::endian::little>;
}

// 1. 静态尺寸与底层类型属性检查
TEST(FieldBuiltinTypeForEnumTest, StaticProperties)
{
    static_assert(SideField::size == 1);
    static_assert(TypeField::size == 2);
    static_assert(CodeField::size == 4);
    SUCCEED();
}

// 2. 零拷贝单字段 get() 测试（含非对齐偏移）
TEST(FieldBuiltinTypeForEnumTest, ZeroCopyGetFromRawBuffer)
{
    // [1B side=Sell(2)] + [2B type=Market(0x1234 BE)] + [4B code=Timeout(-1001 LE: 0x17 0xFC 0xFF 0xFF)]
    alignas(4) constexpr std::array<std::byte, 7> buf = {
                std::byte { 0x02 },
                std::byte { 0x12 }, std::byte { 0x34 },
                std::byte { 0x17 }, std::byte { 0xFC }, std::byte { 0xFF }, std::byte { 0xFF }
            };
    
    EXPECT_EQ(SideField::get(std::span<const std::byte> {buf}.subspan(0)), OrderSide::Sell);
    EXPECT_EQ(TypeField::get(std::span<const std::byte> {buf}.subspan(1)), OrderType::Market);
    EXPECT_EQ(CodeField::get(std::span<const std::byte> {buf}.subspan(3)), ErrorCode::Timeout);
}

// 3. 完整序列化与反序列化闭环测试（含负数有符号枚举）
TEST(FieldBuiltinTypeForEnumTest, SerializeAndDeserializeRoundTrip)
{
    const OrderPacket src {
                .side = OrderSide::Buy,
                .type = OrderType::Limit,
                .code = ErrorCode::Timeout
            };

    std::array<std::byte, 7> wire_buf {};

    // 序列化
    {

        std::span<std::byte>  sp { wire_buf };

        ASSERT_TRUE(SideField::serialize<UncheckedPolicy>(src, sp));
        ASSERT_TRUE(TypeField::serialize<UncheckedPolicy>(src, sp));
        ASSERT_TRUE(CodeField::serialize<UncheckedPolicy>(src, sp));
        EXPECT_TRUE(sp.empty());
    }

    // 验证大端字节序排布（OrderType::Limit = 0x0102）
    EXPECT_EQ(wire_buf[0], std::byte { 0x01 });
    EXPECT_EQ(wire_buf[1], std::byte { 0x01 });
    EXPECT_EQ(wire_buf[2], std::byte { 0x02 });

    // 反序列化
    {
        std::span<const std::byte>  sp { wire_buf };
        OrderPacket      dst {};

        ASSERT_TRUE(SideField::deserialize<UncheckedPolicy>(sp, dst));
        ASSERT_TRUE(TypeField::deserialize<UncheckedPolicy>(sp, dst));
        ASSERT_TRUE(CodeField::deserialize<UncheckedPolicy>(sp, dst));
        EXPECT_TRUE(sp.empty());

        EXPECT_EQ(dst.side, src.side);
        EXPECT_EQ(dst.type, src.type);
        EXPECT_EQ(dst.code, src.code);
    }
}

// 5. 缓冲区不足边界拦截测试
TEST(FieldBuiltinTypeForEnumTest, InsufficientBufferRejected)
{
    std::array<std::byte, 1> tiny_buf {}; // 仅 1 字节，不足 2 字节 OrderType
    OrderPacket              pkt {};
    std::span<const std::byte> ssp { tiny_buf };
    EXPECT_FALSE(TypeField::deserialize(ssp, pkt));
    EXPECT_EQ(ssp.data(), tiny_buf.data());

    std::span<std::byte> sp { tiny_buf };
    EXPECT_FALSE(TypeField::serialize(pkt, sp));
    EXPECT_EQ(sp.data(), tiny_buf.data());
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
