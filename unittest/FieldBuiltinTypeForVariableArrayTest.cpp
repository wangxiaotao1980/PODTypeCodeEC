/***************************************************************************************************************************************************************
 * @file    FieldBuiltinTypeForVariableArrayTest.cpp 2026-12-19 12:10:42
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 包含尾部柔性数组 T[] 的消息结构体
#pragma warning(push)
#pragma warning(disable : 4200) // 兼容 MSVC 零长/柔性数组扩展警告
struct BatchMessage
{
    uint32_t item_count;
    uint32_t items[];
};
#pragma warning(pop)

using BatchMessageBigEndianField = FieldBuiltInType<&BatchMessage::items,
                                                    std::endian::big,
                                                    [](const BatchMessage& m)
                                                    {
                                                        return m.item_count;
                                                    }>;

using BatchMessageLittleEndianField = FieldBuiltInType<&BatchMessage::items,
                                                       std::endian::little,
                                                       [](const BatchMessage& m)
                                                       {
                                                           return m.item_count;
                                                       }>;

// 1. 静态元信息与动态大小计算测试
TEST(VariableArrayFieldTest, StaticAndDynamicSizes)
{
    static_assert(BatchMessageBigEndianField::field_kind == FieldKind::FlexibleArray);
    static_assert(BatchMessageLittleEndianField::field_kind == FieldKind::FlexibleArray);

    static_assert(BatchMessageBigEndianField::size == 0u);
    static_assert(BatchMessageLittleEndianField::size == 0u);
}

TEST(VariableArrayFieldTest, TestCase0)
{
    uint32_t src_data[11];
    src_data[0] = 10;

    for (uint32_t i = 0u; i < 10u; ++i)
    {
        src_data[i + 1] = i + 1;
    }
    BatchMessage* batchMessage = reinterpret_cast<BatchMessage*>(src_data);


    std::array<std::byte, 40> wire_buf_little {}; // 4 + 12 +12 字节

    // 序列化
    {
        std::span<std::byte> sp { wire_buf_little };

        BatchMessageLittleEndianField::serialize(*batchMessage, sp);
        ASSERT_EQ(10, BatchMessageLittleEndianField::element_count(*batchMessage));
        ASSERT_EQ(40, BatchMessageLittleEndianField::serialized_size(*batchMessage));

        uint32_t* ptr = reinterpret_cast<uint32_t*>(wire_buf_little.data());

        for (uint32_t i = 0u; i < 10u; ++i)
        {
            ASSERT_EQ(src_data[i + 1], ptr[i]);
        }
        EXPECT_EQ(0, sp.size());
    }

    {
        char BatchMessageData[44] = { 0 };
        BatchMessage* pBatchMessage = reinterpret_cast<BatchMessage*>(BatchMessageData);
        pBatchMessage->item_count = 10;

        std::span<const std::byte> sp { wire_buf_little };
        BatchMessageLittleEndianField::deserialize(sp, *pBatchMessage);
        EXPECT_EQ(0, sp.size());

        for (uint32_t i = 0u; i < 10u; ++i)
        {
            ASSERT_EQ(i + 1, pBatchMessage->items[i]);
        }
    }
}

TEST(VariableArrayFieldTest, TestCase1)
{
    uint32_t src_data[11];
    src_data[0] = 10;

    for (uint32_t i = 0u; i < 10u; ++i)
    {
        src_data[i + 1] = i + 1;
    }
    BatchMessage* batchMessage = reinterpret_cast<BatchMessage*>(src_data);

    std::array<std::byte, 40> wire_buf {};
    {

        std::span<std::byte> sp { wire_buf };
        BatchMessageBigEndianField::serialize(*batchMessage, sp);
        ASSERT_EQ(10, BatchMessageBigEndianField::element_count(*batchMessage));
        ASSERT_EQ(40, BatchMessageBigEndianField::serialized_size(*batchMessage));

        uint32_t* ptr = reinterpret_cast<uint32_t*>(wire_buf.data());

        for (uint32_t i = 0u; i < 10u; ++i)
        {
            ASSERT_EQ(src_data[i + 1], byte_swap_integral(ptr[i]));
        }
        EXPECT_EQ(0, sp.size());
    }

    {
        char BatchMessageData[44] = { 0 };
        BatchMessage* pBatchMessage = reinterpret_cast<BatchMessage*>(BatchMessageData);
        pBatchMessage->item_count = 10;

        std::span<const std::byte> sp { wire_buf };
        BatchMessageBigEndianField::deserialize(sp, *pBatchMessage);
        EXPECT_EQ(0, sp.size());
        for (uint32_t i = 0u; i < 10u; ++i)
        {
            ASSERT_EQ(i + 1, pBatchMessage->items[i]);
        }
    }
}


//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
