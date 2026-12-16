/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForFixedArrayInteger.cpp 2026-12-07 13:21:24
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"
#include "ForFixedArrayField.hpp"
#include "PodCodeEC.hpp"

#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct ArrayIntegerStruct
    {
        std::uint32_t count {};
        std::uint32_t prices[4];
    };

    using ArrayIntegerBigEndianSchema = Schema<
        FieldInteger<&ArrayIntegerStruct::count>,
        FixedArrayFieldForBuiltin<&ArrayIntegerStruct::prices>
    >;

    using ArrayIntegerLittleEndianSchema = Schema <
        FieldInteger<&ArrayIntegerStruct::count, std::endian::little>,
        FixedArrayFieldForBuiltin<&ArrayIntegerStruct::prices, std::endian::little>
    >;

    template <typename T>
    class CodeECForFixedArrayIntegerTestSuite
        : public testing::Test
    {
    };

    using CodeECForFixedArrayIntegerTestTypes = ::testing::Types<ArrayIntegerBigEndianSchema, ArrayIntegerLittleEndianSchema>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, ArrayIntegerBigEndianSchema>)
            {
                return "ArrayIntegerBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, ArrayIntegerLittleEndianSchema>)
            {
                return "ArrayIntegerLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}


TYPED_TEST_SUITE(CodeECForFixedArrayIntegerTestSuite, CodeECForFixedArrayIntegerTestTypes, NameGenerator);

namespace
{
    // 测试源对象（宿主机视图）
    constexpr ArrayIntegerStruct test_source {
        .count = 3,
        .prices = { 0x11223344, 0x55667788, 0x99AABBCC, 0x00000000 }
    };

    // 1. 小端字节序 (Little-Endian) 预期内存数据（20 字节）
    constexpr std::array<std::byte, sizeof(ArrayIntegerStruct)> expected_little_endian_bytes = {
        std::byte { 0x03 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // count = 3
        std::byte { 0x44 }, std::byte { 0x33 }, std::byte { 0x22 }, std::byte { 0x11 }, // prices[0] = 0x11223344
        std::byte { 0x88 }, std::byte { 0x77 }, std::byte { 0x66 }, std::byte { 0x55 }, // prices[1] = 0x55667788
        std::byte { 0xCC }, std::byte { 0xBB }, std::byte { 0xAA }, std::byte { 0x99 }, // prices[2] = 0x99AABBCC
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }  // prices[3] = 0x00000000
    };

    // 2. 网络字节序 / 大端字节序 (Big-Endian) 预期内存数据（20 字节）
    constexpr std::array<std::byte, sizeof(ArrayIntegerStruct)> expected_big_endian_bytes = {
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x03 }, // count = 3
        std::byte { 0x11 }, std::byte { 0x22 }, std::byte { 0x33 }, std::byte { 0x44 }, // prices[0] = 0x11223344
        std::byte { 0x55 }, std::byte { 0x66 }, std::byte { 0x77 }, std::byte { 0x88 }, // prices[1] = 0x55667788
        std::byte { 0x99 }, std::byte { 0xAA }, std::byte { 0xBB }, std::byte { 0xCC }, // prices[2] = 0x99AABBCC
        std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }  // prices[3] = 0x00000000
    };
}

TYPED_TEST(CodeECForFixedArrayIntegerTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::byte* write_p = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(test_source, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, ArrayIntegerBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, ArrayIntegerLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        ArrayIntegerStruct res {};

        const std::byte* read_p = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);


        ASSERT_EQ(3u, res.count);
        ASSERT_EQ(0x11223344u, res.prices[0]);
        ASSERT_EQ(0x55667788u, res.prices[1]);
        ASSERT_EQ(0x99AABBCCu, res.prices[2]);
        ASSERT_EQ(0x00000000u, res.prices[3]);
    }

    {
        ASSERT_EQ(3u, TypeParam::template get<0>(raw.data()));

        std::array<uint32_t, 4> ele = TypeParam::template get<1>(raw.data());
        ASSERT_EQ(0x11223344u, ele[0]);
        ASSERT_EQ(0x55667788u, ele[1]);
        ASSERT_EQ(0x99AABBCCu, ele[2]);
        ASSERT_EQ(0x00000000u, ele[3]);

        ASSERT_EQ(0x11223344u, (TypeParam::template get_element<1, 0>(raw.data())));
        ASSERT_EQ(0x55667788u, (TypeParam::template get_element<1, 1>(raw.data())));
        ASSERT_EQ(0x99AABBCCu, (TypeParam::template get_element<1, 2>(raw.data())));
        ASSERT_EQ(0x00000000u, (TypeParam::template get_element<1, 3>(raw.data())));
    }
}

TYPED_TEST(CodeECForFixedArrayIntegerTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, ArrayIntegerBigEndianSchema::size> enumStream = []()
        {
            if constexpr (std::is_same_v<ArrayIntegerBigEndianSchema, TypeParam>)
            {
                return expected_big_endian_bytes;
            }

            if constexpr (std::is_same_v<ArrayIntegerLittleEndianSchema, TypeParam>)
            {
                return expected_little_endian_bytes;
            }
        }();

    std::byte* write_p = enumStream.data();
    std::byte* write_end = enumStream.data() + enumStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_little_endian_bytes, enumStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_big_endian_bytes, enumStream);
    }


    ArrayIntegerStruct* pIntegerStruct = reinterpret_cast<ArrayIntegerStruct*>(enumStream.data());

    ASSERT_EQ(3u, pIntegerStruct->count);
    ASSERT_EQ(0x11223344u, pIntegerStruct->prices[0]);
    ASSERT_EQ(0x55667788u, pIntegerStruct->prices[1]);
    ASSERT_EQ(0x99AABBCCu, pIntegerStruct->prices[2]);
    ASSERT_EQ(0x00000000u, pIntegerStruct->prices[3]);

}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
