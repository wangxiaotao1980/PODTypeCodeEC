/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForFixedArrayFloat.cpp 2026-12-08 10:39:32
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"
#include "SchemaForStruct.hpp"


#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct ArrayFloatStruct
    {
        std::uint32_t count {};
        float         prices[8];
    };

    using ArrayFloatStructBigEndianSchema = Schema<
        FieldBuiltInType<&ArrayFloatStruct::count>,
        FieldBuiltInType<&ArrayFloatStruct::prices>
    >;

    using ArrayFloatStructLittleEndianSchema = Schema<
        FieldBuiltInType<&ArrayFloatStruct::count, std::endian::little>,
        FieldBuiltInType<&ArrayFloatStruct::prices, std::endian::little>
    >;


    template <typename T>
    class CodeECForFixedArrayFloatTestSuiteTestSuite
        : public testing::Test
    {
    };

    using CodeECForFixedArrayFloatTypes = ::testing::Types<ArrayFloatStructBigEndianSchema, ArrayFloatStructLittleEndianSchema>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, ArrayFloatStructBigEndianSchema>)
            {
                return "ArrayFloatStructBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, ArrayFloatStructLittleEndianSchema>)
            {
                return "ArrayFloatStructLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

TYPED_TEST_SUITE(CodeECForFixedArrayFloatTestSuiteTestSuite, CodeECForFixedArrayFloatTypes, NameGenerator);

namespace
{
    constexpr ArrayFloatStruct test_source
            {
                .count  = 3,
                .prices = { 12.5f, -3.25f, 100.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, }
            };

    constexpr std::array<std::byte, 36> kLittleEndianBytes = {
                std::byte { 0x03 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // count = 3
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x48 }, std::byte { 0x41 }, // prices[0] = 12.5f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x50 }, std::byte { 0xC0 }, // prices[1] = -3.25f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0xC8 }, std::byte { 0x42 }, // prices[2] = 100.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[3] = 0.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[4] = 0.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[5] = 0.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[6] = 0.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[7] = 0.0f
            };

    constexpr std::array<std::byte, 36> kBigEndianBytes = {
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x03 }, // count = 3
                std::byte { 0x41 }, std::byte { 0x48 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[0] = 12.5f
                std::byte { 0xC0 }, std::byte { 0x50 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[1] = -3.25f
                std::byte { 0x42 }, std::byte { 0xC8 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[2] = 100.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[3] = 0.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[4] = 0.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[5] = 0.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[6] = 0.0f
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, // prices[7] = 0.0f
            };
}

TYPED_TEST(CodeECForFixedArrayFloatTestSuiteTestSuite, TestCase0)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(test_source, sp));

        if constexpr (std::is_same_v<TypeParam, ArrayFloatStructBigEndianSchema>)
        {
            ASSERT_EQ(kBigEndianBytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, ArrayFloatStructLittleEndianSchema>)
        {
            ASSERT_EQ(kLittleEndianBytes, raw);
        }

        ASSERT_TRUE(sp.empty());
    }
    {
        ArrayFloatStruct res {};

        std::span<const std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(3u, res.count);
        ASSERT_FLOAT_EQ(12.5f, res.prices[0]);
        ASSERT_FLOAT_EQ(-3.25f, res.prices[1]);
        ASSERT_FLOAT_EQ(100.0f, res.prices[2]);
        ASSERT_FLOAT_EQ(0.0f, res.prices[3]);
        ASSERT_FLOAT_EQ(0.0f, res.prices[4]);
        ASSERT_FLOAT_EQ(0.0f, res.prices[5]);
        ASSERT_FLOAT_EQ(0.0f, res.prices[6]);
        ASSERT_FLOAT_EQ(0.0f, res.prices[7]);
    }
    {
        ASSERT_EQ(3u, TypeParam::template get<0>(std::span<const std::byte> { raw }));

        std::array<float, 8> prices = TypeParam::template get<1>(std::span<const std::byte> { raw });
        ASSERT_FLOAT_EQ(12.5f, prices[0]);
        ASSERT_FLOAT_EQ(-3.25f, prices[1]);
        ASSERT_FLOAT_EQ(100.0f, prices[2]);
        ASSERT_FLOAT_EQ(0.0f, prices[3]);
        ASSERT_FLOAT_EQ(0.0f, prices[4]);
        ASSERT_FLOAT_EQ(0.0f, prices[5]);
        ASSERT_FLOAT_EQ(0.0f, prices[6]);
        ASSERT_FLOAT_EQ(0.0f, prices[7]);

        ASSERT_FLOAT_EQ(12.5f, (TypeParam::template get_element<1, 0>(std::span<const std::byte> { raw })));
        ASSERT_FLOAT_EQ(-3.25f, (TypeParam::template get_element<1, 1>(std::span<const std::byte> { raw })));
        ASSERT_FLOAT_EQ(100.0f, (TypeParam::template get_element<1, 2>(std::span<const std::byte> { raw })));
        ASSERT_FLOAT_EQ(0.0f, (TypeParam::template get_element<1, 3>(std::span<const std::byte> { raw })));
        ASSERT_FLOAT_EQ(0.0f, (TypeParam::template get_element<1, 4>(std::span<const std::byte> { raw })));
        ASSERT_FLOAT_EQ(0.0f, (TypeParam::template get_element<1, 5>(std::span<const std::byte> { raw })));
        ASSERT_FLOAT_EQ(0.0f, (TypeParam::template get_element<1, 6>(std::span<const std::byte> { raw })));
        ASSERT_FLOAT_EQ(0.0f, (TypeParam::template get_element<1, 7>(std::span<const std::byte> { raw })));
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
