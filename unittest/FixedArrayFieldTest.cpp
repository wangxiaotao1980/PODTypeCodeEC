/***************************************************************************************************************************************************************
 * @file    FixedArrayFieldTest.cpp 2026-12-13 13:53:38
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"
#include "ForFixedArrayField.hpp"

#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
struct LevelItem
{
    uint16_t price;
    uint32_t volume;
};

struct LevelItemSchema
{
    static constexpr std::size_t size = 6;

    template <WirePolicy Policy = CheckedPolicy>
    static bool deserialize(const std::byte*& p, const std::byte* end, LevelItem& item) noexcept
    {
        return FieldInteger<&LevelItem::price, std::endian::big>::template deserialize<Policy>(p, end, item) &&
            FieldInteger<&LevelItem::volume, std::endian::big>::template deserialize<Policy>(p, end, item);
    }

    template <WirePolicy Policy = CheckedPolicy>
    static bool serialize(const LevelItem& item, std::byte*& p, const std::byte* end) noexcept
    {
        return FieldInteger<&LevelItem::price, std::endian::big>::template serialize<Policy>(item, p, end) &&
            FieldInteger<&LevelItem::volume, std::endian::big>::template serialize<Policy>(item, p, end);
    }

    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        return FieldInteger<&LevelItem::price, std::endian::big>::template convert_in_place<Policy>(p, end) &&
            FieldInteger<&LevelItem::volume, std::endian::big>::template convert_in_place<Policy>(p, end);
    }
};

struct DepthSnapshotMsg
{
    char                   symbol[4]; // C 风格字符数组：4 * 1 = 4 字节
    std::array<int32_t, 3> deltas;    // std::array 整数：3 * 4 = 12 字节
    LevelItem              levels[2]; // 结构体定长数组：2 * 6 = 12 字节
};

using SymbolField = FixedArrayFieldForBuiltin<&DepthSnapshotMsg::symbol, std::endian::big>;
using DeltasField = FixedArrayFieldForBuiltin<&DepthSnapshotMsg::deltas, std::endian::little>;
using LevelsField = FixedArrayFieldForStruct<&DepthSnapshotMsg::levels, LevelItemSchema>;

// 1. 静态尺寸与元素计数验证
TEST(FixedArrayFieldTest, StaticProperties)
{
    static_assert(SymbolField::count == 4);
    static_assert(SymbolField::size == 4);

    static_assert(DeltasField::count == 3);
    static_assert(DeltasField::size == 12);

    static_assert(LevelsField::count == 2);
    static_assert(LevelsField::size == 12);

    SUCCEED();
}

// 2. 完整数组编解码闭环、get() 整体读取与 get_element<I>() 單元素读取测试
TEST(FixedArrayFieldTest, FullRoundTripAndZeroCopyGetters)
{
    const DepthSnapshotMsg src {
        .symbol = { 'A', 'A', 'P', 'L' },
        .deltas = { -10, 0, 250 },
        .levels = {
            LevelItem { .price = 150, .volume = 1000 },
            LevelItem { .price = 151, .volume = 2500 }
        }
    };

    std::array<std::byte, 28> wire_buf {}; // 4 + 12 + 12 = 28 字节

    // 序列化
    {
        std::byte* wp = wire_buf.data();
        const std::byte* we = wire_buf.data() + wire_buf.size();

        ASSERT_TRUE(SymbolField::serialize(src, wp, we));
        ASSERT_TRUE(DeltasField::serialize(src, wp, we));
        ASSERT_TRUE(LevelsField::serialize(src, wp, we));
        EXPECT_EQ(wp, we);
    }

    // 零拷贝 get() 整体提取
    const auto sym_arr = SymbolField::get(wire_buf.data());
    const auto deltas_arr = DeltasField::get(wire_buf.data() + 4);
    const auto levels_arr = LevelsField::get(wire_buf.data() + 16);

    EXPECT_EQ(sym_arr, (std::array<char, 4>{'A', 'A', 'P', 'L'}));
    EXPECT_EQ(deltas_arr, (std::array<int32_t, 3>{-10, 0, 250}));
    EXPECT_EQ(levels_arr[0].price, 150);
    EXPECT_EQ(levels_arr[1].volume, 2500u);

    // 零拷贝 get_element<I>() 单元素提取
    EXPECT_EQ(SymbolField::get_element<2>(wire_buf.data()), 'P');
    EXPECT_EQ(DeltasField::get_element<0>(wire_buf.data() + 4), -10);
    EXPECT_EQ(DeltasField::get_element<2>(wire_buf.data() + 4), 250);
    const LevelItem second_level = LevelsField::get_element<1>(wire_buf.data() + 16);
    EXPECT_EQ(second_level.price, 151);
    EXPECT_EQ(second_level.volume, 2500u);

    // 完整反序列化
    {
        const std::byte* rp = wire_buf.data();
        const std::byte* re = wire_buf.data() + wire_buf.size();
        DepthSnapshotMsg dst {};

        ASSERT_TRUE(SymbolField::deserialize(rp, re, dst));
        ASSERT_TRUE(DeltasField::deserialize(rp, re, dst));
        ASSERT_TRUE(LevelsField::deserialize(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(std::memcmp(dst.symbol, src.symbol, 4), 0);
        EXPECT_EQ(dst.deltas, src.deltas);
        EXPECT_EQ(dst.levels[0].price, 150);
        EXPECT_EQ(dst.levels[1].volume, 2500u);
    }
}

// 3. 原地转换（convert_in_place）与缓冲区不足边界测试
TEST(FixedArrayFieldTest, ConvertInPlaceAndBoundsCheck)
{
    // 2 个大端 LevelItem：(10, 100) 和 (20, 200)
    std::array<std::byte, 12> buf = {
        std::byte { 0x00 }, std::byte { 0x0A },
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x64 },
        std::byte { 0x00 }, std::byte { 0x14 },
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0xC8 }
    };

    std::byte* p = buf.data();
    const std::byte* e = buf.data() + buf.size();
    ASSERT_TRUE(LevelsField::convert_in_place(p, e));
    EXPECT_EQ(p, e);

    uint16_t p0 = 0, p1 = 0;
    uint32_t v0 = 0, v1 = 0;
    std::memcpy(&p0, buf.data() + 0, 2);
    std::memcpy(&v0, buf.data() + 2, 4);
    std::memcpy(&p1, buf.data() + 6, 2);
    std::memcpy(&v1, buf.data() + 8, 4);

    EXPECT_EQ(p0, 10);
    EXPECT_EQ(v0, 100u);
    EXPECT_EQ(p1, 20);
    EXPECT_EQ(v1, 200u);


    // 缓冲区不足 12 字节拦截（仅 11 字节）
    std::array<std::byte, 11> short_buf {};
    const std::byte* rp = short_buf.data();
    const std::byte* re = short_buf.data() + short_buf.size();
    DepthSnapshotMsg dst {};
    EXPECT_FALSE(LevelsField::deserialize(rp, re, dst));
    EXPECT_EQ(rp, short_buf.data());

}


//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
