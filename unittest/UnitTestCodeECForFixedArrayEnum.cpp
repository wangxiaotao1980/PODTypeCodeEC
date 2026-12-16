/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForFixedArrayEnum.cpp 2026-12-08 11:59:18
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
    enum class Side : std::uint8_t
    {
        Unknown = 0,
        Buy     = 1,
        Sell    = 2
    };

    struct ArrayEnumStruct
    {
        std::uint32_t count {};
        Side          prices[4];
    };

    using ArrayEnumStructBigEndianSchema = Schema<
        FieldInteger<&ArrayEnumStruct::count>,
        FixedArrayFieldForBuiltin<&ArrayEnumStruct::prices>
    >;

    using ArrayEnumStructLittleEndianSchema = Schema<
        FieldInteger<&ArrayEnumStruct::count, std::endian::little>,
        FixedArrayFieldForBuiltin<&ArrayEnumStruct::prices, std::endian::little>
    >;

    template <typename T>
    class CodeECForFixedArrayEnumTestSuite
        : public testing::Test
    {
    };
    using CodeECForFixedArrayEnumTestTypes = ::testing::Types<ArrayEnumStructBigEndianSchema, ArrayEnumStructLittleEndianSchema>;


    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, ArrayEnumStructBigEndianSchema>)
            {
                return "ArrayEnumStructBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, ArrayEnumStructLittleEndianSchema>)
            {
                return "ArrayEnumStructLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };

}

TYPED_TEST_SUITE(CodeECForFixedArrayEnumTestSuite, CodeECForFixedArrayEnumTestTypes, NameGenerator);
namespace
{
    constexpr ArrayEnumStruct test_source {
        .count = 2,
        .prices = { Side::Buy, Side::Sell, Side::Unknown, Side::Unknown }
    };

    constexpr std::array<std::byte, 8> kLittleEndianBytes = {
                std::byte { 0x02 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // count = 2
                std::byte { 0x01 },                                                    // prices[0] = Side::Buy
                std::byte { 0x02 },                                                    // prices[1] = Side::Sell
                std::byte { 0x00 },                                                    // prices[2] = Side::Unknown
                std::byte { 0x00 }                                                     // prices[3] = Side::Unknown
    };

    constexpr std::array<std::byte, 8> kBigEndianBytes = {
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x02 }, // count = 2
                std::byte { 0x01 },                                                    // prices[0] = Side::Buy
                std::byte { 0x02 },                                                    // prices[1] = Side::Sell
                std::byte { 0x00 },                                                    // prices[2] = Side::Unknown
                std::byte { 0x00 }                                                     // prices[3] = Side::Unknown
    };
}
TYPED_TEST(CodeECForFixedArrayEnumTestSuite, TestCase0)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::byte* write_p = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(test_source, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, ArrayEnumStructBigEndianSchema>)
        {
            ASSERT_EQ(kBigEndianBytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, ArrayEnumStructLittleEndianSchema>)
        {
            ASSERT_EQ(kLittleEndianBytes, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }
    {
        ArrayEnumStruct res {};

        const std::byte* read_p = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(2u, res.count);
        ASSERT_EQ(Side::Buy, res.prices[0]);
        ASSERT_EQ(Side::Sell, res.prices[1]);
        ASSERT_EQ(Side::Unknown, res.prices[2]);
        ASSERT_EQ(Side::Unknown, res.prices[3]);
    }

    {
        ASSERT_EQ(2u, TypeParam::template get<0>(raw.data()));

        std::array<Side, 4> prices = TypeParam::template get<1>(raw.data());
        ASSERT_EQ(Side::Buy, prices[0]);
        ASSERT_EQ(Side::Sell, prices[1]);
        ASSERT_EQ(Side::Unknown, prices[2]);
        ASSERT_EQ(Side::Unknown, prices[3]);

        ASSERT_EQ(Side::Buy, (TypeParam::template get_element<1, 0>(raw.data())));
        ASSERT_EQ(Side::Sell, (TypeParam::template get_element<1, 1>(raw.data())));
        ASSERT_EQ(Side::Unknown, (TypeParam::template get_element<1, 2>(raw.data())));
        ASSERT_EQ(Side::Unknown, (TypeParam::template get_element<1, 3>(raw.data())));
    }
}

TYPED_TEST(CodeECForFixedArrayEnumTestSuite, TestCase1)
{
    std::array<std::byte, ArrayEnumStructBigEndianSchema::size> enumStream = []()
        {
            if constexpr (std::is_same_v<ArrayEnumStructBigEndianSchema, TypeParam>)
            {
                return kBigEndianBytes;
            }

            if constexpr (std::is_same_v<ArrayEnumStructLittleEndianSchema, TypeParam>)
            {
                return kLittleEndianBytes;
            }
        }();

    std::byte* write_p = enumStream.data();
    std::byte* write_end = enumStream.data() + enumStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(kLittleEndianBytes, enumStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(kBigEndianBytes, enumStream);
    }

    const ArrayEnumStruct* pod = reinterpret_cast<ArrayEnumStruct*>(enumStream.data());

    ASSERT_EQ(2u, pod->count);
    ASSERT_EQ(Side::Buy, pod->prices[0]);
    ASSERT_EQ(Side::Sell, pod->prices[1]);
    ASSERT_EQ(Side::Unknown, pod->prices[2]);
    ASSERT_EQ(Side::Unknown, pod->prices[3]);
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
