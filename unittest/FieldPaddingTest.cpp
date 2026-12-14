/***************************************************************************************************************************************************************
 * @file    FieldPaddingTest.cpp 2026-12-13 12:08:02
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PODTypeCodeEC.hpp"
#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct DummyMsg
    {
        uint16_t id = 0;
    };
}
// 1. 编译期类型特征 is_field_padding_v 与 size 属性测试
TEST(FieldPaddingTest, TypeTraitsAndStaticProperties)
{
    using Pad4 = FieldPadding<4>;
    static_assert(Pad4::size == 4);

    // 正向特征验证
    static_assert(is_field_padding_v<FieldPadding<1>>);
    static_assert(is_field_padding_v<FieldPadding<8>>);
    static_assert(is_field_padding_v<const FieldPadding<4>>);

    // 负向特征验证（真实逻辑字段应返回 false）
    static_assert(!is_field_padding_v<FieldInteger<&DummyMsg::id>>);
    static_assert(!is_field_padding_v<int>);
    static_assert(!is_field_padding_v<DummyMsg>);

    SUCCEED();
}

// 2. 序列化自动清零（Zero-Fill）验证
TEST(FieldPaddingTest, SerializeWritesZeros)
{
    // 预先用 0xFF 脏数据填满缓冲区，确保 serialize 确实写入了 0x00 而非仅仅跳过指针
    std::array<std::byte, 6> buf;
    buf.fill(std::byte { 0xFF });

    std::byte* wp = buf.data() + 1;
    const std::byte* we = buf.data() + buf.size();
    DummyMsg msg {};

    ASSERT_TRUE(FieldPadding<3>::serialize(msg, wp, we));
    EXPECT_EQ(wp, buf.data() + 4);

    // 前后边界字节保持 0xFF 不受影响，中间 3 字节被清零为 0x00
    EXPECT_EQ(buf[0], std::byte { 0xFF });
    EXPECT_EQ(buf[1], std::byte { 0x00 });
    EXPECT_EQ(buf[2], std::byte { 0x00 });
    EXPECT_EQ(buf[3], std::byte { 0x00 });
    EXPECT_EQ(buf[4], std::byte { 0xFF });
    EXPECT_EQ(buf[5], std::byte { 0xFF });
}

// 3. 反序列化与原地转换跳过保留字节验证
TEST(FieldPaddingTest, DeserializeAndConvertInPlaceSkipBytes)
{
    // 即使接收到的填充字节是非零脏数据，deserialize 和 convert_in_place 也应正常跳过并推进游标
    std::array<std::byte, 4> buf = {
        std::byte { 0xAA }, std::byte { 0xBB }, std::byte { 0xCC }, std::byte { 0xDD }
    };

    // 反序列化
    {
        const std::byte* rp = buf.data();
        const std::byte* re = buf.data() + buf.size();
        DummyMsg msg { .id = 42 };

        ASSERT_TRUE(FieldPadding<4>::deserialize(rp, re, msg));
        EXPECT_EQ(rp, re);
        EXPECT_EQ(msg.id, 42); // 消息体未被篡改
    }

    // 原地转换
    {
        std::byte* cp = buf.data();
        std::byte* ce = buf.data() + buf.size();

        ASSERT_TRUE(FieldPadding<4>::convert_in_place(cp, ce));
        EXPECT_EQ(cp, ce);
        // 缓冲区原始字节保持原样
        EXPECT_EQ(buf[0], std::byte { 0xAA });
        EXPECT_EQ(buf[3], std::byte { 0xDD });
    }
}

// 4. 缓冲区不足边界拦截测试（防越界写入/读取）
TEST(FieldPaddingTest, InsufficientBufferRejected)
{

#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
    std::array<std::byte, 2> short_buf = { std::byte { 0xEE }, std::byte { 0xEE } };
    DummyMsg msg {};

    // 反序列化不足 3 字节
    {
        const std::byte* rp = short_buf.data();
        const std::byte* re = short_buf.data() + short_buf.size();
        EXPECT_FALSE(FieldPadding<3>::deserialize(rp, re, msg));
        EXPECT_EQ(rp, short_buf.data());
    }

    // 序列化不足 3 字节（绝不能越界 memset）
    {
        std::byte* wp = short_buf.data();
        const std::byte* we = short_buf.data() + short_buf.size();
        EXPECT_FALSE(FieldPadding<3>::serialize(msg, wp, we));
        EXPECT_EQ(wp, short_buf.data());
        EXPECT_EQ(short_buf[0], std::byte { 0xEE });
    }

    // 原地转换不足 3 字节
    {
        std::byte* cp = short_buf.data();
        const std::byte* ce = short_buf.data() + short_buf.size();
        EXPECT_FALSE(FieldPadding<3>::convert_in_place(cp, ce));
        EXPECT_EQ(cp, short_buf.data());
    }
#else
    SUCCEED();
#endif
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------


//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
