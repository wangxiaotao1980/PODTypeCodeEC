/***************************************************************************************************************************************************************
 * @file    UniteTestCodeECForTCPIP.cpp 2026-12-05 10:57:22
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForField8BitsPack.hpp"
#include "ForFieldInteger.hpp"
#include "PodCodeEC.hpp"

#include <array>
#include <cstdint>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// TCP Header(注意，位段调整过,直观的和位置一一对应，这个和rtf(msb first)不一样)
//  0                   1                   2                   3
//  0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
// ┌─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┼─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┴─┐
// │          Source Port          │      Destination Port         │
// ├─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┤
// │                       Sequence Number                         │
// ├─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┤
// │                     Acknowledgment Number                     │
// ├─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┤
// │       │ Data  │F│S│R│P│A│U│E│C│                               │
// │Reserve│ Offset│I│Y│S│S│C│R│C│W│        Window Size            │
// │       │       │N│N│T│H│K│G│E│R│                               │
// ├─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┤
// │          Checksum             │        Urgent Pointer         │
// ├─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┤
// │                         Options and Padding                   │
// ├─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┼─┤
// │                              Data                             │
// └─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┬─┘
//  0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
//  0                   1                   2                   3
namespace
{
#pragma pack(push, 1) // 确保 1 字节对齐，无编译器填充间隙
    // using in Little Endian Computer
    struct TCPHeader_LE
    {
        uint16_t src_port;      // 源端口号 (16 bits)
        uint16_t dst_port;      // 目的端口号 (16 bits)
        uint32_t seq_num;       // 序列号 (32 bits)
        uint32_t ack_num;       // 确认号 (32 bits)

        // 第 12 字节 (低位 -> 高位，与大端序相反)
        uint8_t reserved    : 4; // 保留位 (bit 0 ~ bit 3)
        uint8_t data_offset : 4; // 数据偏移/头部长度 (bit 4 ~ bit 7)

        // 第 13 字节 (低位 -> 高位，与大端序相反)
        uint8_t fin : 1;         // 结束连接 (bit 0)
        uint8_t syn : 1;         // 同步序列号 (bit 1)
        uint8_t rst : 1;         // 重置连接 (bit 2)
        uint8_t psh : 1;         // 推送功能 (bit 3)
        uint8_t ack : 1;         // 确认号有效 (bit 4)
        uint8_t urg : 1;         // 紧急指针有效 (bit 5)
        uint8_t ece : 1;         // ECN 回显 (bit 6)
        uint8_t cwr : 1;         // 拥塞窗口减少 (bit 7)

        uint16_t window;        // 滑动窗口大小 (16 bits)
        uint16_t checksum;      // 校验和 (16 bits)
        uint16_t urgent_ptr;    // 紧急指针 (16 bits)

        // 可选项 (Options) 紧随其后
    };
#pragma pack(pop)

    using BigEndianDataBitPack = Field8BitsPack<BitOrder::msb_first,
                                                BitsPart<4, [](const TCPHeader_LE& m)
                                                         {
                                                             return m.data_offset;
                                                         },
                                                         [](TCPHeader_LE& m, auto v)
                                                         {
                                                             m.data_offset = v;
                                                         }
                                                >,
                                                BitsPart<4, [](const TCPHeader_LE& m)
                                                         {
                                                             return m.reserved;
                                                         },
                                                         [](TCPHeader_LE& m, auto v)
                                                         {
                                                             m.reserved = v;
                                                         }
                                                >
    >;

    using BigEndianControlBitPack = Field8BitsPack<BitOrder::msb_first,
                                                   BitsPart<1, [](const TCPHeader_LE& m)
                                                            {
                                                                return m.cwr;
                                                            },
                                                            [](TCPHeader_LE& m, auto v)
                                                            {
                                                                m.cwr = v;
                                                            }
                                                   >,
                                                   BitsPart<1, [](const TCPHeader_LE& m)
                                                            {
                                                                return m.ece;
                                                            },
                                                            [](TCPHeader_LE& m, auto v)
                                                            {
                                                                m.ece = v;
                                                            }
                                                   >,
                                                   BitsPart<1, [](const TCPHeader_LE& m)
                                                            {
                                                                return m.urg;
                                                            },
                                                            [](TCPHeader_LE& m, auto v)
                                                            {
                                                                m.urg = v;
                                                            }
                                                   >,
                                                   BitsPart<1, [](const TCPHeader_LE& m)
                                                            {
                                                                return m.ack;
                                                            },
                                                            [](TCPHeader_LE& m, auto v)
                                                            {
                                                                m.ack = v;
                                                            }
                                                   >,
                                                   BitsPart<1, [](const TCPHeader_LE& m)
                                                            {
                                                                return m.psh;
                                                            },
                                                            [](TCPHeader_LE& m, auto v)
                                                            {
                                                                m.psh = v;
                                                            }
                                                   >,
                                                   BitsPart<1, [](const TCPHeader_LE& m)
                                                            {
                                                                return m.rst;
                                                            },
                                                            [](TCPHeader_LE& m, auto v)
                                                            {
                                                                m.rst = v;
                                                            }
                                                   >,
                                                   BitsPart<1, [](const TCPHeader_LE& m)
                                                            {
                                                                return m.syn;
                                                            },
                                                            [](TCPHeader_LE& m, auto v)
                                                            {
                                                                m.syn = v;
                                                            }
                                                   >,
                                                   BitsPart<1, [](const TCPHeader_LE& m)
                                                            {
                                                                return m.fin;
                                                            },
                                                            [](TCPHeader_LE& m, auto v)
                                                            {
                                                                m.fin = v;
                                                            }
                                                   >
    >;

    using TCPHeaderBigEndianSchema = Schema<
        FieldInteger<&TCPHeader_LE::src_port>,
        FieldInteger<&TCPHeader_LE::dst_port>,
        FieldInteger<&TCPHeader_LE::seq_num>,
        FieldInteger<&TCPHeader_LE::ack_num>,
        BigEndianDataBitPack,
        BigEndianControlBitPack,
        FieldInteger<&TCPHeader_LE::window>,
        FieldInteger<&TCPHeader_LE::checksum>,
        FieldInteger<&TCPHeader_LE::urgent_ptr>
    >;

    static_assert(sizeof(TCPHeader_LE) == TCPHeaderBigEndianSchema::size);

    TCPHeader_LE test_tcp
            {
                .src_port    = 0x1234,     // 源端口: 4660
                .dst_port    = 0x01BB,      // 目的端口: 443 (HTTPS)
                .seq_num     = 0x01020304U, // 序列号: 16909060
                .ack_num     = 0xAABBCCDDU, // 确认号: 2864434397
                // 第 12 字节：data_offset = 5 (高4位 0x50), reserved = 2 (低4位 0x02) -> 内存字节为 0x52
                .reserved    = 2,
                .data_offset = 5,
                // 第 13 字节：PSH(bit 3 = 0x08) + ACK(bit 4 = 0x10) + FIN(bit 0 = 0x01) -> 内存字节为 0x19
                .fin         = 1,
                .syn         = 0,
                .rst         = 0,
                .psh         = 1,
                .ack         = 1,
                .urg         = 0,
                .ece         = 0,
                .cwr         = 0,

                .window     = 0x7210,      // 滑动窗口: 29200EF
                .checksum   = 0xCAFE,      // 校验和: 0xCAFE
                .urgent_ptr = 0x0040,      // 紧急指针: 64
            };

    // 1. 序列化前：小端主机上的原始内存镜像 (Little-Endian Host Memory)
    constexpr std::array<std::byte, 20> expected_host_le_bytes = {
                // src_port: 0x1234 (0..1)
                std::byte { 0x34 }, std::byte { 0x12 },
                // dst_port: 0x01BB (2..3)
                std::byte { 0xBB }, std::byte { 0x01 },
                // seq_num: 0x01020304 (4..7)
                std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 },
                // ack_num: 0xAABBCCDD (8..11)
                std::byte { 0xDD }, std::byte { 0xCC }, std::byte { 0xBB }, std::byte { 0xAA },
                // data_offset (5) << 4 | reserved (2) -> 0x52 (12)
                std::byte { 0x52 },
                // ack (0x10) | psh (0x08) | fin (0x01) -> 0x19 (13)
                std::byte { 0x19 },
                // window: 0x7210 (14..15)
                std::byte { 0x10 }, std::byte { 0x72 },
                // checksum: 0xCAFE (16..17)
                std::byte { 0xFE }, std::byte { 0xCA },
                // urgent_ptr: 0x0040 (18..19)
                std::byte { 0x40 }, std::byte { 0x00 }
            };

    // 2. 序列化后：转为网络大端序的预期输出 (Big-Endian Network Wire Format)
    constexpr std::array<std::byte, 20> expected_network_be_bytes = {
                // src_port: 0x1234 (0..1)
                std::byte { 0x12 }, std::byte { 0x34 },
                // dst_port: 0x01BB (2..3)
                std::byte { 0x01 }, std::byte { 0xBB },
                // seq_num: 0x01020304 (4..7)
                std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
                // ack_num: 0xAABBCCDD (8..11)
                std::byte { 0xAA }, std::byte { 0xBB }, std::byte { 0xCC }, std::byte { 0xDD },
                // data_offset (5) << 4 | reserved (2) -> 0x52 (12)
                std::byte { 0x52 },
                // ack (0x10) | psh (0x08) | fin (0x01) -> 0x19 (13)
                std::byte { 0x19 },
                // window: 0x7210 (14..15)
                std::byte { 0x72 }, std::byte { 0x10 },
                // checksum: 0xCAFE (16..17)
                std::byte { 0xCA }, std::byte { 0xFE },
                // urgent_ptr: 0x0040 (18..19)
                std::byte { 0x00 }, std::byte { 0x40 }
            };
}

TEST(UniteTestCodeECForTCP8Bits, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TCPHeaderBigEndianSchema::size> raw { std::byte { 00 } };
    {
        // 1. 序列化
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TCPHeaderBigEndianSchema::serialize(test_tcp, write_p, write_end));

        ASSERT_EQ(expected_network_be_bytes, raw);

        ASSERT_EQ(write_p, write_end);
    }

    {
        TCPHeader_LE header {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TCPHeaderBigEndianSchema::deserialize(read_p, read_end, header));
        ASSERT_EQ(read_p, read_end);
        ASSERT_EQ(test_tcp.src_port, header.src_port);
        ASSERT_EQ(test_tcp.dst_port, header.dst_port);
        ASSERT_EQ(test_tcp.seq_num, header.seq_num);
        ASSERT_EQ(test_tcp.ack_num, header.ack_num);

        // 第 12 字节：data_offset = 5 (高4位 0x50), reserved = 2 (低4位 0x02) -> 内存字节为 0x52
        ASSERT_EQ(test_tcp.reserved, header.reserved);
        ASSERT_EQ(test_tcp.data_offset, header.data_offset);

        // 第 13 字节：PSH(bit 3 = 0x08) + ACK(bit 4 = 0x10) + FIN(bit 0 = 0x01) -> 内存字节为 0x19
        ASSERT_EQ(test_tcp.fin = 1, header.fin);
        ASSERT_EQ(test_tcp.syn = 0, header.syn);
        ASSERT_EQ(test_tcp.rst = 0, header.rst);
        ASSERT_EQ(test_tcp.psh = 1, header.psh);
        ASSERT_EQ(test_tcp.ack = 1, header.ack);
        ASSERT_EQ(test_tcp.urg = 0, header.urg);
        ASSERT_EQ(test_tcp.ece = 0, header.ece);
        ASSERT_EQ(test_tcp.cwr = 0, header.cwr);

        ASSERT_EQ(test_tcp.window, header.window);      // 滑动窗口: 29200
        ASSERT_EQ(test_tcp.checksum, header.checksum);     // 校验和: 0xCAFE
        ASSERT_EQ(test_tcp.urgent_ptr, header.urgent_ptr);     // 紧急指针: 64
    }

    {
        auto src_port = TCPHeaderBigEndianSchema::get<0>(raw.data());
        ASSERT_EQ(test_tcp.src_port, src_port);

        auto dst_port = TCPHeaderBigEndianSchema::get<1>(raw.data());
        ASSERT_EQ(test_tcp.dst_port, dst_port);

        auto seq_num = TCPHeaderBigEndianSchema::get<2>(raw.data());
        ASSERT_EQ(test_tcp.seq_num, seq_num);

        auto ack_num = TCPHeaderBigEndianSchema::get<3>(raw.data());
        ASSERT_EQ(test_tcp.ack_num, ack_num);

        auto dataBitPack = TCPHeaderBigEndianSchema::get<4>(raw.data());
        ASSERT_EQ(0x52, dataBitPack);

        auto controlBitPack = TCPHeaderBigEndianSchema::get<5>(raw.data());
        ASSERT_EQ(0x19, controlBitPack);
        ASSERT_EQ(0X1, controlBitPack & 0B0000'0001);
        ASSERT_EQ(0X1, (controlBitPack & 0B0000'1000)>>3);
    }
}

TEST(UniteTestCodeECForTCP8Bits, ConvertInPlaceTestCase)
{
    std::array<std::byte, 20> be_bytes = expected_network_be_bytes;

    std::byte* write_p   = be_bytes.data();
    std::byte* write_end = be_bytes.data() + be_bytes.size();

    ASSERT_TRUE(TCPHeaderBigEndianSchema::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_host_le_bytes, be_bytes);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_network_be_bytes, be_bytes);
    }

    const TCPHeader_LE* pod = reinterpret_cast<TCPHeader_LE*>(be_bytes.data());

    ASSERT_EQ(test_tcp.src_port, pod->src_port);
    ASSERT_EQ(test_tcp.dst_port, pod->dst_port);
    ASSERT_EQ(test_tcp.seq_num, pod->seq_num);
    ASSERT_EQ(test_tcp.ack_num, pod->ack_num);

    // 第 12 字节：data_offset = 5 (高4位 0x50), reserved = 2 (低4位 0x02) -> 内存字节为 0x52
    ASSERT_EQ(test_tcp.reserved, pod->reserved);
    ASSERT_EQ(test_tcp.data_offset, pod->data_offset);

    // 第 13 字节：PSH(bit 3 = 0x08) + ACK(bit 4 = 0x10) + FIN(bit 0 = 0x01) -> 内存字节为 0x19
    ASSERT_EQ(test_tcp.fin = 1, pod->fin);
    ASSERT_EQ(test_tcp.syn = 0, pod->syn);
    ASSERT_EQ(test_tcp.rst = 0, pod->rst);
    ASSERT_EQ(test_tcp.psh = 1, pod->psh);
    ASSERT_EQ(test_tcp.ack = 1, pod->ack);
    ASSERT_EQ(test_tcp.urg = 0, pod->urg);
    ASSERT_EQ(test_tcp.ece = 0, pod->ece);
    ASSERT_EQ(test_tcp.cwr = 0, pod->cwr);

    ASSERT_EQ(test_tcp.window, pod->window);      // 滑动窗口: 29200
    ASSERT_EQ(test_tcp.checksum, pod->checksum);     // 校验和: 0xCAFE
    ASSERT_EQ(test_tcp.urgent_ptr, pod->urgent_ptr);     // 紧急指针: 64
}



//--------------------------------------------------------------------------------------------------------------------------------------------------------------
