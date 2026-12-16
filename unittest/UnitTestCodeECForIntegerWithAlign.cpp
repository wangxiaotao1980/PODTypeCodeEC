/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForIntegerWithAlign.cpp 2026-11-24 20:56:39
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldInteger.hpp"
#include "PodCodeEC.hpp"

#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct IntegralWithAlign
    {
        std::int32_t m_int32_t_data;    // 0
        std::int64_t m_int64_t_data;    // 8
        std::int32_t m_int32_t_data1;   // 16
    };                                   // 24

    using IntegralWithAlignBigEndianSchema = Schema<
        FieldInteger<&IntegralWithAlign::m_int32_t_data>,
        FieldPadding<4>,
        FieldInteger<&IntegralWithAlign::m_int64_t_data>,
        FieldInteger<&IntegralWithAlign::m_int32_t_data1>,
        FieldPadding<4>
    >;

    using IntegralWithAlignLittleEndianSchema = Schema<
        FieldInteger<&IntegralWithAlign::m_int32_t_data, std::endian::little>,
        FieldPadding<4>,
        FieldInteger<&IntegralWithAlign::m_int64_t_data, std::endian::little>,
        FieldInteger<&IntegralWithAlign::m_int32_t_data1, std::endian::little>,
        FieldPadding<4>
    >;

    static_assert(sizeof(IntegralWithAlign) == IntegralWithAlignBigEndianSchema::size);
    static_assert(sizeof(IntegralWithAlign) == IntegralWithAlignLittleEndianSchema::size);
    static_assert(IntegralWithAlignBigEndianSchema::size == IntegralWithAlignLittleEndianSchema::size);


    template <typename T>
    class CodeECForIntegerWithAlign
        : public testing::Test
    {
    };

    using CodeECForIntegerWithAlignTestTypes = ::testing::Types<IntegralWithAlignBigEndianSchema, IntegralWithAlignLittleEndianSchema>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, IntegralWithAlignBigEndianSchema>)
            {
                return "IntegralWithAlignBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, IntegralWithAlignLittleEndianSchema>)
            {
                return "IntegralWithAlignLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}

TYPED_TEST_SUITE(CodeECForIntegerWithAlign, CodeECForIntegerWithAlignTestTypes, NameGenerator);

namespace
{
    constexpr IntegralWithAlign source_align =
            {
                0x01020304,             // m_int32_t_data  (正数: 16909060)
                0x0102030405060708LL,   // m_int64_t_data  (正数: 72623859790382856)
                -0x01020304,            // m_int32_t_data1  (负数补码: 0xFEFDFCFC / -16909060)
            };

    // source_align 对应的大端序列表，
    constexpr std::array<std::byte, IntegralWithAlignBigEndianSchema::size> expected_big_endian_bytes_align = {
                // m_int32_t_data (0..3)
                std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
                // padding
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                // m_int64_t_data (4..11)
                std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
                std::byte { 0x05 }, std::byte { 0x06 }, std::byte { 0x07 }, std::byte { 0x08 },
                // m_int32_t_data1 (12..15)
                std::byte { 0xFE }, std::byte { 0xFD }, std::byte { 0xFC }, std::byte { 0xFC },
                // padding
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };

    constexpr std::array<std::byte, IntegralWithAlignLittleEndianSchema::size> expected_little_endian_bytes_align = {
                // m_int32_t_data (0..3)
                std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 },
                // padding
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                // m_int64_t_data (4..11)
                std::byte { 0x08 }, std::byte { 0x07 }, std::byte { 0x06 }, std::byte { 0x05 },
                std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 },
                // m_int32_t_data1 (12..15)
                std::byte { 0xFC }, std::byte { 0xFC }, std::byte { 0xFD }, std::byte { 0xFE },
                // padding
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };
}

TYPED_TEST(CodeECForIntegerWithAlign, BasicTestCase)
{
    ASSERT_EQ(offsetof(IntegralWithAlign, m_int32_t_data), TypeParam::template offset<0>());
    ASSERT_EQ(offsetof(IntegralWithAlign, m_int64_t_data), TypeParam::template offset<1>());
    ASSERT_EQ(offsetof(IntegralWithAlign, m_int32_t_data1), TypeParam::template offset<2>());

    // 序列化后所需的内存大小
    ASSERT_EQ(sizeof(IntegralWithAlign), TypeParam::serialized_size(source_align));


    static_assert(offsetof(IntegralWithAlign, m_int32_t_data) == TypeParam::template offset<0>());
    static_assert(offsetof(IntegralWithAlign, m_int64_t_data) == TypeParam::template offset<1>());
    static_assert(offsetof(IntegralWithAlign, m_int32_t_data1) == TypeParam::template offset<2>());
    static_assert(sizeof(IntegralWithAlign) == TypeParam::serialized_size(source_align));
}

TYPED_TEST(CodeECForIntegerWithAlign, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(source_align, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, IntegralWithAlignBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes_align, raw);
        }

        if constexpr (std::is_same_v<TypeParam, IntegralWithAlignLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes_align, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        IntegralWithAlign res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(source_align.m_int32_t_data, res.m_int32_t_data);
        ASSERT_EQ(source_align.m_int64_t_data, res.m_int64_t_data);
        ASSERT_EQ(source_align.m_int32_t_data1, res.m_int32_t_data1);
    }

    {
        const std::int32_t m_int32_t_data = TypeParam::template get<0>(raw.data());
        const std::int64_t m_int64_t_data = TypeParam::template get<1>(raw.data());
        const std::int32_t m_int32_t_data1 = TypeParam::template get<2>(raw.data());

        ASSERT_EQ(16909060, m_int32_t_data);
        ASSERT_EQ(72623859790382856, m_int64_t_data);
        ASSERT_EQ(-16909060, m_int32_t_data1);
    }
}

TYPED_TEST(CodeECForIntegerWithAlign, ConvertInPlaceTestCase)
{
    std::array<std::byte, TypeParam::size> integerStream = []()
    {
        if constexpr (std::is_same_v<IntegralWithAlignBigEndianSchema, TypeParam>)
        {
            return expected_big_endian_bytes_align;
        }

        if constexpr (std::is_same_v<IntegralWithAlignLittleEndianSchema, TypeParam>)
        {
            return expected_little_endian_bytes_align;
        }
    }();

    std::byte* write_p   = integerStream.data();
    std::byte* write_end = integerStream.data() + integerStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_little_endian_bytes_align, integerStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_big_endian_bytes_align, integerStream);
    }

    const IntegralWithAlign* pod = reinterpret_cast<IntegralWithAlign*>(integerStream.data());

    ASSERT_EQ(16909060, pod->m_int32_t_data);
    ASSERT_EQ(72623859790382856, pod->m_int64_t_data);
    ASSERT_EQ(-16909060, pod->m_int32_t_data1);
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
