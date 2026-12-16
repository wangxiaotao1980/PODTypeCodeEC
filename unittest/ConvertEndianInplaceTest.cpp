/***************************************************************************************************************************************************************
 * @file    ConvertEndianInplaceTest.cpp 2026-12-12 16:48:06
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    // 辅助概念：用于验证非法模板参数是否被正确约束拦截
    template <std::endian E, typename T>
    concept CanConvertInplace = requires(T * p)
    {
        convert_endian_inplace<E>(p);
    };
}
// 1. 概念约束与模板参数负向测试
TEST(ConvertEndianInplaceTest, ConstraintsCheck)
{
    static_assert(CanConvertInplace<std::endian::big, uint16_t>);
    static_assert(CanConvertInplace<std::endian::little, int64_t>);

    // 非法类型（bool、浮点、枚举）应被 WireInteger 拦截
    static_assert(!CanConvertInplace<std::endian::big, bool>);
    static_assert(!CanConvertInplace<std::endian::big, float>);
    static_assert(!CanConvertInplace<std::endian::big, double>);

    enum class DummyEnum : uint32_t
    {
        A = 1
    };
    static_assert(!CanConvertInplace<std::endian::big, DummyEnum>);
}

// 2. 1 字节类型原地转换测试（无论大端或小端均应保持原值）
TEST(ConvertEndianInplaceTest, SingleByteNoOp)
{
    uint8_t u8 = 0xAB;
    convert_endian_inplace<std::endian::big>(&u8);
    ASSERT_EQ(u8, 0xAB);

    convert_endian_inplace<std::endian::little>(&u8);
    ASSERT_EQ(u8, 0xAB);

    int8_t i8 = -15;
    convert_endian_inplace<std::endian::big>(&i8);
    ASSERT_EQ(i8, -15);
}

// 3. 大端序（网络序）原地转换及内存字节布局验证
TEST(ConvertEndianInplaceTest, InplaceBigEndian)
{
    uint16_t u16 = 0x12'34; // 4660
    std::array<std::byte, 2> bytes16Origin = std::bit_cast<std::array<std::byte, 2>>(u16);
    ASSERT_EQ(bytes16Origin[0], std::byte { 0x34 });
    ASSERT_EQ(bytes16Origin[1], std::byte { 0x12 });


    convert_endian_inplace<std::endian::big>(&u16);
    ASSERT_EQ(13330u, u16); // 0x3412
    std::array<std::byte, 2> bytes16Convert = std::bit_cast<std::array<std::byte, 2>>(u16);
    ASSERT_EQ(bytes16Convert[0], std::byte { 0x12 });
    ASSERT_EQ(bytes16Convert[1], std::byte { 0x34 });

    // 再次调用应还原回主机序
    convert_endian_inplace<std::endian::big>(&u16);
    ASSERT_EQ(u16, 0x12'34);

    uint64_t u64 = 0x0000000012345678ULL; //305419896Ui46
    convert_endian_inplace<std::endian::big>(&u64);
    auto bytes64 = std::bit_cast<std::array<std::byte, 8>>(u64);
    ASSERT_EQ(bytes64[0], std::byte { 0x00 });
    ASSERT_EQ(bytes64[4], std::byte { 0x12 });
    ASSERT_EQ(bytes64[7], std::byte { 0x78 });
}

// 4. 小端序原地转换及内存字节布局验证
TEST(ConvertEndianInplaceTest, InplaceLittleEndian)
{
    uint32_t u32 = 0x12345678u;
    convert_endian_inplace<std::endian::little>(&u32);
    auto bytes32 = std::bit_cast<std::array<std::byte, 4>>(u32);
    ASSERT_EQ(bytes32[0], std::byte { 0x78 });
    ASSERT_EQ(bytes32[1], std::byte { 0x56 });
    ASSERT_EQ(bytes32[2], std::byte { 0x34 });
    ASSERT_EQ(bytes32[3], std::byte { 0x12 });

    // 再次调用应还原回主机序
    convert_endian_inplace<std::endian::little>(&u32);
    ASSERT_EQ(u32, 0x12345678u);
}

// 5. 实际业务场景：网络数据包结构体字段原地转换
TEST(ConvertEndianInplaceTest, PacketHeaderInplaceParse)
{
    struct MockHeader
    {
        uint8_t  version;
        uint16_t cmd_id;
        int32_t  seq_num;
    };

    MockHeader hdr {
        .version = 1,
        .cmd_id = 0x0102,
        .seq_num = -100 // (-100)0xffff'ff9c -> (-1660944385)0x9cff'ffff
    };

    // 打包为大端网络序
    convert_endian_inplace<std::endian::big>(&hdr.version);
    convert_endian_inplace<std::endian::big>(&hdr.cmd_id);
    convert_endian_inplace<std::endian::big>(&hdr.seq_num);

    
    std::array<std::byte, 2> cmd_bytes = std::bit_cast<std::array<std::byte, 2>>(hdr.cmd_id);
    ASSERT_EQ(cmd_bytes[0], std::byte { 0x01 });
    ASSERT_EQ(cmd_bytes[1], std::byte { 0x02 });

    ASSERT_EQ(hdr.version, 1);
    ASSERT_EQ(513u, hdr.cmd_id);
    ASSERT_EQ(-1660944385, hdr.seq_num);

    // 解包还原为主机序
    convert_endian_inplace<std::endian::big>(&hdr.version);
    convert_endian_inplace<std::endian::big>(&hdr.cmd_id);
    convert_endian_inplace<std::endian::big>(&hdr.seq_num);

    ASSERT_EQ(hdr.version, 1);
    ASSERT_EQ(hdr.cmd_id, 0x0102);
    ASSERT_EQ(hdr.seq_num, -100);
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
