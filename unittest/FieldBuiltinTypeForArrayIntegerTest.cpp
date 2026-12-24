/***************************************************************************************************************************************************************
 * @file    FieldBuiltinTypeForArrayIntegerTest.cpp 2026-12-18 14:54:00
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct DepthSnapshotMsg
    {
        char                   symbol[4]; // C 风格字符数组：4 * 1 = 4 字节
        std::array<int32_t, 3> deltas;    // std::array 整数：3 * 4 = 12 字节
        uint32_t               betas[4];
    };

    using SymbolField = FieldBuiltInType<&DepthSnapshotMsg::symbol, std::endian::big>;
    using DeltasField = FieldBuiltInType<&DepthSnapshotMsg::deltas, std::endian::little>; // 走优化的通路
    using BetasField  = FieldBuiltInType<&DepthSnapshotMsg::betas, std::endian::big>;      // 不走优化的通路
}

// 1. 静态尺寸与元素计数验证
TEST(FieldBuiltinTypeForArrayTest, StaticProperties)
{
    static_assert(SymbolField::count == 4);
    static_assert(SymbolField::size == 4);

    static_assert(DeltasField::count == 3);
    static_assert(DeltasField::size == 12);

    static_assert(BetasField::count == 4);
    static_assert(BetasField::size == 16);

    SUCCEED();
}

// 2. 完整数组编解码闭环、get() 整体读取与 get_element<I>() 單元素读取测试
TEST(FieldBuiltinTypeForArrayTest, FullRoundTripAndZeroCopyGetters)
{
    const DepthSnapshotMsg src {
                .symbol = { 'A', 'A', 'P', 'L' },
                .deltas = { -10, 0, 250 },
                .betas  = { 345, 2344, 0, 45775 },
            };

    std::array<std::byte, 32> wire_buf {}; // 4 + 12 +12 字节

    // 序列化
    {
        std::span<std::byte> sp { wire_buf };

        ASSERT_TRUE(SymbolField::serialize(src, sp));
        ASSERT_TRUE(DeltasField::serialize(src, sp));
        ASSERT_TRUE(BetasField::serialize(src, sp));
        EXPECT_TRUE(sp.empty());
    }

    // 零拷贝 get() 整体提取
    const auto sym_arr    = SymbolField::get(std::span<const std::byte> { wire_buf });
    const auto deltas_arr = DeltasField::get(std::span<const std::byte> { wire_buf }.subspan(4));
    const auto betas_arr  = BetasField::get(std::span<const std::byte> { wire_buf }.subspan(4).subspan(12));

    EXPECT_EQ(sym_arr, (std::array<char, 4>{'A', 'A', 'P', 'L'}));
    EXPECT_EQ(deltas_arr, (std::array<int32_t, 3>{-10, 0, 250}));
    EXPECT_EQ(betas_arr, (std::array<uint32_t, 4>{ 345, 2344, 0, 45775 }));

    // 零拷贝 get_element<I>() 单元素提取
    EXPECT_EQ(SymbolField::get_element<2>(std::span<const std::byte>{ wire_buf }), 'P');
    EXPECT_EQ(DeltasField::get_element<0>(std::span<const std::byte>{ wire_buf }.subspan(4)), -10);
    EXPECT_EQ(DeltasField::get_element<2>(std::span<const std::byte>{ wire_buf }.subspan(4)), 250);
    EXPECT_EQ(BetasField::get_element<0>(std::span<const std::byte>{ wire_buf }.subspan(4).subspan(12)), 345);
    EXPECT_EQ(BetasField::get_element<1>(std::span<const std::byte>{ wire_buf }.subspan(4).subspan(12)), 2344);

    std::span<const std::byte> symbolSpan = SymbolField::view(std::span<const std::byte> { wire_buf });
    ASSERT_EQ(4, symbolSpan.size());
    EXPECT_EQ(std::byte{'A'}, symbolSpan[0]);
    EXPECT_EQ(std::byte{'A'}, symbolSpan[1]);
    EXPECT_EQ(std::byte{'P'}, symbolSpan[2]);
    EXPECT_EQ(std::byte{'L'}, symbolSpan[3]);

    std::span<const std::byte> deltasSpan = DeltasField::view(std::span<const std::byte> { wire_buf }.subspan(4));
    ASSERT_EQ(12, deltasSpan.size());

    int32_t val {};
    std::memcpy(&val, deltasSpan.data(), sizeof(int32_t));
    EXPECT_EQ(-10, val);

    std::memcpy(&val, deltasSpan.data() + 4, sizeof(int32_t));
    EXPECT_EQ(0, val);

    std::memcpy(&val, deltasSpan.data() + 8, sizeof(int32_t));
    EXPECT_EQ(250, val);

    // 编译不通过
    // std::span<const uint32_t, 4> deltasGigSpan = BetasField::view(wire_buf.data() + 4 + 12);

    // 完整反序列化
    {
        std::span<const std::byte> sp { wire_buf };
        DepthSnapshotMsg           dst {};

        ASSERT_TRUE(SymbolField::deserialize(sp, dst));
        ASSERT_TRUE(DeltasField::deserialize(sp, dst));
        ASSERT_TRUE(BetasField::deserialize(sp, dst));
        EXPECT_TRUE(sp.empty());

        EXPECT_EQ(std::memcmp(dst.symbol, src.symbol, 4), 0);
        EXPECT_EQ(dst.deltas, src.deltas);
        EXPECT_EQ(std::memcmp(dst.betas, src.betas, 4*4), 0);
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
