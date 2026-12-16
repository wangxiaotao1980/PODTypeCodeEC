/***************************************************************************************************************************************************************
 * @file    UniteTestCodeECForFlexibleArrayInteger.cpp 2026-12-03 17:15:30
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"
#include "PodCodeEC.hpp"
#include "ForVariableArrayField.hpp"

#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct FlexibleArrayInteger
    {
        uint32_t count;
        uint32_t data[];
    };

    using FlexibleArrayIntegerBigEndianSchema = Schema
    <
        FieldInteger<&FlexibleArrayInteger::count>,
        VariableArrayFieldForBuiltin
        <
            &FlexibleArrayInteger::data, [](const FlexibleArrayInteger& m)
            {
                return m.count;
            }
        >
    >;

    using FlexibleArrayIntegerLittleEndianSchema = Schema
    <
        FieldInteger<&FlexibleArrayInteger::count, std::endian::little>,
        VariableArrayFieldForBuiltin
        <
            &FlexibleArrayInteger::data, [](const FlexibleArrayInteger& m)
            {
                return m.count;
            },
            std::endian::little
        >
    >;

    template <typename T>
    class CodeECForFlexibleArrayIntegerTestSuite
            : public testing::Test
    {};

    using CodeECForFlexibleArrayIntegerTypes = ::testing::Types<FlexibleArrayIntegerBigEndianSchema, FlexibleArrayIntegerLittleEndianSchema>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, FlexibleArrayIntegerBigEndianSchema>)
            {
                return "MessageBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, FlexibleArrayIntegerLittleEndianSchema>)
            {
                return "MessageLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}

TYPED_TEST_SUITE(CodeECForFlexibleArrayIntegerTestSuite, CodeECForFlexibleArrayIntegerTypes, NameGenerator);

namespace
{
    // 1. 小端字节序 (Little-Endian) 测试数据
    constexpr std::array<std::byte, 16> expected_little_endian_bytes = {
                std::byte { 0x03 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // count = 3
                std::byte { 0x44 }, std::byte { 0x33 }, std::byte { 0x22 }, std::byte { 0x11 }, // data[0] = 0x11223344
                std::byte { 0x88 }, std::byte { 0x77 }, std::byte { 0x66 }, std::byte { 0x55 }, // data[1] = 0x55667788
                std::byte { 0xCC }, std::byte { 0xBB }, std::byte { 0xAA }, std::byte { 0x99 }  // data[2] = 0x99AABBCC
            };

    // 2. 网络字节序 / 大端字节序 (Big-Endian) 测试数据
    constexpr std::array<std::byte, 16> expected_big_endian_bytes = {
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x03 }, // count = 3
                std::byte { 0x11 }, std::byte { 0x22 }, std::byte { 0x33 }, std::byte { 0x44 }, // data[0] = 0x11223344
                std::byte { 0x55 }, std::byte { 0x66 }, std::byte { 0x77 }, std::byte { 0x88 }, // data[1] = 0x55667788
                std::byte { 0x99 }, std::byte { 0xAA }, std::byte { 0xBB }, std::byte { 0xCC }  // data[2] = 0x99AABBCC
            };
}

TYPED_TEST(CodeECForFlexibleArrayIntegerTestSuite, BasicTestCase)
{
    ASSERT_EQ(offsetof(FlexibleArrayInteger, count), TypeParam::template offset<0>());
    ASSERT_EQ(offsetof(FlexibleArrayInteger, data), TypeParam::template offset<1>());

    static_assert(offsetof(FlexibleArrayInteger, count) == TypeParam::template offset<0>());
    static_assert(offsetof(FlexibleArrayInteger, data) == TypeParam::template offset<1>());

    const FlexibleArrayInteger* podMessage = []()
        {
            if constexpr (std::endian::native == std::endian::little)
            {
                return reinterpret_cast<const FlexibleArrayInteger*>(&expected_little_endian_bytes);
            }

            if constexpr (std::endian::native == std::endian::big)
            {
                return reinterpret_cast<const FlexibleArrayInteger*>(&expected_big_endian_bytes);
            }
        }();

    ASSERT_EQ(16, TypeParam::serialized_size(*podMessage));
}

TYPED_TEST(CodeECForFlexibleArrayIntegerTestSuite, SerialationAndDeSerialationTestCase)
{
    const FlexibleArrayInteger* podMessage = []()
    {
        if constexpr (std::endian::native == std::endian::little)
        {
            return reinterpret_cast<const FlexibleArrayInteger*>(&expected_little_endian_bytes);
        }

        if constexpr (std::endian::native == std::endian::big)
        {
            return reinterpret_cast<const FlexibleArrayInteger*>(&expected_big_endian_bytes);
        }
    }();

    ASSERT_EQ(3u, podMessage->count);
    ASSERT_EQ(0x11223344u, podMessage->data[0]);
    ASSERT_EQ(0x55667788u, podMessage->data[1]);
    ASSERT_EQ(0x99AABBCCu, podMessage->data[2]);

    std::array<std::byte, 16> raw {};
    {
        std::byte* write_p   = raw.data();
        std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(*podMessage, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, FlexibleArrayIntegerBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, FlexibleArrayIntegerLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        std::byte             rawByte[16];
        FlexibleArrayInteger* message = reinterpret_cast<FlexibleArrayInteger*>(rawByte);

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, *message));

        ASSERT_EQ(3u, message->count);
        ASSERT_EQ(0x11223344u, message->data[0]);
        ASSERT_EQ(0x55667788u, message->data[1]);
        ASSERT_EQ(0x99AABBCCu, message->data[2]);
    }

    {
        auto count = TypeParam::template get<0>(raw.data());
        ASSERT_EQ(podMessage->count, count);

        std::vector<std::uint32_t> datas = TypeParam::template get<1>(std::span<const std::byte> { raw });
        ASSERT_EQ(3, datas.size());
        ASSERT_EQ(0x11223344u, datas[0]);
        ASSERT_EQ(0x55667788u, datas[1]);
        ASSERT_EQ(0x99AABBCCu, datas[2]);

        std::uint32_t data0 = TypeParam::template get_element<1, 0>(std::span<const std::byte> { raw });
        ASSERT_EQ(0x11223344u, data0);
        std::uint32_t data1 = TypeParam::template get_element<1, 1>(std::span<const std::byte> { raw });
        ASSERT_EQ(0x55667788u, data1);
        std::uint32_t data2 = TypeParam::template get_element<1, 2>(std::span<const std::byte> { raw });
        ASSERT_EQ(0x99AABBCCu, data2);

    }
}

TYPED_TEST(CodeECForFlexibleArrayIntegerTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, 16> messageStream = []()
    {
        if constexpr (std::is_same_v<FlexibleArrayIntegerBigEndianSchema, TypeParam>)
        {
            return expected_big_endian_bytes;
        }

        if constexpr (std::is_same_v<FlexibleArrayIntegerLittleEndianSchema, TypeParam>)
        {
            return expected_little_endian_bytes;
        }
    }();

    std::byte* write_p   = messageStream.data();
    std::byte* write_end = messageStream.data() + messageStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);

    const FlexibleArrayInteger* pMessageStruct = reinterpret_cast<FlexibleArrayInteger*>(messageStream.data());

    ASSERT_EQ(3u, pMessageStruct->count);
    ASSERT_EQ(0x11223344u, pMessageStruct->data[0]);
    ASSERT_EQ(0x55667788u, pMessageStruct->data[1]);
    ASSERT_EQ(0x99AABBCCu, pMessageStruct->data[2]);

    // pMessageStruct 是个变长数组，这个函数返回真实需要的内存长度
    ASSERT_EQ(16, TypeParam::serialized_size(*pMessageStruct));

    // 静态编译不通过
    // static_assert(16 == TypeParam::serialized_size(*pMessageStruct));
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
