/***************************************************************************************************************************************************************
 * @file    FixedBytesFieldTest.cpp 2026-12-13 14:07:35
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PODTypeCodeEC.hpp"

#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct AuthPacket
    {
        char                     ticker[6];  // C 风格 char 数组
        std::array<uint8_t, 4>   ipv4_addr;  // std::array<uint8_t, 4>
        std::array<std::byte, 8> session_id; // std::array<std::byte, 8>
    };

    using TickerField = FixedBytesField<&AuthPacket::ticker>;
    using IpAddrField = FixedBytesField<&AuthPacket::ipv4_addr>;
    using SessionIdField = FixedBytesField<&AuthPacket::session_id>;
}
// 1. 静态属性与元信息标签验证
TEST(FixedBytesFieldTest, StaticProperties)
{
    static_assert(TickerField::count == 6);
    static_assert(TickerField::size == 6);
    static_assert(TickerField::is_byte_field);

    static_assert(IpAddrField::count == 4);
    static_assert(IpAddrField::size == 4);
    static_assert(IpAddrField::is_byte_field);

    static_assert(SessionIdField::count == 8);
    static_assert(SessionIdField::size == 8);
    static_assert(SessionIdField::is_byte_field);

    SUCCEED();
}

// 2. 序列化、反序列化闭环与零拷贝 get() 验证
TEST(FixedBytesFieldTest, SerializeDeserializeAndGetRoundTrip)
{
    const AuthPacket src {
        .ticker = { 'N', 'V', 'D', 'A', '\0', '\0' },
        .ipv4_addr = { 192, 168, 1, 100 },
        .session_id = {
            std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
            std::byte { 0xAA }, std::byte { 0xBB }, std::byte { 0xCC }, std::byte { 0xDD }
        }
    };

    std::array<std::byte, 18> wire_buf {}; // 6 + 4 + 8 = 18 字节

    // 序列化
    {
        std::byte* wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();

        ASSERT_TRUE(TickerField::serialize(src,wp, we));
        ASSERT_TRUE(IpAddrField::serialize(src, wp, we));
        ASSERT_TRUE(SessionIdField::serialize(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 零拷贝 get() 按值返回 std::array 验证
    const auto got_ticker = TickerField::get(wire_buf.data());
    const auto got_ip = IpAddrField::get(wire_buf.data() + 6);
    const auto got_session = SessionIdField::get(wire_buf.data() + 10);

    EXPECT_EQ(got_ticker, (std::array<char, 6>{'N', 'V', 'D', 'A', '\0', '\0'}));
    EXPECT_EQ(got_ip, src.ipv4_addr);
    EXPECT_EQ(got_session, src.session_id);

    // 反序列化
    {
        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        AuthPacket dst {};

        ASSERT_TRUE(TickerField::deserialize(rp, re, dst));
        ASSERT_TRUE(IpAddrField::deserialize(rp, re, dst));
        ASSERT_TRUE(SessionIdField::deserialize(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(std::memcmp(dst.ticker, src.ticker, 6), 0);
        EXPECT_EQ(dst.ipv4_addr, src.ipv4_addr);
        EXPECT_EQ(dst.session_id, src.session_id);
    }
}

// 3. 原地转换（convert_in_place）与零长度数组（std::array<std::byte, 0>）安全性测试
TEST(FixedBytesFieldTest, ConvertInPlaceAndZeroLengthArray)
{
    std::array<std::byte, 4> ip_buf = {
        std::byte { 10 }, std::byte { 0 }, std::byte { 0 }, std::byte { 1 }
    };

    std::byte* p = ip_buf.data();
    const std::byte* e = ip_buf.data() + ip_buf.size();
    ASSERT_TRUE(IpAddrField::convert_in_place(p, e));
    EXPECT_EQ(p, e);
    EXPECT_EQ(ip_buf[0], std::byte { 10 });
    EXPECT_EQ(ip_buf[3], std::byte { 1 });

    // 零长度 std::array 测试
    struct EmptyBytesMsg
    {
        std::array<std::byte, 0> empty;
    };
    using EmptyField = FixedBytesField<&EmptyBytesMsg::empty>;
    static_assert(EmptyField::size == 0);

    EmptyBytesMsg msg {};
    const std::byte* rp = nullptr;
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
    EXPECT_FALSE(EmptyField::deserialize(rp, rp, msg));
#else
    EXPECT_TRUE(EmptyField::deserialize(rp, rp, msg));
#endif

}

// 4. 缓冲区空间不足边界拦截测试
TEST(FixedBytesFieldTest, InsufficientBufferRejected)
{
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
    std::array<std::byte, 5> short_buf {}; // 仅 5 字节，不足 ticker 的 6 字节
    AuthPacket pkt {};

    const std::byte* rp = short_buf.data();
    const std::byte* re = short_buf.data() + short_buf.size();
    EXPECT_FALSE(TickerField::deserialize(rp, re, pkt));
    EXPECT_EQ(rp, short_buf.data());

    std::byte* wp = short_buf.data();
    EXPECT_FALSE(TickerField::serialize(pkt, wp, re));
    EXPECT_EQ(wp, short_buf.data());

    std::byte* cp = short_buf.data();
    EXPECT_FALSE(TickerField::convert_in_place(cp, re));
    EXPECT_EQ(cp, short_buf.data());
#else
    SUCCEED();
#endif

}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
