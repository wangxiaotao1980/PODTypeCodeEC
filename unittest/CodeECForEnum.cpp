/***************************************************************************************************************************************************************
 * @file    CodeECForEnum.cpp 2026-11-25 08:31:23
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"
#include "ForFieldStructType.hpp"
#include "ForFieldPadding.hpp"
#include "SchemaForStruct.hpp"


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

    struct EnumStruct
    {
        std::uint32_t seq {};
        std::int32_t  price {};
        std::int32_t  qty {};
        Side          side {};
    };

    using EnumBigEndianSchema = Schema
    <
        FieldBuiltInType<&EnumStruct::seq>,
        FieldBuiltInType<&EnumStruct::price>,
        FieldBuiltInType<&EnumStruct::qty>,
        FieldBuiltInType<&EnumStruct::side>,
        FieldPadding<3>
    >;

    using EnumLittleEndianSchema = Schema
    <
        FieldBuiltInType<&EnumStruct::seq, std::endian::little>,
        FieldBuiltInType<&EnumStruct::price, std::endian::little>,
        FieldBuiltInType<&EnumStruct::qty, std::endian::little>,
        FieldBuiltInType<&EnumStruct::side, std::endian::little>,
        FieldPadding<3>
    >;

    static_assert(sizeof(EnumStruct) == EnumBigEndianSchema::size);
    static_assert(sizeof(EnumStruct) == EnumLittleEndianSchema::size);

    template <typename T>
    class CodeECForEnumTestSuite
        : public testing::Test
    {
    };

    using CodeECForEnumTestTypes = ::testing::Types<EnumBigEndianSchema, EnumLittleEndianSchema>;


    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, EnumBigEndianSchema>)
            {
                return "EnumBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, EnumLittleEndianSchema>)
            {
                return "EnumLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}

TYPED_TEST_SUITE(CodeECForEnumTestSuite, CodeECForEnumTestTypes, NameGenerator);

namespace
{
    EnumStruct source {
                0x01020304U,  // seq:   16909060
                0x11223344,   // price: 287454020
                -500,         // qty:   -500 (32位补码: 0xFFFFFE0C，验证负数)
                Side::Sell    // side:  2 (0x02)
            };

    // 大端序 (Big-Endian) 预期内存结果（含末尾 3 字节 0x00 Padding）
    constexpr std::array<std::byte, EnumBigEndianSchema::size> expected_big_endian_bytes = {
                // seq: 0x01020304 (0..3)
                std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
                // price: 0x11223344 (4..7)
                std::byte { 0x11 }, std::byte { 0x22 }, std::byte { 0x33 }, std::byte { 0x44 },
                // qty: -500 / 0xFFFFFE0C (8..11)
                std::byte { 0xFF }, std::byte { 0xFF }, std::byte { 0xFE }, std::byte { 0x0C },
                // side: Side::Sell (12)
                std::byte { 0x02 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };

    // 小端序 (Little-Endian) 预期内存结果（含末尾 3 字节 0x00 Padding）
    constexpr std::array<std::byte, EnumLittleEndianSchema::size> expected_little_endian_bytes = {
                // seq: 0x01020304 (0..3)
                std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 },
                // price: 0x11223344 (4..7)
                std::byte { 0x44 }, std::byte { 0x33 }, std::byte { 0x22 }, std::byte { 0x11 },
                // qty: -500 / 0xFFFFFE0C (8..11)
                std::byte { 0x0C }, std::byte { 0xFE }, std::byte { 0xFF }, std::byte { 0xFF },
                // side: Side::Sell (12)
                std::byte { 0x02 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };
}

TYPED_TEST(CodeECForEnumTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(source, sp));

        if constexpr (std::is_same_v<TypeParam, EnumBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, EnumLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        EnumStruct res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(source.seq, res.seq);
        ASSERT_EQ(source.price, res.price);
        ASSERT_EQ(source.qty, res.qty);
        ASSERT_EQ(source.side, res.side);
    }

    {
        std::span<const std::byte> sp { raw };
        const std::uint32_t section0 = TypeParam::template get<0>(sp);
        ASSERT_EQ(16909060u, section0);

        const std::int32_t section1 = TypeParam::template get<1>(sp);
        ASSERT_EQ(287454020, section1);

        const std::int32_t section2 = TypeParam::template get<2>(sp);
        ASSERT_EQ(-500, section2);

        const Side section3 = TypeParam::template get<3>(sp);
        ASSERT_EQ(Side::Sell, section3);
    }
}

TYPED_TEST(CodeECForEnumTestSuite, ConvertInPlaceTestCase)
{
    //std::array<std::byte, 16> enumStream = []()
    //{
    //    if constexpr (std::is_same_v<EnumBigEndianSchema, TypeParam>)
    //    {
    //        return expected_big_endian_bytes;
    //    }

    //    if constexpr (std::is_same_v<EnumLittleEndianSchema, TypeParam>)
    //    {
    //        return expected_little_endian_bytes;
    //    }
    //}();

    //std::byte* write_p   = enumStream.data();
    //const std::byte* write_end = enumStream.data() + enumStream.size();
    //// 本地字节转换
    //ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    //ASSERT_EQ(write_p, write_end);

    //if constexpr (std::endian::little == std::endian::native)
    //{
    //    ASSERT_EQ(expected_little_endian_bytes, enumStream);
    //}

    //if constexpr (std::endian::big == std::endian::native)
    //{
    //    ASSERT_EQ(expected_big_endian_bytes, enumStream);
    //}
    //// 转换后强制类型转换
    //const EnumStruct* pTick = reinterpret_cast<EnumStruct*>(enumStream.data());
    //ASSERT_EQ(16909060u, pTick->seq);
    //ASSERT_EQ(287454020, pTick->price);
    //ASSERT_EQ(-500, pTick->qty);
    //ASSERT_EQ(Side::Sell, pTick->side);
}
//--------------------------------------------------------------------------------------------------------------------------------------------------------------

