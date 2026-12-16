/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForNested.cpp 2026-11-25 15:11:41
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"
#include "ForFieldNested.hpp"
#include "PodCodeEC.hpp"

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
        FieldInteger<&PriceInfo::price>,
        FieldInteger<&PriceInfo::qty>
    >;

    using PriceInfoLittleEndianSchema = Schema<
        FieldInteger<&PriceInfo::price, std::endian::little>,
        FieldInteger<&PriceInfo::qty, std::endian::little>
    >;

    struct NestedStruct
    {
        std::uint32_t seq {};
        PriceInfo     price_info {};
        std::uint64_t ts_ns {};
    };

    using NestedStructBigEndianSchema = Schema<
        FieldInteger<&NestedStruct::seq>,
        FieldNested<&NestedStruct::price_info, PriceInfoBigEndianSchema>,
        FieldPadding<4>,
        FieldInteger<&NestedStruct::ts_ns>
    >;

    using NestedStructLittleEndianSchema = Schema<
        FieldInteger<&NestedStruct::seq, std::endian::little>,
        FieldNested<&NestedStruct::price_info, PriceInfoLittleEndianSchema>,
        FieldPadding<4>,
        FieldInteger<&NestedStruct::ts_ns, std::endian::little>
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
        std::byte* write_p   = raw.data();
        std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(test_nested, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, NestedStructBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, NestedStructLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        NestedStruct res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);
        ASSERT_EQ(test_nested.seq, res.seq);
        ASSERT_EQ(test_nested.price_info.price, res.price_info.price);
        ASSERT_EQ(test_nested.price_info.qty, res.price_info.qty);
        ASSERT_EQ(test_nested.ts_ns, res.ts_ns);
    }
    {
        const uint32_t  field0 = TypeParam::template get<0>(raw.data());
        const PriceInfo field1 = TypeParam::template get<1>(raw.data());
        const uint64_t  field2 = TypeParam::template get<2>(raw.data());

        ASSERT_EQ(test_nested.seq, field0);
        ASSERT_EQ(test_nested.price_info.price, field1.price);
        ASSERT_EQ(test_nested.price_info.qty, field1.qty);
        ASSERT_EQ(test_nested.ts_ns, field2);
    }
}

TYPED_TEST(UnitTestCodeECForNested, ConvertInPlaceTestCase)
{
    std::array<std::byte, TypeParam::size> integralStream = []()
    {
        if constexpr (std::is_same_v<NestedStructBigEndianSchema, TypeParam>)
        {
            return expected_big_endian_bytes;
        }

        if constexpr (std::is_same_v<NestedStructLittleEndianSchema, TypeParam>)
        {
            return expected_little_endian_bytes;
        }
    }();

    std::byte* write_p   = integralStream.data();
    std::byte* write_end = integralStream.data() + integralStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_little_endian_bytes, integralStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_big_endian_bytes, integralStream);
    }

    // pod 类型转换
    {
        const NestedStruct* pod = reinterpret_cast<NestedStruct*>(integralStream.data());
        ASSERT_EQ(0x01020304U, pod->seq);
        ASSERT_EQ(0x11223344, pod->price_info.price);
        ASSERT_EQ(-250, pod->price_info.qty);
        ASSERT_EQ(0x0102030405060708ULL, pod->ts_ns);
    }
}


//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
