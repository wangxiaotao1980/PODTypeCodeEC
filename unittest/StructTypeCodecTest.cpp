/***************************************************************************************************************************************************************
 * @file    StructTypeCodecTest.cpp 2026-12-12 18:23:48
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "CodeECBasic.hpp"
#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 构造一个模拟的子结构体及对应的 MockElementSchema 用于测试 StructTypeCodec
namespace
{
#pragma pack(push, 1)
    struct SubHeader
    {
        uint16_t tag;
        uint32_t length;
    };
#pragma pack(pop)

    struct MockSubHeaderSchema
    {
        static constexpr bool        has_variable_array = false;
        static constexpr std::size_t size               = 6; // 2 + 4 字节

        template <WirePolicy Policy = CheckedPolicy>
        static bool deserialize(std::span<const std::byte>& sp, SubHeader& val) noexcept
        {
            if (sp.size() < 6)
            {
                return false;
            }

            read_integral_from_memory<std::endian::big>(sp, val.tag);
            read_integral_from_memory<std::endian::big>(sp, val.length);
            return true;
        }

        template <WirePolicy Policy = CheckedPolicy>
        static bool serialize(const SubHeader& val, std::span<std::byte>& sp) noexcept
        {
            if (sp.size() < 6)
            {
                return false;
            }

            write_integral_to_memory<std::endian::big>(val.tag, sp);
            write_integral_to_memory<std::endian::big>(val.length, sp);
            return true;
        }
    };

    using SubHeaderCodec = StructTypeCodec<SubHeader, MockSubHeaderSchema>;
}

// 1. 编译期尺寸转发测试
TEST(StructTypeCodecTest, StaticSizeForwarding)
{
    static_assert(SubHeaderCodec::size == 6);
    static_assert(sizeof(SubHeader) == SubHeaderCodec::size);
    SUCCEED();
}

// 2. 正常序列化与反序列化闭环测试
TEST(StructTypeCodecTest, SerializeAndDeserializeSuccess)
{
    std::array<std::byte, 8> buf {}; // 故意留 2 字节富余
    const SubHeader          original { .tag = 0x1234, .length = 0xABCDEF01u };

    // 序列化
    std::span<std::byte> sp { buf };

    ASSERT_TRUE(SubHeaderCodec::serialize(original, sp));
    ASSERT_EQ(2, sp.size());

    // 验证网络大端字节序
    ASSERT_EQ(buf[0], std::byte { 0x12 });
    ASSERT_EQ(buf[1], std::byte { 0x34 });
    ASSERT_EQ(buf[2], std::byte { 0xAB });
    ASSERT_EQ(buf[5], std::byte { 0x01 });

    // 反序列化
    std::span<const std::byte> ssp { buf };
    SubHeader                  decoded {};
    ASSERT_TRUE(SubHeaderCodec::deserialize(ssp, decoded));
    ASSERT_EQ(2, ssp.size());
    ASSERT_EQ(decoded.tag, original.tag);
    ASSERT_EQ(decoded.length, original.length);
}

// 4. 缓冲区不足边界拦截测试（截断报文防护）
TEST(StructTypeCodecTest, InsufficientBufferRejected)
{
    std::array<std::byte, 5> short_buf {}; // 只有 5 字节，小于所需的 6 字节

    // 反序列化拦截
    {
        std::span<const std::byte> ssp { short_buf };
        SubHeader                  out {};
        EXPECT_FALSE(SubHeaderCodec::deserialize(ssp, out));
    }

    // 序列化拦截
    {
        std::span<std::byte> ssp { short_buf };
        const SubHeader      in { .tag = 1, .length = 2 };
        EXPECT_FALSE(SubHeaderCodec::serialize(in, ssp));
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
