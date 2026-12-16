/***************************************************************************************************************************************************************
 * @file    FieldIntegerTest.cpp 2026-12-12 19:30:14
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

struct TradeMsg
{
    uint8_t  version;
    uint16_t msg_type;
    int32_t  price;
    uint64_t order_id;
};

using VersionField = FieldInteger<&TradeMsg::version, std::endian::big>;
using TypeField = FieldInteger<&TradeMsg::msg_type, std::endian::big>;
using PriceField = FieldInteger<&TradeMsg::price, std::endian::little>;
using OrderIdField = FieldInteger<&TradeMsg::order_id, std::endian::big>;


// 1. 编译期尺寸与静态属性检查
TEST(FieldIntegerTest, StaticProperties)
{
    static_assert(VersionField::size == 1);
    static_assert(TypeField::size == 2);
    static_assert(PriceField::size == 4);
    static_assert(OrderIdField::size == 8);
    SUCCEED();
}

// 2. 零拷贝单字段 get() 测试（含非对齐地址访问）
TEST(FieldIntegerTest, ZeroCopyGetFromRawBuffer)
{
    // 模拟原始网络字节流：[1B version=2] + [2B msg_type=0x0105 (BE)] + [4B price=-250 (LE)] + [8B order_id (BE)]
    alignas(8) constexpr std::array<std::byte, 15> raw_packet = {
        std::byte { 0x02 },                                                                // offset 0: version
        std::byte { 0x01 }, std::byte { 0x05 },                                               // offset 1: msg_type (unaligned)
        std::byte { 0x06 }, std::byte { 0xFF }, std::byte { 0xFF }, std::byte { 0xFF },             // offset 3: -250 in LE (0xFFFFFF06)
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x01 },
        std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 }, std::byte { 0x05 }              // offset 7: 0x0000000102030405
    };

    EXPECT_EQ(VersionField::get(raw_packet.data() + 0), 2);
    EXPECT_EQ(TypeField::get(raw_packet.data() + 1), 0x0105);
    EXPECT_EQ(PriceField::get(raw_packet.data() + 3), -250);
    EXPECT_EQ(OrderIdField::get(raw_packet.data() + 7), 0x0000000102030405ULL);
}

// 3. 完整结构体字段流式序列化与反序列化闭环测试
TEST(FieldIntegerTest, SerializeAndDeserializeRoundTrip)
{
    const TradeMsg src {
        .version = 3,
        .msg_type = 0x1234,
        .price = -1024,
        .order_id = 0x0102030405060708ULL
    };

    std::array<std::byte, 15> wire_buf {};

    // 序列化
    {
        std::byte* wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();

        ASSERT_TRUE(VersionField::serialize<UncheckedPolicy>(src, wp, we));
        ASSERT_TRUE(TypeField::serialize<UncheckedPolicy>(src, wp, we));
        ASSERT_TRUE(PriceField::serialize<UncheckedPolicy>(src, wp, we));
        ASSERT_TRUE(OrderIdField::serialize<UncheckedPolicy>(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 反序列化
    {
        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        TradeMsg dst {};

        ASSERT_TRUE(VersionField::deserialize<UncheckedPolicy>(rp, re, dst));
        ASSERT_TRUE(TypeField::deserialize<UncheckedPolicy>(rp, re, dst));
        ASSERT_TRUE(PriceField::deserialize<UncheckedPolicy>(rp, re, dst));
        ASSERT_TRUE(OrderIdField::deserialize<UncheckedPolicy>(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(dst.version, src.version);
        EXPECT_EQ(dst.msg_type, src.msg_type);
        EXPECT_EQ(dst.price, src.price);
        EXPECT_EQ(dst.order_id, src.order_id);
    }
}

// 4. 非对齐缓冲区原地转换（convert_in_place）测试
TEST(FieldIntegerTest, UnalignedConvertInPlace)
{
    // 1 字节 version + 2 字节大端 msg_type (0xABCD) + 8 字节大端 order_id
    alignas(8) std::array<std::byte, 11> buf = {
        std::byte { 0x01 },
        std::byte { 0xAB }, std::byte { 0xCD },
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
        std::byte { 0x12 }, std::byte { 0x34 }, std::byte { 0x56 }, std::byte { 0x78 }
    };

    std::byte* p = buf.data();
    const std::byte* e = buf.data() + buf.size();

    ASSERT_TRUE(VersionField::convert_in_place<UncheckedPolicy>(p, e));
    ASSERT_TRUE(TypeField::convert_in_place<UncheckedPolicy>(p, e));
    ASSERT_TRUE(OrderIdField::convert_in_place<UncheckedPolicy>(p, e));
    EXPECT_EQ(p, e);

    // 验证原地转换为本机字节序后的数值正确
    uint16_t host_type = 0;
    std::memcpy(&host_type, buf.data() + 1, sizeof(host_type));
    EXPECT_EQ(host_type, 0xABCD);

    uint64_t host_id = 0;
    std::memcpy(&host_id, buf.data() + 3, sizeof(host_id));
    EXPECT_EQ(host_id, 0x0000000012345678ULL);
}

// 5. 缓冲区空间不足边界拦截测试
TEST(FieldIntegerTest, InsufficientBufferRejected)
{
    std::array<std::byte, 3> small_buf {}; // 仅 3 字节，不足 8 字节 order_id
    TradeMsg msg {};

    const std::byte* rp = small_buf.data();
    const std::byte* re = small_buf.data() + small_buf.size();

    EXPECT_FALSE(OrderIdField::deserialize(rp, re, msg));
    EXPECT_EQ(rp, small_buf.data());

    std::byte* wp = small_buf.data();

    EXPECT_FALSE(OrderIdField::serialize(msg, wp, re));
    EXPECT_EQ(wp, small_buf.data());

    std::byte* cp = small_buf.data();
    EXPECT_FALSE(OrderIdField::convert_in_place(cp, re));
    EXPECT_EQ(cp, small_buf.data());

}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
