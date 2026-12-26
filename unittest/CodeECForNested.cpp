/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForNested.cpp 2026-11-25 15:11:41
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"
#include "ForFieldPadding.hpp"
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
        std::int32_t price {};
        std::int32_t qty {};
    };

    using PriceInfoBigEndianSchema = Schema<
        FieldBuiltInType<&PriceInfo::price>,
        FieldBuiltInType<&PriceInfo::qty>
    >;

    using PriceInfoLittleEndianSchema = Schema<
        FieldBuiltInType<&PriceInfo::price, std::endian::little>,
        FieldBuiltInType<&PriceInfo::qty, std::endian::little>
    >;

    struct NestedStruct
    {
        std::uint32_t seq {};
        PriceInfo     price_info {};
        std::uint64_t ts_ns {};
    };

    using NestedStructBigEndianSchema = Schema<
        FieldBuiltInType<&NestedStruct::seq>,
        FieldStructType<&NestedStruct::price_info, PriceInfoBigEndianSchema>,
        FieldPadding<4>,
        FieldBuiltInType<&NestedStruct::ts_ns>
    >;

    using NestedStructLittleEndianSchema = Schema<
        FieldBuiltInType<&NestedStruct::seq, std::endian::little>,
        FieldStructType<&NestedStruct::price_info, PriceInfoLittleEndianSchema>,
        FieldPadding<4>,
        FieldBuiltInType<&NestedStruct::ts_ns, std::endian::little>
    >;

    static_assert(sizeof(PriceInfo) == PriceInfoBigEndianSchema::size);
    static_assert(sizeof(PriceInfo) == PriceInfoLittleEndianSchema::size);

    static_assert(sizeof(NestedStruct) == NestedStructBigEndianSchema::size);
    static_assert(sizeof(NestedStruct) == NestedStructLittleEndianSchema::size);

    static_assert(4u == offsetof(NestedStruct, price_info));
    static_assert(16u == offsetof(NestedStruct, ts_ns));

    template <typename T>
    class UnitTestCodeECForNested
        : public testing::Test
    {
    };
}



using UnitTestCodeECForNestedTestTypes = ::testing::Types<NestedStructBigEndianSchema, NestedStructLittleEndianSchema>;
TYPED_TEST_SUITE(UnitTestCodeECForNested, UnitTestCodeECForNestedTestTypes);

namespace
{
    NestedStruct test_nested
            {
                0x01020304U,              // seq: 16909060 (偏移 0..3)
                {
                    0x11223344,           // price_info.price: 287454020 (偏移 4..7)
                    -250                  // price_info.qty:   -250 / 0xFFFFFF06 (偏移 8..11)
                },
                0x0102030405060708ULL     // ts_ns: 72623859790382856 (偏移 16..23)
            };

    // 大端序 (Big-Endian) 预期内存结果（含 12..15 处 4 字节 0x00 Padding）
    constexpr std::array<std::byte, NestedStructBigEndianSchema::size> expected_big_endian_bytes = {
                // seq: 0x01020304 (0..3)
                std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
                // price_info.price: 0x11223344 (4..7)
                std::byte { 0x11 }, std::byte { 0x22 }, std::byte { 0x33 }, std::byte { 0x44 },
                // price_info.qty: -250 / 0xFFFFFF06 (8..11)
                std::byte { 0xFF }, std::byte { 0xFF }, std::byte { 0xFF }, std::byte { 0x06 },
                // padding
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                // ts_ns: 0x0102030405060708 (12..19)
                std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
                std::byte { 0x05 }, std::byte { 0x06 }, std::byte { 0x07 }, std::byte { 0x08 }
            };

    // 小端序 (Little-Endian) 预期内存结果（含 12..15 处 4 字节 0x00 Padding）
    constexpr std::array<std::byte, NestedStructLittleEndianSchema::size> expected_little_endian_bytes = {
                // seq: 0x01020304 (0..3)
                std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 },
                // price_info.price: 0x11223344 (4..7)
                std::byte { 0x44 }, std::byte { 0x33 }, std::byte { 0x22 }, std::byte { 0x11 },
                // price_info.qty: -250 / 0xFFFFFF06 (8..11)
                std::byte { 0x06 }, std::byte { 0xFF }, std::byte { 0xFF }, std::byte { 0xFF },
                // padding
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                // ts_ns: 0x0102030405060708 (12..19)
                std::byte { 0x08 }, std::byte { 0x07 }, std::byte { 0x06 }, std::byte { 0x05 },
                std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 }
            };
}

TYPED_TEST(UnitTestCodeECForNested, TestCase0)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(test_nested, sp));

        if constexpr (std::is_same_v<TypeParam, NestedStructBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, NestedStructLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        NestedStruct res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());
        ASSERT_EQ(test_nested.seq, res.seq);
        ASSERT_EQ(test_nested.price_info.price, res.price_info.price);
        ASSERT_EQ(test_nested.price_info.qty, res.price_info.qty);
        ASSERT_EQ(test_nested.ts_ns, res.ts_ns);
    }
    {
        const uint32_t  field0 = TypeParam::template get<0>(std::span<const std::byte> { raw });
        const PriceInfo field1 = TypeParam::template get<1>(std::span<const std::byte> { raw });
        const uint64_t  field2 = TypeParam::template get<2>(std::span<const std::byte> { raw });

        ASSERT_EQ(test_nested.seq, field0);
        ASSERT_EQ(test_nested.price_info.price, field1.price);
        ASSERT_EQ(test_nested.price_info.qty, field1.qty);
        ASSERT_EQ(test_nested.ts_ns, field2);
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
