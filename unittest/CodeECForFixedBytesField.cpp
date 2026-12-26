/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForFixedBytesField.cpp 2026-11-25 10:44:49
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
    struct AddOrder
    {
        std::uint64_t       order_id {};  // 0
        std::array<char, 8> stdArray {};  // 8
        char                array[8] {};  // 16
        std::int32_t        price {};     // 24
    };                                    // 32

    using AddOrderBigEndianSchema = Schema<
        FieldBuiltInType<&AddOrder::order_id>,
        FieldBuiltInType<&AddOrder::stdArray>,
        FieldBuiltInType<&AddOrder::array>,
        FieldBuiltInType<&AddOrder::price>
    >;

    using AddOrderLittleEndianSchema = Schema<
        FieldBuiltInType<&AddOrder::order_id, std::endian::little>,
        FieldBuiltInType<&AddOrder::stdArray>,
        FieldBuiltInType<&AddOrder::array>,
        FieldBuiltInType<&AddOrder::price, std::endian::little>
    >;
    static_assert(sizeof(AddOrder) >= AddOrderBigEndianSchema::size);
    static_assert(sizeof(AddOrder) >= AddOrderLittleEndianSchema::size);
}

template <typename T>
class UnitTestCodeECForFixedBytesField
        : public testing::Test
{};

using UnitTestCodeECForFixedBytesFieldTestTypes = ::testing::Types<AddOrderBigEndianSchema, AddOrderLittleEndianSchema>;
TYPED_TEST_SUITE(UnitTestCodeECForFixedBytesField, UnitTestCodeECForFixedBytesFieldTestTypes);

namespace
{
    AddOrder test_order
            {
                0x0102030405060708ULL,                          // order_id (0..7) (正数: 72623859790382856)
                { 'A', 'A', 'P', 'L', '\0', '\0', '\0', '\0' }, // stdArray: "AAPL" (8..15)
                { 'B', 'U', 'Y', '_', 'N', 'O', 'W', '\0' },    // array:    "BUY_NOW" (16..23)
                15025                                           // price:    15025 (0x00003AB1, 24..27)
            };

    // 大端序 (Big-Endian) 预期内存结果（含末尾 4 字节 0x00 Padding）
    constexpr std::array<std::byte, AddOrderBigEndianSchema::size> expected_big_endian_bytes = {
                // order_id: 0x0102030405060708 (0..7)
                std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
                std::byte { 0x05 }, std::byte { 0x06 }, std::byte { 0x07 }, std::byte { 0x08 },
                // stdArray: "AAPL\0\0\0\0" (8..15)
                std::byte { 0x41 }, std::byte { 0x41 }, std::byte { 0x50 }, std::byte { 0x4C },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                // array: "BUY_NOW\0" (16..23)
                std::byte { 0x42 }, std::byte { 0x55 }, std::byte { 0x59 }, std::byte { 0x5F },
                std::byte { 0x4E }, std::byte { 0x4F }, std::byte { 0x57 }, std::byte { 0x00 },
                // price: 15025 / 0x00003AB1 (24..27)
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x3A }, std::byte { 0xB1 },
            };

    // 小端序 (Little-Endian) 预期内存结果（含末尾 4 字节 0x00 Padding）
    constexpr std::array<std::byte, AddOrderLittleEndianSchema::size> expected_little_endian_bytes = {
                // order_id: 0x0102030405060708 (0..7)
                std::byte { 0x08 }, std::byte { 0x07 }, std::byte { 0x06 }, std::byte { 0x05 },
                std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 },
                // stdArray: "AAPL\0\0\0\0" (8..15)
                std::byte { 0x41 }, std::byte { 0x41 }, std::byte { 0x50 }, std::byte { 0x4C },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                // array: "BUY_NOW\0" (16..23)
                std::byte { 0x42 }, std::byte { 0x55 }, std::byte { 0x59 }, std::byte { 0x5F },
                std::byte { 0x4E }, std::byte { 0x4F }, std::byte { 0x57 }, std::byte { 0x00 },
                // price: 15025 / 0x00003AB1 (24..27)
                std::byte { 0xB1 }, std::byte { 0x3A }, std::byte { 0x00 }, std::byte { 0x00 },
            };
}

TYPED_TEST(UnitTestCodeECForFixedBytesField, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(test_order, sp));

        if constexpr (std::is_same_v<TypeParam, AddOrderBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, AddOrderLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        AddOrder res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(test_order.order_id, res.order_id);
        ASSERT_EQ(test_order.stdArray, res.stdArray);
        ASSERT_EQ(test_order.array[0], res.array[0]);
        ASSERT_EQ(test_order.array[1], res.array[1]);
        ASSERT_EQ(test_order.array[2], res.array[2]);
        ASSERT_EQ(test_order.array[3], res.array[3]);
        ASSERT_EQ(test_order.array[4], res.array[4]);
        ASSERT_EQ(test_order.array[5], res.array[5]);
        ASSERT_EQ(test_order.array[6], res.array[6]);
        ASSERT_EQ(test_order.array[7], res.array[7]);
        ASSERT_EQ(test_order.price, res.price);
    }

    {
        std::uint64_t section0 = TypeParam::template get<0>(std::span<const std::byte> { raw });
        ASSERT_EQ(72623859790382856ULL, section0);

        std::array<char, 8> section1 = TypeParam::template get<1>(std::span<const std::byte> { raw });
        ASSERT_EQ('A', section1[0]);
        ASSERT_EQ('A', section1[1]);
        ASSERT_EQ('P', section1[2]);
        ASSERT_EQ('L', section1[3]);
        ASSERT_EQ('\0', section1[4]);
        ASSERT_EQ('\0', section1[5]);
        ASSERT_EQ('\0', section1[6]);
        ASSERT_EQ('\0', section1[7]);

        std::span<const std::byte> span1 = TypeParam::template view<1>(std::span<const std::byte> { raw });
        ASSERT_EQ(8, span1.size());
        ASSERT_EQ(std::byte { 'A' }, span1[0]);
        ASSERT_EQ(std::byte{'A' }, span1[1]);
        ASSERT_EQ(std::byte{'P' }, span1[2]);
        ASSERT_EQ(std::byte{'L' }, span1[3]);
        ASSERT_EQ(std::byte{'\0' }, span1[4]);
        ASSERT_EQ(std::byte{'\0' }, span1[5]);
        ASSERT_EQ(std::byte{'\0' }, span1[6]);
        ASSERT_EQ(std::byte{'\0' }, span1[7]);

        std::array<char, 8> section2 = TypeParam::template get<2>(std::span<const std::byte> { raw });
        ASSERT_EQ('B', section2[0]);
        ASSERT_EQ('U', section2[1]);
        ASSERT_EQ('Y', section2[2]);
        ASSERT_EQ('_', section2[3]);
        ASSERT_EQ('N', section2[4]);
        ASSERT_EQ('O', section2[5]);
        ASSERT_EQ('W', section2[6]);
        ASSERT_EQ('\0', section2[7]);

        std::span<const std::byte> span2 = TypeParam::template view<2>(std::span<const std::byte> { raw });
        ASSERT_EQ(8, span2.size());
        ASSERT_EQ(std::byte{'B'}, span2[0]);
        ASSERT_EQ(std::byte{'U'}, span2[1]);
        ASSERT_EQ(std::byte{'Y'}, span2[2]);
        ASSERT_EQ(std::byte{'_'}, span2[3]);
        ASSERT_EQ(std::byte{'N'}, span2[4]);
        ASSERT_EQ(std::byte{'O'}, span2[5]);
        ASSERT_EQ(std::byte{'W'}, span2[6]);
        ASSERT_EQ(std::byte{'\0'}, span2[7]);

        std::int32_t section3 = TypeParam::template get<3>(std::span<const std::byte> { raw });
        ASSERT_EQ(15025, section3);
    }
}

//TYPED_TEST(UnitTestCodeECForFixedBytesField, ConvertInPlaceTestCase)
//{
//    std::array<std::byte, AddOrderBigEndianSchema::size> enumStream = []()
//    {
//        if constexpr (std::is_same_v<AddOrderBigEndianSchema, TypeParam>)
//        {
//            return expected_big_endian_bytes;
//        }
//
//        if constexpr (std::is_same_v<AddOrderLittleEndianSchema, TypeParam>)
//        {
//            return expected_little_endian_bytes;
//        }
//    }();
//
//    std::byte* write_p   = enumStream.data();
//    std::byte* write_end = enumStream.data() + enumStream.size();
//
//    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
//    ASSERT_EQ(write_p, write_end);
//
//    if constexpr (std::endian::little == std::endian::native)
//    {
//        ASSERT_EQ(expected_little_endian_bytes, enumStream);
//    }
//
//    if constexpr (std::endian::big == std::endian::native)
//    {
//        ASSERT_EQ(expected_big_endian_bytes, enumStream);
//    }
//
//    const AddOrder* pod = reinterpret_cast<AddOrder*>(enumStream.data());
//
//    ASSERT_EQ(72623859790382856ULL, pod->order_id);
//
//    ASSERT_EQ('A', pod->stdArray[0]);
//    ASSERT_EQ('A', pod->stdArray[1]);
//    ASSERT_EQ('P', pod->stdArray[2]);
//    ASSERT_EQ('L', pod->stdArray[3]);
//    ASSERT_EQ('\0', pod->stdArray[4]);
//    ASSERT_EQ('\0', pod->stdArray[5]);
//    ASSERT_EQ('\0', pod->stdArray[6]);
//    ASSERT_EQ('\0', pod->stdArray[7]);
//
//    ASSERT_EQ('B', pod->array[0]);
//    ASSERT_EQ('U', pod->array[1]);
//    ASSERT_EQ('Y', pod->array[2]);
//    ASSERT_EQ('_', pod->array[3]);
//    ASSERT_EQ('N', pod->array[4]);
//    ASSERT_EQ('O', pod->array[5]);
//    ASSERT_EQ('W', pod->array[6]);
//    ASSERT_EQ('\0', pod->array[7]);
//
//    ASSERT_EQ(15025, pod->price);
//}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
