/***************************************************************************************************************************************************************
 * @file    WireHasBytesTest.cpp 2026-12-12 17:18:51
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PODTypeCodeEC.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 1. 常规有效边界测试（刚好够、富余、0字节请求）
TEST(WireHasBytesTest, ValidBoundaries)
{
    std::array<std::byte, 16> buf {};
    const std::byte* begin = buf.data();
    const std::byte* end = buf.data() + buf.size();

    // 0 字节检查（即使 p == end 也应返回 true）
    EXPECT_TRUE(wire_has_bytes(begin, end, 0));
    EXPECT_TRUE(wire_has_bytes(end, end, 0));

    // 常规小于总长度
    EXPECT_TRUE(wire_has_bytes(begin, end, 1));
    EXPECT_TRUE(wire_has_bytes(begin, end, 8));

    // 刚好等于剩余字节数
    EXPECT_TRUE(wire_has_bytes(begin, end, 16));
    EXPECT_TRUE(wire_has_bytes(begin + 12, end, 4));
}

// 2. 常规越界测试（差 1 字节、缓冲区已耗尽）
TEST(WireHasBytesTest, InsufficientBytes)
{
    std::array<std::byte, 16> buf {};
    const std::byte* begin = buf.data();
    const std::byte* end = buf.data() + buf.size();

    // 刚好超出 1 字节
    EXPECT_FALSE(wire_has_bytes(begin, end, 17));
    EXPECT_FALSE(wire_has_bytes(begin + 13, end, 4));

    // 指针已到达末尾，请求 >= 1 字节
    EXPECT_FALSE(wire_has_bytes(end, end, 1));
}

// 3. 空指针与指针反转（p > end）异常输入测试
TEST(WireHasBytesTest, NullAndInvertedPointers)
{
    std::array<std::byte, 8> buf {};
    const std::byte* begin = buf.data();
    const std::byte* end = buf.data() + buf.size();

    // 任意一方或双方为 nullptr
    EXPECT_FALSE(wire_has_bytes(nullptr, nullptr, 0));
    EXPECT_FALSE(wire_has_bytes(nullptr, end, 0));
    EXPECT_FALSE(wire_has_bytes(begin, nullptr, 0));
    EXPECT_FALSE(wire_has_bytes(nullptr, end, 4));

    // 指针反转（p > end），即使请求 0 字节也必须返回 false
    EXPECT_FALSE(wire_has_bytes(end, begin, 0));
    EXPECT_FALSE(wire_has_bytes(end, begin, 4));
}

// 4. 恶意超大长度字段溢出攻击测试（模拟网络包伪造长度字段）
TEST(WireHasBytesTest, IntegerOverflowAttackDefense)
{
    std::array<std::byte, 64> buf {};
    const std::byte* begin = buf.data();
    const std::byte* end = buf.data() + buf.size();

    constexpr std::size_t kMaxPtrDiff =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max());

    // 边界值 1：恰好等于 PTRDIFF_MAX（未溢出，但远超实际缓冲区大小 64）
    EXPECT_FALSE(wire_has_bytes(begin, end, kMaxPtrDiff));

    // 边界值 2：PTRDIFF_MAX + 1（旧实现强转 ptrdiff_t 会变成负数，导致误判为 true）
    EXPECT_FALSE(wire_has_bytes(begin, end, kMaxPtrDiff + 1));

    // 极端攻击值 3：SIZE_MAX（0xFFFFFFFFFFFFFFFF，旧实现强转为 -1，导致严重越界读取漏洞）
    EXPECT_FALSE(wire_has_bytes(begin, end, std::numeric_limits<std::size_t>::max()));

    // 极端攻击值 4：SIZE_MAX - 10
    EXPECT_FALSE(wire_has_bytes(begin, end, std::numeric_limits<std::size_t>::max() - 10));
}

// 5. 模拟连续流式解析推进游标测试
TEST(WireHasBytesTest, SequentialCursorAdvance)
{
    std::array<std::byte, 7> buf {}; // 故意设置非对齐奇数长度 7
    const std::byte* p = buf.data();
    const std::byte* end = buf.data() + buf.size();

    // 第一步：读取 2 字节消息头（剩余 7 -> 5）
    ASSERT_TRUE(wire_has_bytes(p, end, 2));
    p += 2;

    // 第二步：读取 4 字节负载（剩余 5 -> 1）
    ASSERT_TRUE(wire_has_bytes(p, end, 4));
    p += 4;

    // 第三步：尝试再读取 2 字节校验和（剩余仅 1 字节，应拦截失败）
    EXPECT_FALSE(wire_has_bytes(p, end, 2));

    // 第四步：仅读取最后 1 字节（剩余 1 -> 0）
    ASSERT_TRUE(wire_has_bytes(p, end, 1));
    p += 1;

    EXPECT_EQ(p, end);
    EXPECT_FALSE(wire_has_bytes(p, end, 1));
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
