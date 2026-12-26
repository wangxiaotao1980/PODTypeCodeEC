/***************************************************************************************************************************************************************
 * @file    CodeECForIntegerWithPadding.cpp 2026-11-24 20:56:39
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"
#include "SchemaForStruct.hpp"

#include <array>

#include "ForFieldPadding.hpp"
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
        FieldBuiltInType<&IntegralWithAlign::m_int32_t_data>,
        FieldPadding<4>,
        FieldBuiltInType<&IntegralWithAlign::m_int64_t_data>,
        FieldBuiltInType<&IntegralWithAlign::m_int32_t_data1>,
        FieldPadding<4>
    >;

    using IntegralWithAlignLittleEndianSchema = Schema<
        FieldBuiltInType<&IntegralWithAlign::m_int32_t_data, std::endian::little>,
        FieldPadding<4>,
        FieldBuiltInType<&IntegralWithAlign::m_int64_t_data, std::endian::little>,
        FieldBuiltInType<&IntegralWithAlign::m_int32_t_data1, std::endian::little>,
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
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(source_align, sp));

        if constexpr (std::is_same_v<TypeParam, IntegralWithAlignBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes_align, raw);
        }

        if constexpr (std::is_same_v<TypeParam, IntegralWithAlignLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes_align, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        IntegralWithAlign res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(source_align.m_int32_t_data, res.m_int32_t_data);
        ASSERT_EQ(source_align.m_int64_t_data, res.m_int64_t_data);
        ASSERT_EQ(source_align.m_int32_t_data1, res.m_int32_t_data1);
    }

    {
        const std::int32_t m_int32_t_data  = TypeParam::template get<0>(std::span<const std::byte> { raw });
        const std::int64_t m_int64_t_data  = TypeParam::template get<1>(std::span<const std::byte> { raw });
        const std::int32_t m_int32_t_data1 = TypeParam::template get<2>(std::span<const std::byte> { raw });

        ASSERT_EQ(16909060, m_int32_t_data);
        ASSERT_EQ(72623859790382856, m_int64_t_data);
        ASSERT_EQ(-16909060, m_int32_t_data1);
    }
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
