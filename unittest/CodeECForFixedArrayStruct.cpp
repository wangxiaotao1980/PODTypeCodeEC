/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForFixedArrayStruct.cpp 2026-11-28 08:14:18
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

    struct ArrayStruct
    {
        std::uint32_t            seq {};
        std::array<PriceInfo, 2> priceInfos;
    };

    using ArrayStructBigEndianSchema = Schema<
        FieldBuiltInType<&ArrayStruct::seq>,
        FieldStructType<&ArrayStruct::priceInfos, PriceInfoBigEndianSchema>
    >;

    using ArrayStructLittleEndianSchema = Schema<
        FieldBuiltInType<&ArrayStruct::seq, std::endian::little>,
        FieldStructType<&ArrayStruct::priceInfos, PriceInfoLittleEndianSchema>
    >;

    template <typename T>
    class CodeECForFixedArrayStructTestSuite
            : public testing::Test
    {
    public:
        static void SetUpTestSuite()
        {}
    };

    using CodeECForFixedArrayStructTestTypes = ::testing::Types<ArrayStructBigEndianSchema, ArrayStructLittleEndianSchema>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, ArrayStructBigEndianSchema>)
            {
                return "ArrayStructBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, ArrayStructLittleEndianSchema>)
            {
                return "ArrayStructLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

TYPED_TEST_SUITE(CodeECForFixedArrayStructTestSuite, CodeECForFixedArrayStructTestTypes, NameGenerator);

namespace
{
    // 1. 构造测试数据
    ArrayStruct testData {
                0x11223344, // 287454020
                { {
                        { 0x01020304, 0x05060708 }, // { price = 16909060 qty = 84281096 }
                        { 0xAABBCCDD, 0xEEFF0011 }  // 	{price=2864434397 qty=4009689105 }

                    } }
            };

    // 1. 大端序 (Big-Endian) 预期结果
    constexpr std::array<std::byte, ArrayStructBigEndianSchema::size> expected_big_endian_bytes {
                std::byte { 0x11 }, std::byte { 0x22 }, std::byte { 0x33 }, std::byte { 0x44 }, // seq
                std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 }, // priceInfos[0].price
                std::byte { 0x05 }, std::byte { 0x06 }, std::byte { 0x07 }, std::byte { 0x08 }, // priceInfos[0].qty
                std::byte { 0xAA }, std::byte { 0xBB }, std::byte { 0xCC }, std::byte { 0xDD }, // priceInfos[1].price
                std::byte { 0xEE }, std::byte { 0xFF }, std::byte { 0x00 }, std::byte { 0x11 }  // priceInfos[1].qty
            };

    // 2. 小端序 (Little-Endian) 预期结果
    constexpr std::array<std::byte, ArrayStructLittleEndianSchema::size> expected_little_endian_bytes {
                std::byte { 0x44 }, std::byte { 0x33 }, std::byte { 0x22 }, std::byte { 0x11 }, // seq
                std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 }, // priceInfos[0].price
                std::byte { 0x08 }, std::byte { 0x07 }, std::byte { 0x06 }, std::byte { 0x05 }, // priceInfos[0].qty
                std::byte { 0xDD }, std::byte { 0xCC }, std::byte { 0xBB }, std::byte { 0xAA }, // priceInfos[1].price
                std::byte { 0x11 }, std::byte { 0x00 }, std::byte { 0xFF }, std::byte { 0xEE }  // priceInfos[1].qty
            };
}

TYPED_TEST(CodeECForFixedArrayStructTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(testData, sp));

        if constexpr (std::is_same_v<TypeParam, ArrayStructBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, ArrayStructLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        ArrayStruct res {};

        std::span<const std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(287454020, res.seq);

        std::array<PriceInfo, 2> ele = TypeParam::template get<1>(std::span<const std::byte> { raw });
        ASSERT_EQ(16909060u, ele[0].price);
        ASSERT_EQ(84281096u, ele[0].qty);
        ASSERT_EQ(2864434397u, ele[1].price);
        ASSERT_EQ(4009689105u, ele[1].qty);
    }

    {
        ASSERT_EQ(287454020, TypeParam::template get<0>(std::span<const std::byte>{ raw }));

        std::array<PriceInfo, 2> ele = TypeParam::template get<1>(std::span<const std::byte> { raw });
        ASSERT_EQ(16909060u, ele[0].price);
        ASSERT_EQ(84281096u, ele[0].qty);
        ASSERT_EQ(2864434397u, ele[1].price);
        ASSERT_EQ(4009689105u, ele[1].qty);

        auto ele0 = TypeParam::template get_element<1u, 0u>(std::span<const std::byte> { raw });
        ASSERT_EQ(16909060u, ele0.price);
        ASSERT_EQ(84281096u, ele0.qty);

        auto ele1 = TypeParam::template get_element<1u, 1u>(std::span<const std::byte> { raw });
        ASSERT_EQ(2864434397u, ele1.price);
        ASSERT_EQ(4009689105u, ele1.qty);
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
