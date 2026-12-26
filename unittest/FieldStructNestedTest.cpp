/***************************************************************************************************************************************************************
 * @file    FieldStructNestedTest.cpp 2026-12-22 17:25:21
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"
#include "ForFieldStructType.hpp"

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
        static constexpr bool has_variable_array = false;
        static constexpr std::size_t size = 6; // 2 + 4 字节
        template<WirePolicy Policy = CheckedPolicy>
        static bool deserialize(std::span<const std::byte>& sp, NestedTick& msg) noexcept
        {
            return FieldBuiltInType<&NestedTick::exchange_id, std::endian::big>::template deserialize<Policy>(sp, msg) &&
                FieldBuiltInType<&NestedTick::price, std::endian::big>::template deserialize<Policy>(sp, msg);
        }

        template<WirePolicy Policy = CheckedPolicy>
        static bool serialize(const NestedTick& msg, std::span<std::byte>& sp) noexcept
        {
            return FieldBuiltInType<&NestedTick::exchange_id, std::endian::big>::template serialize<Policy>(msg, sp) &&
                FieldBuiltInType<&NestedTick::price, std::endian::big>::template serialize<Policy>(msg, sp);
        }
    };

    // 2. 定义外层消息结构体及 FieldNested 字段
    struct OuterQuoteMsg
    {
        uint8_t    msg_ver;
        NestedTick tick;
    };

    using VerField = FieldBuiltInType<&OuterQuoteMsg::msg_ver, std::endian::big>;
    using TickField = FieldStructType<&OuterQuoteMsg::tick, NestedTickSchema>;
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

    std::span<const std::byte> sp { raw_buf };
    sp = sp.subspan(1);

    const NestedTick tick = TickField::get(sp);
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
        std::span<std::byte> sp { wire_buf };

        ASSERT_TRUE(VerField::serialize(src, sp));
        ASSERT_TRUE(TickField::serialize(src, sp));
        EXPECT_TRUE(sp.empty());
    }

    // 验证字节流大端排布
    EXPECT_EQ(wire_buf[0], std::byte { 0x02 });
    EXPECT_EQ(wire_buf[1], std::byte { 0x12 });
    EXPECT_EQ(wire_buf[2], std::byte { 0x34 });
    EXPECT_EQ(wire_buf[3], std::byte { 0x56 });
    EXPECT_EQ(wire_buf[6], std::byte { 0xBC });

    // 反序列化
    {
        std::span<const std::byte> sp { wire_buf };
        OuterQuoteMsg dst {};

        ASSERT_TRUE(VerField::deserialize(sp, dst));
        ASSERT_TRUE(TickField::deserialize(sp, dst));
        EXPECT_TRUE(sp.empty());

        EXPECT_EQ(dst.msg_ver, src.msg_ver);
        EXPECT_EQ(dst.tick.exchange_id, src.tick.exchange_id);
        EXPECT_EQ(dst.tick.price, src.tick.price);
    }
}

// 5. 缓冲区不足边界拦截测试
TEST(FieldNestedTest, InsufficientBufferRejected)
{
    std::array<std::byte, 5> short_buf {}; // 5 字节，不足 NestedTick 的 6 字节
    OuterQuoteMsg msg {};
    {
        std::span<const std::byte> sp { short_buf };
        EXPECT_FALSE(TickField::deserialize(sp, msg));
        EXPECT_EQ(sp.data(), short_buf.data());
    }
    {
        std::span<std::byte> sp { short_buf };
        std::byte* wp = short_buf.data();
        EXPECT_FALSE(TickField::serialize(msg, sp));
        EXPECT_EQ(sp.data(), short_buf.data());
    }
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
