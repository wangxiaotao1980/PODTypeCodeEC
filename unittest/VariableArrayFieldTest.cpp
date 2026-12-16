/***************************************************************************************************************************************************************
 * @file    VariableArrayFieldTest.cpp 2026-12-13 14:24:31
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"
#include "ForFieldInteger.hpp"
#include "ForVariableArrayField.hpp"

#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct EntryItem
    {
        uint16_t id;
        int32_t  val;
    };

    struct EntryItemSchema
    {
        static constexpr std::size_t size = 6;

        template <WirePolicy Policy = CheckedPolicy>
        static bool deserialize(const std::byte*& p, const std::byte* end, EntryItem& item) noexcept
        {
            return FieldInteger<&EntryItem::id, std::endian::big>::template deserialize<Policy>(p, end, item) &&
                    FieldInteger<&EntryItem::val, std::endian::big>::template deserialize<Policy>(p, end, item);
        }

        template <WirePolicy Policy = CheckedPolicy>
        static bool serialize(const EntryItem& item, std::byte*& p, const std::byte* end) noexcept
        {
            return FieldInteger<&EntryItem::id, std::endian::big>::template serialize<Policy>(item, p, end) &&
                    FieldInteger<&EntryItem::val, std::endian::big>::template serialize<Policy>(item, p, end);
        }

        template <WirePolicy Policy = CheckedPolicy>
        static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
        {
            return FieldInteger<&EntryItem::id, std::endian::big>::template convert_in_place<Policy>(p, end) &&
                    FieldInteger<&EntryItem::val, std::endian::big>::template convert_in_place<Policy>(p, end);
        }
    };

    // 包含尾部柔性数组 T[] 的消息结构体
#pragma warning(push)
#pragma warning(disable : 4200) // 兼容 MSVC 零长/柔性数组扩展警告
    struct BatchMessage
    {
        uint16_t  item_count;
        EntryItem items[];
    };
#pragma warning(pop)

    using CountField = FieldInteger<&BatchMessage::item_count, std::endian::big>;
    using ItemsField = VariableArrayFieldForStruct<
        &BatchMessage::items,
        [](const BatchMessage& m) -> uint16_t
        {
            return m.item_count;
        },
        EntryItemSchema
    >;

    // 辅助分配器：为带柔性数组的 BatchMessage 分配足够的连续字节缓冲区
    struct AlignedMsgBuffer
    {
        std::vector<std::byte> storage;

        explicit AlignedMsgBuffer(const std::size_t item_cnt)
            : storage(sizeof(BatchMessage) + item_cnt * sizeof(EntryItem))
        {}

        BatchMessage& msg() noexcept
        {
            return *reinterpret_cast<BatchMessage*>(storage.data());
        }
    };
}

// 1. 静态元信息与动态大小计算测试
TEST(VariableArrayFieldTest, StaticAndDynamicSizes)
{
    static_assert(ItemsField::size == 0);
    static_assert(ItemsField::is_variable_array);

    AlignedMsgBuffer buf(3);
    buf.msg().item_count = 3;

    EXPECT_EQ(ItemsField::element_count(buf.msg()), 3u);
    EXPECT_EQ(ItemsField::serialized_size(buf.msg()), 18u); // 3 * 6 = 18 字节
}

// 2. 序列化、反序列化闭环测试（含 0 个元素边界）
TEST(VariableArrayFieldTest, SerializeAndDeserializeRoundTrip)
{
    // 1) 常规 2 个元素测试
    {
        AlignedMsgBuffer src_buf(2);
        auto&            src = src_buf.msg();
        src.item_count       = 2;
        src.items[0]         = EntryItem { .id = 10, .val = -100 };
        src.items[1]         = EntryItem { .id = 20, .val = 2000 };

        std::array<std::byte, 2 + 12> wire {}; // 2B count + 2*6B items = 14B
        std::byte*                    wp = wire.data();
        const std::byte*              we = wire.data() + wire.size();

        ASSERT_TRUE(CountField::serialize(src, wp, we));
        ASSERT_TRUE(ItemsField::serialize(src, wp, we));
        EXPECT_EQ(wp, we);

        // 反序列化
        AlignedMsgBuffer dst_buf(2);
        auto&            dst = dst_buf.msg();
        const std::byte* rp  = wire.data();
        const std::byte* re  = wire.data() + wire.size();

        ASSERT_TRUE(CountField::deserialize(rp, re, dst));
        ASSERT_EQ(dst.item_count, 2);
        ASSERT_TRUE(ItemsField::deserialize(rp, re, dst));
        EXPECT_EQ(rp, re);

        EXPECT_EQ(dst.items[0].id, 10);
        EXPECT_EQ(dst.items[0].val, -100);
        EXPECT_EQ(dst.items[1].id, 20);
        EXPECT_EQ(dst.items[1].val, 2000);
    }

    // 2) 0 个元素空变长数组测试
    {
        AlignedMsgBuffer empty_src(0);
        empty_src.msg().item_count = 0;

        std::array<std::byte, 2> wire {};
        std::byte*               wp = wire.data();
        const std::byte*         we = wire.data() + wire.size();
        ASSERT_TRUE(CountField::serialize(empty_src.msg(), wp, we));
        ASSERT_TRUE(ItemsField::serialize(empty_src.msg(), wp, we));
        EXPECT_EQ(wp, we);

        AlignedMsgBuffer empty_dst(0);
        const std::byte* rp = wire.data();
        ASSERT_TRUE(CountField::deserialize(rp, we, empty_dst.msg()));
        ASSERT_TRUE(ItemsField::deserialize(rp, we, empty_dst.msg()));
        EXPECT_EQ(rp, we);
    }
}

// 3. 零拷贝 span 视图 get() 与 get_element<I>() 随机访问测试
TEST(VariableArrayFieldTest, SpanGetAndGetElement)
{
    AlignedMsgBuffer src_buf(2);
    auto&            src = src_buf.msg();
    src.item_count       = 2;
    src.items[0]         = EntryItem { .id = 1, .val = 111 };
    src.items[1]         = EntryItem { .id = 2, .val = 222 };

    std::array<std::byte, 12> payload {};
    std::byte*                wp = payload.data();
    const std::byte*          we = payload.data() + payload.size();
    ASSERT_TRUE(ItemsField::serialize(src, wp, we));

    const std::span<const std::byte> span_view(payload);

    // 整体提取为 vector
    const auto vec = ItemsField::get(span_view);
    ASSERT_EQ(vec.size(), 2u);
    EXPECT_EQ(vec[0].id, 1);
    EXPECT_EQ(vec[0].val, 111);
    EXPECT_EQ(vec[1].id, 2);
    EXPECT_EQ(vec[1].val, 222);

    // 按编译期索引提取单个元素
    const auto second = ItemsField::get_element<1>(span_view);
    EXPECT_EQ(second.id, 2);
    EXPECT_EQ(second.val, 222);

    // 越界索引或长度不整除应抛出 std::out_of_range
    EXPECT_THROW((void)ItemsField::get_element<2>(span_view), std::out_of_range);
    EXPECT_THROW((void)ItemsField::get(span_view.subspan(0, 5)), std::out_of_range);

}

// 4. 原地转换（convert_in_place）与截断/多余字节异常拦截测试
TEST(VariableArrayFieldTest, ConvertInPlaceAndErrorCases)
{
    // 1) 原地转换
    std::array<std::byte, 6> item_bytes = {
                std::byte { 0x00 }, std::byte { 0x07 },                                 // id = 7
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x01 }, std::byte { 0x00 } // val = 256
            };
    std::byte*       cp = item_bytes.data();
    const std::byte* ce = item_bytes.data() + item_bytes.size();
    ASSERT_TRUE(ItemsField::convert_in_place(cp, ce));
    EXPECT_EQ(cp, ce);

    uint16_t host_id  = 0;
    int32_t  host_val = 0;
    std::memcpy(&host_id, item_bytes.data(), 2);
    std::memcpy(&host_val, item_bytes.data() + 2, 4);
    EXPECT_EQ(host_id, 7);
    EXPECT_EQ(host_val, 256);

    // 2) 非整除长度原地转换应拦截返回 false
    std::byte* bad_cp = item_bytes.data();
    EXPECT_FALSE(ItemsField::convert_in_place(bad_cp, item_bytes.data() + 5));

    // 3) deserialize 时实际字节数与 item_count 不符（多出或少于）均应返回 false
    AlignedMsgBuffer msg_buf(2);
    msg_buf.msg().item_count = 2; // 期望 12 字节

    const std::array<std::byte, 13> extra_byte_buf {}; // 13 字节（多 1 字节）
    const std::byte*                rp = extra_byte_buf.data();
    EXPECT_FALSE(ItemsField::deserialize(rp, extra_byte_buf.data() + 13, msg_buf.msg()));
    EXPECT_FALSE(ItemsField::deserialize(rp, extra_byte_buf.data() + 11, msg_buf.msg()));

}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
