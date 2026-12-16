/***************************************************************************************************************************************************************
 * @file    WriteIntegralTest.cpp 2026-12-12 17:28:32
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 1. 大端序（网络序）写入及字节布局与游标推进测试
TEST(WriteIntegralTest, WriteBigEndian)
{
    std::array<std::byte, 15> buf {};
    std::byte* p = buf.data();

    write_integral<std::endian::big>(p, uint8_t { 0x12 });
    EXPECT_EQ(p, buf.data() + 1);

    write_integral<std::endian::big>(p, uint16_t { 0x3456 });
    EXPECT_EQ(p, buf.data() + 3);

    write_integral<std::endian::big>(p, uint32_t { 0x789ABCDEu });
    EXPECT_EQ(p, buf.data() + 7);

    write_integral<std::endian::big>(p, uint64_t { 0x0102030405060708ULL });
    EXPECT_EQ(p, buf.data() + buf.size());

    constexpr std::array<uint8_t, 15> expected = {
        0x12,
        0x34, 0x56,
        0x78, 0x9A, 0xBC, 0xDE,
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08
    };
    for (std::size_t i = 0; i < buf.size(); ++i)
    {
        EXPECT_EQ(buf[i], std::byte { expected[i] }) << "Mismatch at index " << i;
    }
}

// 2. 小端序写入及字节布局测试
TEST(WriteIntegralTest, WriteLittleEndian)
{
    std::array<std::byte, 14> buf {};
    std::byte* p = buf.data();

    write_integral<std::endian::little>(p, uint16_t { 0x1234 });
    write_integral<std::endian::little>(p, uint32_t { 0x12345678u });
    write_integral<std::endian::little>(p, uint64_t { 0x0123456789ABCDEFULL });

    EXPECT_EQ(p, buf.data() + buf.size());

    constexpr std::array<uint8_t, 14> expected = {
        0x34, 0x12,
        0x78, 0x56, 0x34, 0x12,
        0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01
    };
    for (std::size_t i = 0; i < buf.size(); ++i)
    {
        EXPECT_EQ(buf[i], std::byte { expected[i] }) << "Mismatch at index " << i;
    }
}

// 3. 有符号负数补码写入测试
TEST(WriteIntegralTest, SignedNegativeValues)
{
    std::array<std::byte, 6> buf {};
    std::byte* p = buf.data();

    write_integral<std::endian::big>(p, int16_t { -2 });       // 0xFF, 0xFE
    write_integral<std::endian::big>(p, int32_t { -100000 });  // 0xFF, 0xFE, 0x79, 0x60

    EXPECT_EQ(buf[0], std::byte { 0xFF });
    EXPECT_EQ(buf[1], std::byte { 0xFE });
    EXPECT_EQ(buf[2], std::byte { 0xFF });
    EXPECT_EQ(buf[3], std::byte { 0xFE });
    EXPECT_EQ(buf[4], std::byte { 0x79 });
    EXPECT_EQ(buf[5], std::byte { 0x60 });
}

// 4. 非对齐（Unaligned）内存偏移写入安全性测试
TEST(WriteIntegralTest, UnalignedMemoryAccess)
{
    alignas(8) std::array<std::byte, 16> buf {};
    std::byte* p = buf.data() + 1; // 故意从奇数偏移 +1 开始写入 64 位整数

    write_integral<std::endian::big>(p, uint64_t { 0x0000'0000'1234'5678ULL });

    EXPECT_EQ(p, buf.data() + 9);
    EXPECT_EQ(buf[0], std::byte { 0x00 }); // 前一字节未被破坏
    EXPECT_EQ(buf[1], std::byte { 0x00 });
    EXPECT_EQ(buf[5], std::byte { 0x12 });
    EXPECT_EQ(buf[8], std::byte { 0x78 });
}

// 5. 端到端闭环测试（Round-Trip）：write_integral 序列化后用 read_integral 还原
TEST(WriteIntegralTest, EncodeDecodeRoundTrip)
{
    std::array<std::byte, 15> wire_buf {};

    // 发送端打包
    {
        std::byte* wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();
        ASSERT_TRUE(wire_has_bytes(wp, we, 1 + 2 + 4 + 8));

        write_integral<std::endian::big>(wp, uint8_t { 0x07 });
        write_integral<std::endian::big>(wp, int16_t { -1234 });
        write_integral<std::endian::little>(wp, uint32_t { 0xDEADBEEFu });
        write_integral<std::endian::big>(wp, int64_t { -987654321012345LL });
        EXPECT_EQ(wp, we);
    }

    // 接收端解包
    {
        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        ASSERT_TRUE(wire_has_bytes(rp, re, 1 + 2 + 4 + 8));

        uint8_t  v1 = 0;
        int16_t  v2 = 0;
        uint32_t v3 = 0;
        int64_t  v4 = 0;

        read_integral<std::endian::big>(rp, v1);
        read_integral<std::endian::big>(rp, v2);
        read_integral<std::endian::little>(rp, v3);
        read_integral<std::endian::big>(rp, v4);

        EXPECT_EQ(v1, 0x07);
        EXPECT_EQ(v2, -1234);
        EXPECT_EQ(v3, 0xDEADBEEFu);
        EXPECT_EQ(v4, -987654321012345LL);
        EXPECT_EQ(rp, re);
    }
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
