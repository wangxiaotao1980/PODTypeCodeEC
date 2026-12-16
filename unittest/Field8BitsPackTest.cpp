/***************************************************************************************************************************************************************
 * @file    Field8BitsPackTest.cpp 2026-12-12 20:41:37
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForField8BitsPack.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct TcpFlagsMsg
    {
        uint8_t version  : 4 = 0; // 4 bits
        bool    ack      : 1 = false; // 1 bit
        uint8_t          : 1;
        uint8_t priority : 2 = 0; // 2 bits
        // 剩余 1 bit 为 BitPadding<1>
    };

    // 定义 MSB 优先的 8 位位段组合：[4b version][1b ack][1b pad(0)][2b priority]
    using MsbFlagsField = Field8BitsPack<
        BitOrder::msb_first,
        BitsPart<4, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return m.version;
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.version = v;
                 }>,
        BitsPart<1, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return m.ack ? 1u : 0u;
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.ack = (v != 0);
                 }>,
        BitPadding<1>,
        BitsPart<2, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return m.priority;
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.priority = v;
                 }>
    >;

    // 定义 LSB 优先的 8 位位段组合：[4b version][1b ack][1b pad(0)][2b priority]
    using LsbFlagsField = Field8BitsPack<
        BitOrder::lsb_first,
        BitsPart<4, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return m.version;
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.version = v;
                 }>,
        BitsPart<1, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return m.ack ? 1u : 0u;
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.ack = (v != 0);
                 }>,
        BitPadding<1>,
        BitsPart<2, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return m.priority;
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.priority = v;
                 }>
    >;
}

// 1. 静态尺寸与已用比特数检查
TEST(Field8BitsPackTest, StaticProperties)
{
    static_assert(MsbFlagsField::size == 1);
    static_assert(MsbFlagsField::bit_count == 8);
    static_assert(MsbFlagsField::used_bits == 8);
    SUCCEED();
}

// 2. MSB 优先位序（msb_first）编码、解码与 Padding 忽略验证
TEST(Field8BitsPackTest, MsbFirstSerializeAndDeserialize)
{
    // version = 0b1010 (10), ack = 1, pad = 0, priority = 0b11 (3)
    // 期望字节：1010_1_0_11 = 0b10101011 = 0xAB
    const TcpFlagsMsg src { .version = 0x0A, .ack = true, .priority = 0x03 };

    std::array<std::byte, 1> buf {};
    std::byte*               wp = buf.data();
    const std::byte*         we = buf.data() + buf.size();

    ASSERT_TRUE(MsbFlagsField::serialize<UncheckedPolicy>(src, wp, we));
    EXPECT_EQ(wp, we);
    EXPECT_EQ(MsbFlagsField::get(buf.data()), 0xAB);

    // 故意将 BitPadding<1> 对应的 bit 2 置为 1（0xAB | 0x04 = 0xAF），验证反序列化时自动忽略保留位
    buf[0]              = std::byte { 0xAF };
    const std::byte* rp = buf.data();
    TcpFlagsMsg      dst {};
    ASSERT_TRUE(MsbFlagsField::deserialize(rp, we, dst));
    EXPECT_EQ(rp, we);

    EXPECT_EQ(dst.version, 0x0A);
    EXPECT_TRUE(dst.ack);
    EXPECT_EQ(dst.priority, 0x03);
}

// 3. LSB 优先位序（lsb_first）编码与解码验证
TEST(Field8BitsPackTest, LsbFirstSerializeAndDeserialize)
{
    // version(bit0..3) = 0b0101 (5), ack(bit4) = 1, pad(bit5) = 0, priority(bit6..7) = 0b10 (2)
    // 期望字节：10_0_1_0101 = 0b10010101 = 0x95
    const TcpFlagsMsg src { .version = 0x05, .ack = true, .priority = 0x02 };

    std::array<std::byte, 1> buf {};
    std::byte*               wp = buf.data();
    const std::byte*         we = buf.data() + buf.size();

    ASSERT_TRUE(LsbFlagsField::serialize(src, wp, we));
    EXPECT_EQ(LsbFlagsField::get(buf.data()), 0x95);

    const std::byte* rp = buf.data();
    TcpFlagsMsg      dst {};
    ASSERT_TRUE(LsbFlagsField::deserialize(rp, we, dst));

    EXPECT_EQ(dst.version, 0x05);
    EXPECT_TRUE(dst.ack);
    EXPECT_EQ(dst.priority, 0x02);
}

// 4. 不足 8 位（部分填充）的位段打包测试
TEST(Field8BitsPackTest, PartialByteBitsPack)
{
    struct Nibbles
    {
        uint8_t hi : 3 = 0; // 3 bits
        uint8_t lo : 2 = 0; // 2 bits (总计 5 bits，剩余 3 bits 应自动为 0)
    };

    using PartialMsb = Field8BitsPack<
        BitOrder::msb_first,
        BitsPart<3, [](const Nibbles& n) -> uint8_t
                 {
                     return n.hi;
                 }, [](Nibbles& n, const uint8_t v)
                 {
                     n.hi = v;
                 }>,
        BitsPart<2, [](const Nibbles& n) -> uint8_t
                 {
                     return n.lo;
                 }, [](Nibbles& n, const uint8_t v)
                 {
                     n.lo = v;
                 }>
    >;

    static_assert(PartialMsb::used_bits == 5);

    // hi = 0b101 (bit7..5), lo = 0b11 (bit4..3), 低3位为0 -> 0b10111000 = 0xB8
    const Nibbles            src { .hi = 0b101, .lo = 0b11 };
    std::array<std::byte, 1> buf {};
    std::byte*               wp = buf.data();
    const std::byte*         we = buf.data() + buf.size();

    ASSERT_TRUE(PartialMsb::serialize(src, wp, we));
    EXPECT_EQ(PartialMsb::get(buf.data()), 0xB8);

    const std::byte* rp = buf.data();
    Nibbles          dst {};
    ASSERT_TRUE(PartialMsb::deserialize(rp, we, dst));
    EXPECT_EQ(dst.hi, 0b101);
    EXPECT_EQ(dst.lo, 0b11);
}

// 5. Debug 越界值拦截与空缓冲区安全校验
TEST(Field8BitsPackTest, OutOfRangeAndEmptyBufferChecks)
{
    // 1) 空缓冲区边界拦截
    std::array<std::byte, 0> empty_buf {};
    const std::byte*         rp = empty_buf.data();
    const std::byte*         re = empty_buf.data();
    TcpFlagsMsg              msg {};
    EXPECT_FALSE(MsbFlagsField::deserialize(rp, re, msg));

    std::byte* wp = empty_buf.data();
    EXPECT_FALSE(MsbFlagsField::serialize(msg, wp, re));

    std::byte* cp = empty_buf.data();
    EXPECT_FALSE(MsbFlagsField::convert_in_place(cp, re));

    using TempMsbFlagsField = Field8BitsPack<
        BitOrder::msb_first,
        BitsPart<4, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return m.version;
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.version = v;
                 }>,
        BitsPart<1, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return m.ack ? 1u : 0u;
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.ack = (v != 0);
                 }>,
        BitPadding<1>,
        BitsPart<2, [](const TcpFlagsMsg& m) -> uint8_t
                 {
                     return 4; // 这个地方模拟 .priority = 4 
                 },
                 [](TcpFlagsMsg& m, const uint8_t v)
                 {
                     m.priority = v;
                 }>
    >;

    const TcpFlagsMsg        invalid_msg { .version = 1, .ack = false, .priority = 3 };
    std::array<std::byte, 1> buf {};
    std::byte*               p = buf.data();
    EXPECT_FALSE(TempMsbFlagsField::serialize(invalid_msg, p, buf.data() + 1));
    EXPECT_EQ(p, buf.data());
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
