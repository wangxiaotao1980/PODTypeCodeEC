/***************************************************************************************************************************************************************
 * @file    ReadIntegralTest.cpp 2026-12-12 17:24:19
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"
#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 辅助工具：构造测试字节数组
template <typename... Bytes>
constexpr auto make_bytes(Bytes... b)
{
    return std::array<std::byte, sizeof...(Bytes)>{static_cast<std::byte>(b)...};
}

// 1. 大端序（网络序）读取及游标推进测试
TEST(ReadIntegralTest, ReadBigEndian)
{
    constexpr auto buf = make_bytes(
        0x12,                                           // uint8_t  : 0x12
        0x34, 0x56,                                     // uint16_t : 0x3456
        0x78, 0x9A, 0xBC, 0xDE,                         // uint32_t : 0x789ABCDE
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08  // uint64_t : 0x0102030405060708
    );

    const std::byte* p = buf.data();

    uint8_t u8 = 0;
    read_integral<std::endian::big>(p, u8);
    EXPECT_EQ(u8, 0x12);
    EXPECT_EQ(p, buf.data() + 1);

    uint16_t u16 = 0;
    read_integral<std::endian::big>(p, u16);
    EXPECT_EQ(u16, 0x3456);
    EXPECT_EQ(p, buf.data() + 3);

    uint32_t u32 = 0;
    read_integral<std::endian::big>(p, u32);
    EXPECT_EQ(u32, 0x789ABCDEu);
    EXPECT_EQ(p, buf.data() + 7);

    uint64_t u64 = 0;
    read_integral<std::endian::big>(p, u64);
    EXPECT_EQ(u64, 0x0102030405060708ULL);
    EXPECT_EQ(p, buf.data() + buf.size());
}

// 2. 小端序读取及游标推进测试
TEST(ReadIntegralTest, ReadLittleEndian)
{
    constexpr auto buf = make_bytes(
        0x34, 0x12,                                     // uint16_t : 0x1234
        0x78, 0x56, 0x34, 0x12,                         // uint32_t : 0x12345678
        0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01  // uint64_t : 0x0123456789ABCDEF
    );

    const std::byte* p = buf.data();

    uint16_t u16 = 0;
    read_integral<std::endian::little>(p, u16);
    EXPECT_EQ(u16, 0x1234);

    uint32_t u32 = 0;
    read_integral<std::endian::little>(p, u32);
    EXPECT_EQ(u32, 0x12345678u);

    uint64_t u64 = 0;
    read_integral<std::endian::little>(p, u64);
    EXPECT_EQ(u64, 0x0123456789ABCDEFULL);

    EXPECT_EQ(p, buf.data() + buf.size());
}

// 3. 有符号负数补码读取测试
TEST(ReadIntegralTest, SignedNegativeValues)
{
    // 大端表示：int16_t(-2 = 0xFFFE), int32_t(-100000 = 0xFFFE7960)
    constexpr auto buf = make_bytes(
        0xFF, 0xFE,
        0xFF, 0xFE, 0x79, 0x60
    );

    const std::byte* p = buf.data();

    int16_t i16 = 0;
    read_integral<std::endian::big>(p, i16);
    EXPECT_EQ(i16, -2);

    int32_t i32 = 0;
    read_integral<std::endian::big>(p, i32);
    EXPECT_EQ(i32, -100000);
}

// 4. 非对齐（Unaligned）内存地址读取安全性测试
TEST(ReadIntegralTest, UnalignedMemoryAccess)
{
    // 故意构造大于 8 字节的缓冲区，并从奇数地址偏移 +1、+3 开始读取 64 位整数
    alignas(8) constexpr auto buf = make_bytes(
        0xAA,                                           // 1 字节填充，制造非对齐偏移
        0x00, 0x00, 0x00, 0x00, 0x12, 0x34, 0x56, 0x78, // 偏移 +1 处的 64 位大端数
        0xBB, 0xCC                                      // 尾部填充
    );

    const std::byte* p = buf.data() + 1; // 刻意破坏 8 字节内存对齐
    uint64_t val = 0;
    read_integral<std::endian::big>(p, val);

    EXPECT_EQ(val, 0x0000000012345678ULL);
    EXPECT_EQ(p, buf.data() + 9);
}

// 5. 端到端组合测试：配合 wire_has_bytes 模拟真实协议解包
TEST(ReadIntegralTest, CombinedWithWireHasBytes)
{
    // 模拟协议格式：[1B version] + [2B msg_id (BE)] + [4B timestamp (LE)]
    constexpr std::array<std::byte, 7> packet = make_bytes(
                                                           0x01,                   // version = 1
                                                           0x00, 0x2A,             // msg_id  = 42 (Big-Endian)
                                                           0x40, 0xE2, 0x01, 0x00  // ts      = 123456 (Little-Endian, 0x0001E240)
                                                          );

    const std::byte* p = packet.data();
    const std::byte* end = packet.data() + packet.size();

    ASSERT_TRUE(wire_has_bytes(p, end, 1 + 2 + 4));

    uint8_t  version = 0;
    uint16_t msg_id = 0;
    uint32_t timestamp = 0;

    read_integral<std::endian::big>(p, version);
    read_integral<std::endian::big>(p, msg_id);
    read_integral<std::endian::little>(p, timestamp);

    EXPECT_EQ(version, 1);
    EXPECT_EQ(msg_id, 42);
    EXPECT_EQ(timestamp, 123456u);
    EXPECT_EQ(p, end);
    EXPECT_FALSE(wire_has_bytes(p, end, 1)); // 验证缓冲区已完全消耗完毕
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
