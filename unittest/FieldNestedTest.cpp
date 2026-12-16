/***************************************************************************************************************************************************************
 * @file    FieldNestedTest.cpp 2026-12-13 11:42:41
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"
#include "ForFieldNested.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct NestedTick
    {
        uint16_t exchange_id;
        uint32_t price;
    };

    struct NestedTickSchema
    {
        static constexpr std::size_t size = 6; // 2 + 4 字节
        template<WirePolicy Policy = CheckedPolicy>
        static bool deserialize(const std::byte*& p, const std::byte* end, NestedTick& msg) noexcept
        {
            return FieldInteger<&NestedTick::exchange_id, std::endian::big>::template deserialize<Policy>(p, end, msg) &&
                FieldInteger<&NestedTick::price, std::endian::big>::template deserialize<Policy>(p, end, msg);
        }

        template<WirePolicy Policy = CheckedPolicy>
        static bool serialize(const NestedTick& msg, std::byte*& p, const std::byte* end) noexcept
        {
            return FieldInteger<&NestedTick::exchange_id, std::endian::big>::template serialize<Policy>(msg, p, end) &&
                FieldInteger<&NestedTick::price, std::endian::big>::template serialize<Policy>(msg, p, end);
        }

        template<WirePolicy Policy = CheckedPolicy>
        static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
        {
            return FieldInteger<&NestedTick::exchange_id, std::endian::big>::template convert_in_place<Policy>(p, end) &&
                FieldInteger<&NestedTick::price, std::endian::big>::template convert_in_place<Policy>(p, end);
        }
    };

    // 2. 定义外层消息结构体及 FieldNested 字段
    struct OuterQuoteMsg
    {
        uint8_t    msg_ver;
        NestedTick tick;
    };

    using VerField = FieldInteger<&OuterQuoteMsg::msg_ver, std::endian::big>;
    using TickField = FieldNested<&OuterQuoteMsg::tick, NestedTickSchema>;
}
// 1. 静态尺寸属性检查
TEST(FieldNestedTest, StaticSizeCheck)
{
    static_assert(TickField::size == 6);
    SUCCEED();
}

// 2. 零拷贝单字段 get() 测试（从非对齐偏移直接提取子结构体）
TEST(FieldNestedTest, ZeroCopyGetNestedStruct)
{
    // [1B ver=1] + [2B exchange_id=0x000A (BE)] + [4B price=0x000186A0 (100000, BE)]
    alignas(4) constexpr std::array<std::byte, 7> raw_buf = {
        std::byte { 0x01 },                                                 // offset 0
        std::byte { 0x00 }, std::byte { 0x0A },                                // offset 1 (unaligned)
        std::byte { 0x00 }, std::byte { 0x01 }, std::byte { 0x86 }, std::byte { 0xA0 } // offset 3 (unaligned)
    };

    const NestedTick tick = TickField::get(raw_buf.data() + 1);
    EXPECT_EQ(tick.exchange_id, 0x000A);
    EXPECT_EQ(tick.price, 100000u);
}

// 3. 外层消息序列化与反序列化闭环测试
TEST(FieldNestedTest, SerializeAndDeserializeRoundTrip)
{
    const OuterQuoteMsg src {
        .msg_ver = 2,
        .tick = NestedTick { .exchange_id = 0x1234, .price = 0x56789ABCu }
    };

    std::array<std::byte, 7> wire_buf {};

    // 序列化
    {
        std::byte* wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();

        ASSERT_TRUE(VerField::serialize(src, wp, we));
        ASSERT_TRUE(TickField::serialize(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 验证字节流大端排布
    EXPECT_EQ(wire_buf[0], std::byte { 0x02 });
    EXPECT_EQ(wire_buf[1], std::byte { 0x12 });
    EXPECT_EQ(wire_buf[2], std::byte { 0x34 });
    EXPECT_EQ(wire_buf[3], std::byte { 0x56 });
    EXPECT_EQ(wire_buf[6], std::byte { 0xBC });

    // 反序列化
    {
        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        OuterQuoteMsg dst {};

        ASSERT_TRUE(VerField::deserialize(rp, re, dst));
        ASSERT_TRUE(TickField::deserialize(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(dst.msg_ver, src.msg_ver);
        EXPECT_EQ(dst.tick.exchange_id, src.tick.exchange_id);
        EXPECT_EQ(dst.tick.price, src.tick.price);
    }
}

// 4. 非对齐缓冲区原地转换（convert_in_place）测试
TEST(FieldNestedTest, UnalignedConvertInPlace)
{
    alignas(4) std::array<std::byte, 7> buf = {
        std::byte { 0x01 },                                                   // ver = 1
        std::byte { 0x12 }, std::byte { 0x34 },                                  // exchange_id = 0x1234 (BE)
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x64 } // price = 100 (BE)
    };

    std::byte* p = buf.data();
    const std::byte* e = buf.data() + buf.size();

    ASSERT_TRUE(VerField::convert_in_place(p, e));
    ASSERT_TRUE(TickField::convert_in_place(p, e));
    EXPECT_EQ(p, e);

    uint16_t host_exch = 0;
    uint32_t host_px = 0;
    std::memcpy(&host_exch, buf.data() + 1, sizeof(host_exch));
    std::memcpy(&host_px, buf.data() + 3, sizeof(host_px));

    EXPECT_EQ(host_exch, 0x1234);
    EXPECT_EQ(host_px, 100u);
}

// 5. 缓冲区不足边界拦截测试
TEST(FieldNestedTest, InsufficientBufferRejected)
{
    std::array<std::byte, 5> short_buf {}; // 5 字节，不足 NestedTick 的 6 字节
    OuterQuoteMsg msg {};

    const std::byte* rp = short_buf.data();
    const std::byte* re = short_buf.data() + short_buf.size();
    EXPECT_FALSE(TickField::deserialize(rp, re, msg));
    EXPECT_EQ(rp, short_buf.data());

    std::byte* wp = short_buf.data();
    EXPECT_FALSE(TickField::serialize(msg, wp, re));
    EXPECT_EQ(wp, short_buf.data());

    std::byte* cp = short_buf.data();
    EXPECT_FALSE(TickField::convert_in_place(cp, re));
    EXPECT_EQ(cp, short_buf.data());
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
