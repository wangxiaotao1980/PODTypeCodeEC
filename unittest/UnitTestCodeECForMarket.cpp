/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForMarket.cpp 2026-12-12 16:25:30
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"
#include "ForFieldEnum.hpp"
#include "ForFixedBytesField.hpp"
#include "ForFixedArrayField.hpp"
#include "ForVariableArrayField.hpp"
#include "PodCodeEC.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    // 构造完整测试协议模型
    enum class MarketSide : uint8_t
    {
        Bid = 1,
        Ask = 2
    };

    struct QuoteLevel
    {
        uint32_t price;
        uint16_t qty;
    };

    using QuoteLevelSchema = Schema<
        FieldInteger<&QuoteLevel::price, std::endian::big>,
        FieldInteger<&QuoteLevel::qty, std::endian::big>
    >;

#pragma warning(push)
#pragma warning(disable : 4200)
    struct FullMarketPacket
    {
        uint16_t   msg_id;       // logical index 0, physical 0, offset 0 (2B)
        MarketSide side;         // logical index 1, physical 1, offset 2 (1B)
                                 // [FieldPadding<1>], physical 2, offset 3 (1B) -> 跳过！
        char       symbol[4];    // logical index 2, physical 3, offset 4 (4B)
        int16_t    flags[2];     // logical index 3, physical 4, offset 8 (4B)
        uint16_t   level_count;  // logical index 4, physical 5, offset 12 (2B)
        QuoteLevel levels[];     // logical index 5, physical 6, offset 14 (0B fixed + N * 6B)
    };
#pragma warning(pop)

    using FullMarketSchema = Schema <
        FieldInteger<&FullMarketPacket::msg_id, std::endian::big>,
        FieldEnum<&FullMarketPacket::side, std::endian::big>,
        FieldPadding<1>,
        FixedBytesField<&FullMarketPacket::symbol>,
        FixedArrayFieldForBuiltin<&FullMarketPacket::flags, std::endian::little>,
        FieldInteger<&FullMarketPacket::level_count, std::endian::big>,
        VariableArrayFieldForStruct <
        &FullMarketPacket::levels,
        [](const FullMarketPacket& m) -> uint16_t
        {
            return m.level_count;
        },
        QuoteLevelSchema >
    > ;
}
// 1. 编译期元信息、逻辑索引映射（跳过 Padding）与字节偏移验证
TEST(SchemaEngineTest, CompileTimeMetadataAndOffsets)
{
    static_assert(FullMarketSchema::physical_field_count == 7);
    static_assert(FullMarketSchema::field_count == 6); // 忽略 1 个 FieldPadding
    static_assert(FullMarketSchema::size == 14);       // 2 + 1 + 1(pad) + 4 + 4 + 2 = 14 字节
    static_assert(FullMarketSchema::has_variable_array);
    static_assert(FullMarketSchema::variable_field_count == 1);

    // 验证逻辑索引与字节偏移精确对应（自动跳过 index 2 处的 1 字节 FieldPadding）
    static_assert(FullMarketSchema::offset<0>() == 0);  // msg_id
    static_assert(FullMarketSchema::offset<1>() == 2);  // side
    static_assert(FullMarketSchema::offset<2>() == 4);  // symbol (跳过 offset 3 的 padding)
    static_assert(FullMarketSchema::offset<3>() == 8);  // flags
    static_assert(FullMarketSchema::offset<4>() == 12); // level_count
    static_assert(FullMarketSchema::offset<5>() == 14); // levels[]

    SUCCEED();
}

// 2. 端到端变长报文序列化、反序列化、零拷贝 get / get_element / view 全功能测试
TEST(SchemaEngineTest, EndToEndRoundTripAndZeroCopyAccess)
{
    constexpr std::size_t  kLevels = 2;
    std::vector<std::byte> src_storage(sizeof(FullMarketPacket) + kLevels * sizeof(QuoteLevel));
    auto&                  src = *reinterpret_cast<FullMarketPacket*>(src_storage.data());

    src.msg_id = 0x0102;
    src.side   = MarketSide::Ask;
    std::memcpy(src.symbol, "TSLA", 4);
    src.flags[0]    = -10;
    src.flags[1]    = 500;
    src.level_count = kLevels;
    src.levels[0]   = QuoteLevel { .price = 25000, .qty = 100 };
    src.levels[1]   = QuoteLevel { .price = 25050, .qty = 300 };

    // 计算动态总字节数：14 + 2 * 6 = 26 字节
    const std::size_t total_wire_size = FullMarketSchema::serialized_size(src);
    ASSERT_EQ(total_wire_size, 26u);

    std::vector<std::byte> wire_buf(total_wire_size, std::byte { 0xFF }); // 填 0xFF 检验 Padding 自动清零
    std::byte*             wp = wire_buf.data();
    const std::byte*       we = wire_buf.data() + wire_buf.size();

    ASSERT_TRUE(FullMarketSchema::serialize(src, wp, we));
    EXPECT_EQ(wp, we);

    // 验证 offset 3 处的 FieldPadding<1> 已被清零为 0x00
    EXPECT_EQ(wire_buf[3], std::byte { 0x00 });

    // --- 零拷贝随机字段读取测试（无需完整解包） ---
    const std::span<const std::byte> wire_span(wire_buf);

    // 裸指针快速路径 get<Index>(ptr)
    EXPECT_EQ(FullMarketSchema::get<0>(wire_buf.data()), 0x0102);
    EXPECT_EQ(FullMarketSchema::get<1>(wire_buf.data()), MarketSide::Ask);
    EXPECT_EQ(FullMarketSchema::get<4>(wire_buf.data()), 2);

    // 定长字节视图 view<Index>(ptr)
    const auto sym_view = FullMarketSchema::view<2>(wire_buf.data());
    static_assert(sym_view.size() == 4);
    EXPECT_EQ(std::memcmp(sym_view.data(), "TSLA", 4), 0);

    // 定长数组单元素快速读取 get_element<Index, ElemIdx>(ptr)
    EXPECT_EQ((FullMarketSchema::get_element<3, 0>(wire_buf.data())), -10);
    EXPECT_EQ((FullMarketSchema::get_element<3, 1>(wire_buf.data())), 500);

    // 变长数组 span 读取 get<Index>(span) 与 get_element<Index, ElemIdx>(span)
    const auto decoded_levels = FullMarketSchema::get<5>(wire_span);
    ASSERT_EQ(decoded_levels.size(), 2u);
    EXPECT_EQ(decoded_levels[0].price, 25000u);
    EXPECT_EQ(decoded_levels[1].qty, 300);

    const auto second_level = FullMarketSchema::get_element<5, 1>(wire_span);
    EXPECT_EQ(second_level.price, 25050u);
    EXPECT_EQ(second_level.qty, 300);

    // --- 完整消息反序列化测试 ---
    std::vector<std::byte> dst_storage(sizeof(FullMarketPacket) + kLevels * sizeof(QuoteLevel));
    auto&                  dst = *reinterpret_cast<FullMarketPacket*>(dst_storage.data());

    const std::byte* rp = wire_buf.data();
    const std::byte* re = wire_buf.data() + wire_buf.size();
    ASSERT_TRUE(FullMarketSchema::deserialize(rp, re, dst));
    EXPECT_EQ(rp, re);

    EXPECT_EQ(dst.msg_id, 0x0102);
    EXPECT_EQ(dst.side, MarketSide::Ask);
    EXPECT_EQ(std::memcmp(dst.symbol, "TSLA", 4), 0);
    EXPECT_EQ(dst.flags[0], -10);
    EXPECT_EQ(dst.flags[1], 500);
    EXPECT_EQ(dst.level_count, 2);
    EXPECT_EQ(dst.levels[0].price, 25000u);
    EXPECT_EQ(dst.levels[0].qty, 100);
    EXPECT_EQ(dst.levels[1].price, 25050u);
    EXPECT_EQ(dst.levels[1].qty, 300);
}

// 3. 边界异常与截断报文安全测试
TEST(SchemaEngineTest, BoundsAndExceptionSafety)
{

    std::array<std::byte, 10>        truncated_buf {}; // 小于固定头部 14 字节
    const std::span<const std::byte> short_span(truncated_buf);

    // span 随机读取越界应抛出 std::out_of_range
    EXPECT_THROW((void)FullMarketSchema::get<4>(short_span), std::out_of_range);
    EXPECT_THROW((void)FullMarketSchema::get<5>(short_span), std::out_of_range);
    EXPECT_THROW((void)(FullMarketSchema::get_element<3, 1>(short_span)), std::out_of_range);

    // 完整反序列化截断报文应安全返回 false
    std::vector<std::byte> dst_storage(sizeof(FullMarketPacket));
    auto&                  dst = *reinterpret_cast<FullMarketPacket*>(dst_storage.data());
    const std::byte*       rp  = truncated_buf.data();
    const std::byte*       re  = truncated_buf.data() + truncated_buf.size();
    EXPECT_FALSE(FullMarketSchema::deserialize(rp, re, dst));
    EXPECT_EQ(rp, truncated_buf.data());
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
