/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForFixedArrayStruct.cpp 2026-11-28 08:14:18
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
    struct PriceInfo
    {
        std::uint32_t price {};
        std::uint32_t qty {};
    };

    using PriceInfoBigEndianSchema = Schema<
        FieldInteger<&PriceInfo::price>,
        FieldInteger<&PriceInfo::qty>
    >;

    using PriceInfoLittleEndianSchema = Schema<
        FieldInteger<&PriceInfo::price, std::endian::little>,
        FieldInteger<&PriceInfo::qty, std::endian::little>
    >;

    struct ArrayStruct
    {
        std::uint32_t            seq {};
        std::array<PriceInfo, 2> priceInfos;
    };

    using ArrayStructBigEndianSchema = Schema<
        FieldInteger<&ArrayStruct::seq>,
        FixedArrayFieldForStruct<&ArrayStruct::priceInfos, PriceInfoBigEndianSchema>
    >;

    using ArrayStructLittleEndianSchema = Schema<
        FieldInteger<&ArrayStruct::seq, std::endian::little>,
        FixedArrayFieldForStruct<&ArrayStruct::priceInfos, PriceInfoLittleEndianSchema>
    >;

    template <typename T>
    class CodeECForFixedArrayStructTestSuite
        : public testing::Test
    {
    public:
        static void SetUpTestSuite()
        {
        }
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
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(testData, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, ArrayStructBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, ArrayStructLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        ArrayStruct res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(287454020, res.seq);

        std::array<PriceInfo, 2> ele = TypeParam::template get<1>(raw.data());
        ASSERT_EQ(16909060u, res.priceInfos[0].price);
        ASSERT_EQ(84281096u, res.priceInfos[0].qty);
        ASSERT_EQ(2864434397u, res.priceInfos[1].price);
        ASSERT_EQ(4009689105u, res.priceInfos[1].qty);
    }

    {
        ASSERT_EQ(287454020, TypeParam::template get<0>(raw.data()));

        std::array<PriceInfo, 2> ele = TypeParam::template get<1>(raw.data());
        ASSERT_EQ(16909060u, ele[0].price);
        ASSERT_EQ(84281096u, ele[0].qty);
        ASSERT_EQ(2864434397u, ele[1].price);
        ASSERT_EQ(4009689105u, ele[1].qty);

        auto ele0 = TypeParam::template get_element<1u, 0u>(raw.data());
        ASSERT_EQ(16909060u, ele0.price);
        ASSERT_EQ(84281096u, ele0.qty);

        auto ele1 = TypeParam::template get_element<1u, 1u>(raw.data());
        ASSERT_EQ(2864434397u, ele1.price);
        ASSERT_EQ(4009689105u, ele1.qty);
    }
}

TYPED_TEST(CodeECForFixedArrayStructTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, ArrayStructBigEndianSchema::size> enumStream = []()
    {
        if constexpr (std::is_same_v<ArrayStructBigEndianSchema, TypeParam>)
        {
            return expected_big_endian_bytes;
        }

        if constexpr (std::is_same_v<ArrayStructLittleEndianSchema, TypeParam>)
        {
            return expected_little_endian_bytes;
        }
    }();

    std::byte* write_p   = enumStream.data();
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

    const ArrayStruct* pod = reinterpret_cast<ArrayStruct*>(enumStream.data());

    ASSERT_EQ(287454020, pod->seq);
    ASSERT_EQ(16909060u, pod->priceInfos[0].price);
    ASSERT_EQ(84281096u, pod->priceInfos[0].qty);
    ASSERT_EQ(2864434397u, pod->priceInfos[1].price);
    ASSERT_EQ(4009689105u, pod->priceInfos[1].qty);
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
