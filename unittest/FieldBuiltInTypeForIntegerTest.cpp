/***************************************************************************************************************************************************************
 * @file    FieldBuiltInTypeForIntegerTest.cpp 2026-12-18 14:14:03
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct User
    {
        int    id;
        double score[10];

        static void print()
        {} // 成员函数
    };
}

TEST(TheBuiltInTypeTest, StaticProperties)
{
    static_assert(FieldBuiltInType<&User::id>::field_kind == FieldKind::Scalar);
    static_assert(FieldBuiltInType<&User::score>::field_kind == FieldKind::FixedArray);

    static_assert(FieldBuiltInType<&User::id>::size == sizeof(int));
    static_assert(FieldBuiltInType<&User::score>::size == sizeof(double) * 10);

    static_assert(MemberObjectPointer<&User::id> == true);
    static_assert(MemberObjectPointer<&User::score> == true);
    static_assert(MemberObjectPointer<&User::print> == false);
    SUCCEED();
}

namespace
{
    struct TradeMsg
    {
        uint8_t  version;
        uint16_t msg_type;
        int32_t  price;
        uint64_t order_id;
    };

    using VersionField = FieldBuiltInType<&TradeMsg::version, std::endian::big>;
    using TypeField    = FieldBuiltInType<&TradeMsg::msg_type, std::endian::big>;
    using PriceField   = FieldBuiltInType<&TradeMsg::price, std::endian::little>;
    using OrderIdField = FieldBuiltInType<&TradeMsg::order_id, std::endian::big>;
}

TEST(TheBuiltInTypeForIntegerTest, ZeroCopyGetFromRawBuffer)
{
    // 模拟原始网络字节流：[1B version=2] + [2B msg_type=0x0105 (BE)] + [4B price=-250 (LE)] + [8B order_id (BE)]
    alignas(8) constexpr std::array<std::byte, 15> raw_packet = {
                std::byte { 0x02 },                                                                // offset 0: version
                std::byte { 0x01 }, std::byte { 0x05 },                                            // offset 1: msg_type (unaligned)
                std::byte { 0x06 }, std::byte { 0xFF }, std::byte { 0xFF }, std::byte { 0xFF },    // offset 3: -250 in LE (0xFFFFFF06)
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x01 },
                std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 }, std::byte { 0x05 }     // offset 7: 0x0000000102030405
            };
    
    std::span<const std::byte> sp { raw_packet };


    EXPECT_EQ(VersionField::get(sp), 2);
    EXPECT_EQ(TypeField::get(sp.subspan(1)), 0x0105);
    EXPECT_EQ(PriceField::get(sp.subspan(3)), -250);
    EXPECT_EQ(OrderIdField::get(sp.subspan(7)), 0x102030405ULL);
}

TEST(TheBuiltInTypeForIntegerTest, SerializeAndDeserializeRoundTrip)
{
    const TradeMsg src {
                .version  = 3,
                .msg_type = 0x1234,
                .price    = -1024,
                .order_id = 0x0102030405060708ULL
            };

    std::array<std::byte, 15> wire_buf {};

    // 序列化
    {
        std::span<std::byte> sp { wire_buf };

        ASSERT_TRUE(VersionField::serialize<UncheckedPolicy>(src, sp));
        ASSERT_TRUE(TypeField::serialize<UncheckedPolicy>(src, sp));
        ASSERT_TRUE(PriceField::serialize<UncheckedPolicy>(src, sp));
        ASSERT_TRUE(OrderIdField::serialize<UncheckedPolicy>(src, sp));
        EXPECT_EQ(0, sp.size_bytes());
    }

    // 反序列化
    {

        std::span<const std::byte> sp { wire_buf };

        TradeMsg         dst {};

        ASSERT_TRUE(VersionField::deserialize<UncheckedPolicy>(sp, dst));
        ASSERT_TRUE(TypeField::deserialize<UncheckedPolicy>(sp, dst));
        ASSERT_TRUE(PriceField::deserialize<UncheckedPolicy>(sp, dst));
        ASSERT_TRUE(OrderIdField::deserialize<UncheckedPolicy>(sp, dst));
        EXPECT_EQ(0, sp.size_bytes());

        EXPECT_EQ(dst.version, src.version);
        EXPECT_EQ(dst.msg_type, src.msg_type);
        EXPECT_EQ(dst.price, src.price);
        EXPECT_EQ(dst.order_id, src.order_id);
    }
}

TEST(TheBuiltInTypeForIntegerTest, InsufficientBufferRejected)
{
    std::array<std::byte, 3> small_buf {}; // 仅 3 字节，不足 8 字节 order_id
    TradeMsg                 msg {};

    std::span<const std::byte> csp { small_buf };

    EXPECT_FALSE(OrderIdField::deserialize(csp, msg));
    EXPECT_EQ(csp.data(), small_buf.data());

    std::span<std::byte> sp { small_buf };
    EXPECT_FALSE(OrderIdField::serialize(msg, sp));
    EXPECT_EQ(sp.data(), small_buf.data());

}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
