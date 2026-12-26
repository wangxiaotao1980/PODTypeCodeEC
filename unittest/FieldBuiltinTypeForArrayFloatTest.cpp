/***************************************************************************************************************************************************************
 * @file    FieldBuiltinTypeForArrayFloatTest.cpp 2026-12-23 20:57:53
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"
#include "SchemaForStruct.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct FloatStruct
    {
        float  m_float0[1];
        float  m_float1[1];
        double m_double[1];
    };

    using FloatStructSchemaBigEndian = Schema
    <
        FieldBuiltInType<&FloatStruct::m_float0>,
        FieldBuiltInType<&FloatStruct::m_float1>,
        FieldBuiltInType<&FloatStruct::m_double>
    >;

    using FloatStructSchemaLittleEndian = Schema
    <
        FieldBuiltInType<&FloatStruct::m_float0, std::endian::little>,
        FieldBuiltInType<&FloatStruct::m_float1, std::endian::little>,
        FieldBuiltInType<&FloatStruct::m_double, std::endian::little>
    >;

    template <typename T>
    class CodeEcForFloatTestSuite
            : public testing::Test
    {};

    using CodeECForFloatTestTypes = ::testing::Types<FloatStructSchemaBigEndian, FloatStructSchemaLittleEndian>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, FloatStructSchemaBigEndian>)
            {
                return "FloatStructSchemaBigEndian";
            }
            if constexpr (std::is_same_v<T, FloatStructSchemaLittleEndian>)
            {
                return "FloatStructSchemaLittleEndian";
            }
            return std::to_string(i);
        }
    };
}

TYPED_TEST_SUITE(CodeEcForFloatTestSuite, CodeECForFloatTestTypes, NameGenerator);

namespace
{
    FloatStruct source = {
                { 1.0f },               // m_float0 -> IEEE 754: 0x3F800000
                { -2.5f },              // m_float1 -> IEEE 754: 0xC0200000 (验证符号位)
                { 3.141592653589793 }   // m_double -> IEEE 754: 0x400921FB54442D18 (验证 8 字节全排列)
            };

    // 大端序 (Big-Endian) 预期内存结果
    constexpr std::array<std::byte, 16> expected_big_endian_bytes = {
                // m_float0: 1.0f (0..3)
                std::byte { 0x3F }, std::byte { 0x80 }, std::byte { 0x00 }, std::byte { 0x00 },
                // m_float1: -2.5f (4..7)
                std::byte { 0xC0 }, std::byte { 0x20 }, std::byte { 0x00 }, std::byte { 0x00 },
                // m_double: 3.141592653589793 (8..15)
                std::byte { 0x40 }, std::byte { 0x09 }, std::byte { 0x21 }, std::byte { 0xFB },
                std::byte { 0x54 }, std::byte { 0x44 }, std::byte { 0x2D }, std::byte { 0x18 }
            };

    // 小端序 (Little-Endian) 预期内存结果
    constexpr std::array<std::byte, 16> expected_little_endian_bytes = {
                // m_float0: 1.0f (0..3)
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x80 }, std::byte { 0x3F },
                // m_float1: -2.5f (4..7)
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x20 }, std::byte { 0xC0 },
                // m_double: 3.141592653589793 (8..15)
                std::byte { 0x18 }, std::byte { 0x2D }, std::byte { 0x44 }, std::byte { 0x54 },
                std::byte { 0xFB }, std::byte { 0x21 }, std::byte { 0x09 }, std::byte { 0x40 }
            };
}

TYPED_TEST(CodeEcForFloatTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(source, sp));

        if constexpr (std::is_same_v<TypeParam, FloatStructSchemaBigEndian>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, FloatStructSchemaLittleEndian>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        FloatStruct res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(source.m_float0[0], res.m_float0[0]);
        ASSERT_EQ(source.m_float1[0], res.m_float1[0]);
        ASSERT_EQ(source.m_double[0], res.m_double[0]);
    }

    {
        const std::array<float,1> section0 = TypeParam::template get<0>(std::span<const std::byte> { raw });
        ASSERT_FLOAT_EQ(1.0f, section0[0]);

        const std::array<float, 1> section1 = TypeParam::template get<1>(std::span<const std::byte> { raw });
        ASSERT_FLOAT_EQ(-2.5f, section1[0]);

        const std::array<double, 1> section2 = TypeParam::template get<2>(std::span<const std::byte> { raw });
        ASSERT_DOUBLE_EQ(3.141592653589793, section2[0]);
    }
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
