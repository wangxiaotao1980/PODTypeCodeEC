/***************************************************************************************************************************************************************
 * @file    CodeECForFlexibleArrayStruct.cpp 2026-12-08 13:46:42
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"
#include "ForFieldStructType.hpp"
#include "SchemaForStruct.hpp"

#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct PriceInfo
    {
        std::uint32_t price {};
        std::uint32_t qty {};
    };

    using PriceInfoBigEndianSchema = Schema<
        FieldBuiltInType<&PriceInfo::price>,
        FieldBuiltInType<&PriceInfo::qty>
    >;

    using PriceInfoLittleEndianSchema = Schema<
        FieldBuiltInType<&PriceInfo::price, std::endian::little>,
        FieldBuiltInType<&PriceInfo::qty, std::endian::little>
    >;

    struct Message
    {
        uint32_t  count;
        PriceInfo data[];
    };

    using MessageBigEndianSchema = Schema
    <
        FieldBuiltInType<&Message::count>,
        FieldStructType
        <
            &Message::data, PriceInfoBigEndianSchema,
            [](const Message& m)
            {
                return m.count;
            }
        >
    >;

    using MessageLittleEndianSchema = Schema
    <
        FieldBuiltInType<&Message::count, std::endian::little>,
        FieldStructType
        <
            &Message::data, PriceInfoLittleEndianSchema,
            [](const Message& m)
            {
                return m.count;
            }

        >
    >;
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <typename T>
class CodeECForFlexibleArrayStructTestSuite
        : public testing::Test
{};

using CodeECForFlexibleArrayStructTestTypes = ::testing::Types<MessageBigEndianSchema, MessageLittleEndianSchema>;
TYPED_TEST_SUITE(CodeECForFlexibleArrayStructTestSuite, CodeECForFlexibleArrayStructTestTypes);

namespace
{
    constexpr std::array<std::byte, 20> kBigEndianBytes = {
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x02 }, // count = 2
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x64 }, // data[0].price = 100
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x32 }, // data[0].qty = 50
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x69 }, // data[1].price = 105
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x14 }  // data[1].qty = 20
            };

    constexpr std::array<std::byte, 20> kLittleEndianBytes = {
                std::byte { 0x02 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // count = 2
                std::byte { 0x64 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // data[0].price = 100
                std::byte { 0x32 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // data[0].qty = 50
                std::byte { 0x69 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // data[1].price = 105
                std::byte { 0x14 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }  // data[1].qty = 20
            };
}

TYPED_TEST(CodeECForFlexibleArrayStructTestSuite, TestCase0)
{
    const Message* podMessage = reinterpret_cast<const Message*>(&kLittleEndianBytes);

    std::array<std::byte, 20> raw {};
    {
        ASSERT_EQ(2u, podMessage->count);
        ASSERT_EQ(100, podMessage->data[0].price);
        ASSERT_EQ(50, podMessage->data[0].qty);
        ASSERT_EQ(105, podMessage->data[1].price);
        ASSERT_EQ(20, podMessage->data[1].qty);

        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(*podMessage, sp));

        if constexpr (std::is_same_v<TypeParam, MessageBigEndianSchema>)
        {
            ASSERT_EQ(kBigEndianBytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, MessageLittleEndianSchema>)
        {
            ASSERT_EQ(kLittleEndianBytes, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        std::byte rawByte[20] = { std::byte { 00 } };
        Message*  message     = reinterpret_cast<Message*>(rawByte);

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, *message));

        ASSERT_EQ(2u, message->count);
        ASSERT_EQ(100, message->data[0].price);
        ASSERT_EQ(50, message->data[0].qty);
        ASSERT_EQ(105, message->data[1].price);
        ASSERT_EQ(20, message->data[1].qty);
    }

    {
        auto count = TypeParam::template get<0>(std::span<const std::byte> { raw });
        ASSERT_EQ(podMessage->count, count);

        std::vector<PriceInfo> datas = TypeParam::template get<1>(std::span<const std::byte> { raw });
        ASSERT_EQ(2u, datas.size());
        ASSERT_EQ(100, datas[0].price);
        ASSERT_EQ(50, datas[0].qty);
        ASSERT_EQ(105, datas[1].price);
        ASSERT_EQ(20, datas[1].qty);

        //编译不通过
        //PriceInfo data00 = TypeParam::template get_element<1, 0>(raw.data());

        PriceInfo data0 = TypeParam::template get_element<1, 0>(std::span<const std::byte> { raw });
        ASSERT_EQ(100, data0.price);
        ASSERT_EQ(50, data0.qty);

        PriceInfo data1 = TypeParam::template get_element<1, 1>(std::span<const std::byte> { raw });
        ASSERT_EQ(105, data1.price);
        ASSERT_EQ(20, data1.qty);
    }
}

TYPED_TEST(CodeECForFlexibleArrayStructTestSuite, TestCase1)
{
    //std::array<std::byte, 20> messageStream = []()
    //{
    //    if constexpr (std::is_same_v<MessageBigEndianSchema, TypeParam>)
    //    {
    //        return kBigEndianBytes;
    //    }

    //    if constexpr (std::is_same_v<MessageLittleEndianSchema, TypeParam>)
    //    {
    //        return kLittleEndianBytes;
    //    }
    //}();

    //std::byte* write_p   = messageStream.data();
    //std::byte* write_end = messageStream.data() + messageStream.size();

    //ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    //ASSERT_EQ(write_p, write_end);

    //const Message* message = reinterpret_cast<Message*>(messageStream.data());

    //ASSERT_EQ(2u, message->count);
    //ASSERT_EQ(100, message->data[0].price);
    //ASSERT_EQ(50, message->data[0].qty);
    //ASSERT_EQ(105, message->data[1].price);
    //ASSERT_EQ(20, message->data[1].qty);
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
