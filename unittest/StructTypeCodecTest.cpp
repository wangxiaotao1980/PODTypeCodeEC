/***************************************************************************************************************************************************************
 * @file    StructTypeCodecTest.cpp 2026-12-12 18:23:48
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PODTypeCodeEC.hpp"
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
        static constexpr std::size_t size = 6; // 2 + 4 字节

        static bool deserialize(const std::byte*& p, const std::byte* /*end*/, SubHeader& val) noexcept
        {
            read_integral<std::endian::big>(p, val.tag);
            read_integral<std::endian::big>(p, val.length);
            return true;
        }

        static bool serialize(const SubHeader& val, std::byte*& p, const std::byte* /*end*/) noexcept
        {
            write_integral<std::endian::big>(p, val.tag);
            write_integral<std::endian::big>(p, val.length);
            return true;
        }

        static bool convert_in_place(std::byte*& p, const std::byte* /*end*/) noexcept
        {
            auto* hdr = reinterpret_cast<SubHeader*>(p);
            convert_endian_inplace<std::endian::big>(&hdr->tag);
            convert_endian_inplace<std::endian::big>(&hdr->length);
            p += size;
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
    const SubHeader original { .tag = 0x1234, .length = 0xABCDEF01u };

    // 序列化
    std::byte* wp = buf.data();
    const std::byte* we = buf.data() + buf.size();
    ASSERT_TRUE(SubHeaderCodec::serialize(original, wp, we));
    ASSERT_EQ(wp, buf.data() + 6);

    // 验证网络大端字节序
    ASSERT_EQ(buf[0], std::byte { 0x12 });
    ASSERT_EQ(buf[1], std::byte { 0x34 });
    ASSERT_EQ(buf[2], std::byte { 0xAB });
    ASSERT_EQ(buf[5], std::byte { 0x01 });

    // 反序列化
    const std::byte* rp = buf.data();
    const std::byte* re = buf.data() + buf.size();
    SubHeader decoded {};
    ASSERT_TRUE(SubHeaderCodec::deserialize(rp, re, decoded));
    ASSERT_EQ(rp, buf.data() + 6);
    ASSERT_EQ(decoded.tag, original.tag);
    ASSERT_EQ(decoded.length, original.length);
}

// 3. 原地转换（convert_in_place）测试
TEST(StructTypeCodecTest, ConvertInPlaceSuccess)
{
    alignas(SubHeader) std::array<std::byte, 6> buf = {
        std::byte { 0x01 }, std::byte { 0x02 },                                 // tag = 0x0102 (BE)
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x10 } // length = 16 (BE)
    };

    std::byte* p = buf.data();
    std::byte* e = buf.data() + buf.size();

    ASSERT_TRUE(SubHeaderCodec::convert_in_place(p, e));
    ASSERT_EQ(p, e);

    const auto* hdr = reinterpret_cast<const SubHeader*>(buf.data());
    ASSERT_EQ(hdr->tag, 0x0102);
    ASSERT_EQ(hdr->length, 16u);
}

// 4. 缓冲区不足边界拦截测试（截断报文防护）
TEST(StructTypeCodecTest, InsufficientBufferRejected)
{
    std::array<std::byte, 5> short_buf {}; // 只有 5 字节，小于所需的 6 字节

    // 反序列化拦截
    {
        const std::byte* rp = short_buf.data();
        const std::byte* re = short_buf.data() + short_buf.size();
        SubHeader out {};
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        EXPECT_FALSE(SubHeaderCodec::deserialize(rp, re, out));
        ASSERT_EQ(rp, short_buf.data()); // 失败时游标不应推进
#else
        //EXPECT_TRUE(SubHeaderCodec::deserialize(rp, re, out)); 
        //ASSERT_NE(rp, short_buf.data());
#endif
    }

    // 序列化拦截
    {
        std::byte* wp = short_buf.data();
        const std::byte* we = short_buf.data() + short_buf.size();
        SubHeader in { .tag = 1, .length = 2 };
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        EXPECT_FALSE(SubHeaderCodec::serialize(in, wp, we));
        ASSERT_EQ(wp, short_buf.data());
#else
        // EXPECT_TRUE(SubHeaderCodec::serialize(in, wp, we)); // 可能崩溃
#endif

    }

    // 原地转换拦截
    {
        std::byte* cp = short_buf.data();
        std::byte* ce = short_buf.data() + short_buf.size();
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        EXPECT_FALSE(SubHeaderCodec::convert_in_place(cp, ce));
        ASSERT_EQ(cp, short_buf.data());
#else
        //EXPECT_FALSE(SubHeaderCodec::convert_in_place(cp, ce)); // 可能崩溃
#endif
    }
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
