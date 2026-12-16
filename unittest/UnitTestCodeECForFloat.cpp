/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForFloat.cpp 2026-11-24 21:26:02
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldFloat.hpp"
#include "PodCodeEC.hpp"
#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct FloatStruct
    {
        float  m_float0;
        float  m_float1;
        double m_double;
    };

    using FloatStructSchemaBigEndian = Schema
    <
        FieldFloat<&FloatStruct::m_float0>,
        FieldFloat<&FloatStruct::m_float1>,
        FieldFloat<&FloatStruct::m_double>
    >;

    using FloatStructSchemaLittleEndian = Schema
    <
        FieldFloat<&FloatStruct::m_float0, std::endian::little>,
        FieldFloat<&FloatStruct::m_float1, std::endian::little>,
        FieldFloat<&FloatStruct::m_double, std::endian::little>
    >;


    template <typename T>
    class CodeEcForFloatTestSuite
        : public testing::Test
    {
    };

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
                1.0f,               // m_float0 -> IEEE 754: 0x3F800000
                -2.5f,              // m_float1 -> IEEE 754: 0xC0200000 (验证符号位)
                3.141592653589793   // m_double -> IEEE 754: 0x400921FB54442D18 (验证 8 字节全排列)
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
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(source, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, FloatStructSchemaBigEndian>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, FloatStructSchemaLittleEndian>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        FloatStruct res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(source.m_float0, res.m_float0);
        ASSERT_EQ(source.m_float1, res.m_float1);
        ASSERT_EQ(source.m_double, res.m_double);
    }

    {
        const float section0 = TypeParam::template get<0>(raw.data());
        ASSERT_FLOAT_EQ(1.0f, section0);

        const float section1 = TypeParam::template get<1>(raw.data());
        ASSERT_FLOAT_EQ(-2.5f, section1);

        const double section2 = TypeParam::template get<2>(raw.data());
        ASSERT_DOUBLE_EQ(3.141592653589793, section2);
    }
}

TYPED_TEST(CodeEcForFloatTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, 16> floatStream = []()
    {
        if constexpr (std::is_same_v<FloatStructSchemaBigEndian, TypeParam>)
        {
            return expected_big_endian_bytes;
        }

        if constexpr (std::is_same_v<FloatStructSchemaLittleEndian, TypeParam>)
        {
            return expected_little_endian_bytes;
        }
    }();

    std::byte* write_p   = floatStream.data();
    std::byte* write_end = floatStream.data() + floatStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_little_endian_bytes, floatStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_big_endian_bytes, floatStream);
    }

    const FloatStruct* pod = reinterpret_cast<FloatStruct*>(floatStream.data());

    ASSERT_FLOAT_EQ(1.0f, pod->m_float0);
    ASSERT_FLOAT_EQ(-2.5f, pod->m_float1);
    ASSERT_DOUBLE_EQ(3.141592653589793, pod->m_double);
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
