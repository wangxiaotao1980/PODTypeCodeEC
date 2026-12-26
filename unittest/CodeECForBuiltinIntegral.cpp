/***************************************************************************************************************************************************************
 * @file    CodeECForBuiltinIntegral.cpp 2026-12-20 22:03:04
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldBuiltInType.hpp"
#include "SchemaForStruct.hpp"

#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct Integral
    {
        std::int32_t  m_int32_t_data1;  // 0
        std::int32_t  m_int32_t_data2;  // 4
        std::uint32_t m_uint32_t_data1; // 8
        std::uint32_t m_uint32_t_data2; // 12
        std::int64_t  m_int64_t_data1;  // 16
        std::int64_t  m_int64_t_data2;  // 24
        std::uint64_t m_uint64_t_data1; // 32
        std::uint64_t m_uint64_t_data2; // 40
    };                                  // 48

    using IntegralBigEndianSchema = Schema<
        FieldBuiltInType<&Integral::m_int32_t_data1>,
        FieldBuiltInType<&Integral::m_int32_t_data2>,
        FieldBuiltInType<&Integral::m_uint32_t_data1>,
        FieldBuiltInType<&Integral::m_uint32_t_data2>,
        FieldBuiltInType<&Integral::m_int64_t_data1>,
        FieldBuiltInType<&Integral::m_int64_t_data2>,
        FieldBuiltInType<&Integral::m_uint64_t_data1>,
        FieldBuiltInType<&Integral::m_uint64_t_data2>
    >;

    using IntegralLittleEndianSchema = Schema<
        FieldBuiltInType<&Integral::m_int32_t_data1, std::endian::little>,
        FieldBuiltInType<&Integral::m_int32_t_data2, std::endian::little>,
        FieldBuiltInType<&Integral::m_uint32_t_data1, std::endian::little>,
        FieldBuiltInType<&Integral::m_uint32_t_data2, std::endian::little>,
        FieldBuiltInType<&Integral::m_int64_t_data1, std::endian::little>,
        FieldBuiltInType<&Integral::m_int64_t_data2, std::endian::little>,
        FieldBuiltInType<&Integral::m_uint64_t_data1, std::endian::little>,
        FieldBuiltInType<&Integral::m_uint64_t_data2, std::endian::little>
    >;

    static_assert(sizeof(Integral) == IntegralBigEndianSchema::size);
    static_assert(sizeof(Integral) == IntegralLittleEndianSchema::size);

    template <typename T>
    class CodeECForIntegerTestSuite
        : public testing::Test
    {
    };

    using CodeECForIntegerTestSuiteTestTypes = ::testing::Types<IntegralBigEndianSchema, IntegralLittleEndianSchema>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, IntegralBigEndianSchema>)
            {
                return "IntegralBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, IntegralLittleEndianSchema>)
            {
                return "IntegralLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}

TYPED_TEST_SUITE(CodeECForIntegerTestSuite, CodeECForIntegerTestSuiteTestTypes, NameGenerator);

namespace
{
    constexpr Integral source =
    {
        0x01020304,             // m_int32_t_data1  (正数: 16909060)
        -0x01020304,            // m_int32_t_data2  (负数补码: 0xFEFDFCFC / -16909060)
        0x11223344U,            // m_uint32_t_data1 (无符号: 287454020)
        0xAABBCCDDU,            // m_uint32_t_data2 (无符号高位测试: 2864434397)
        0x0102030405060708LL,   // m_int64_t_data1  (正数: 72623859790382856)
        -0x0102030405060708LL,  // m_int64_t_data2  (负数补码: 0xFEFDFCFBFAF9F8F8)
        0x1122334455667788ULL,  // m_uint64_t_data1 (无符号)
        0x8899AABBCCDDEEFFULL   // m_uint64_t_data2 (无符号高位测试)
    };

    // soruce 对应的大端序列表，
    constexpr std::array<std::byte, 48> expected_big_endian_bytes = {
        // m_int32_t_data1 (0..3)
        std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
        // m_int32_t_data2 (4..7)
        std::byte { 0xFE }, std::byte { 0xFD }, std::byte { 0xFC }, std::byte { 0xFC },
        // m_uint32_t_data1 (8..11)
        std::byte { 0x11 }, std::byte { 0x22 }, std::byte { 0x33 }, std::byte { 0x44 },
        // m_uint32_t_data2 (12..15)
        std::byte { 0xAA }, std::byte { 0xBB }, std::byte { 0xCC }, std::byte { 0xDD },
        // m_int64_t_data1 (16..23)
        std::byte { 0x01 }, std::byte { 0x02 }, std::byte { 0x03 }, std::byte { 0x04 },
        std::byte { 0x05 }, std::byte { 0x06 }, std::byte { 0x07 }, std::byte { 0x08 },
        // m_int64_t_data2 (24..31)
        std::byte { 0xFE }, std::byte { 0xFD }, std::byte { 0xFC }, std::byte { 0xFB },
        std::byte { 0xFA }, std::byte { 0xF9 }, std::byte { 0xF8 }, std::byte { 0xF8 },
        // m_uint64_t_data1 (32..39)
        std::byte { 0x11 }, std::byte { 0x22 }, std::byte { 0x33 }, std::byte { 0x44 },
        std::byte { 0x55 }, std::byte { 0x66 }, std::byte { 0x77 }, std::byte { 0x88 },
        // m_uint64_t_data2 (40..47)
        std::byte { 0x88 }, std::byte { 0x99 }, std::byte { 0xAA }, std::byte { 0xBB },
        std::byte { 0xCC }, std::byte { 0xDD }, std::byte { 0xEE }, std::byte { 0xFF }
    };

    constexpr std::array<std::byte, 48> expected_little_endian_bytes = {
        // m_int32_t_data1 (0..3)
        std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 },
        // m_int32_t_data2 (4..7)
        std::byte { 0xFC }, std::byte { 0xFC }, std::byte { 0xFD }, std::byte { 0xFE },
        // m_uint32_t_data1 (8..11)
        std::byte { 0x44 }, std::byte { 0x33 }, std::byte { 0x22 }, std::byte { 0x11 },
        // m_uint32_t_data2 (12..15)
        std::byte { 0xDD }, std::byte { 0xCC }, std::byte { 0xBB }, std::byte { 0xAA },
        // m_int64_t_data1 (16..23)
        std::byte { 0x08 }, std::byte { 0x07 }, std::byte { 0x06 }, std::byte { 0x05 },
        std::byte { 0x04 }, std::byte { 0x03 }, std::byte { 0x02 }, std::byte { 0x01 },
        // m_int64_t_data2 (24..31)
        std::byte { 0xF8 }, std::byte { 0xF8 }, std::byte { 0xF9 }, std::byte { 0xFA },
        std::byte { 0xFB }, std::byte { 0xFC }, std::byte { 0xFD }, std::byte { 0xFE },
        // m_uint64_t_data1 (32..39)
        std::byte { 0x88 }, std::byte { 0x77 }, std::byte { 0x66 }, std::byte { 0x55 },
        std::byte { 0x44 }, std::byte { 0x33 }, std::byte { 0x22 }, std::byte { 0x11 },
        // m_uint64_t_data2 (40..47)
        std::byte { 0xFF }, std::byte { 0xEE }, std::byte { 0xDD }, std::byte { 0xCC },
        std::byte { 0xBB }, std::byte { 0xAA }, std::byte { 0x99 }, std::byte { 0x88 }
    };
}

TYPED_TEST(CodeECForIntegerTestSuite, BasicTestCase)
{
    // 每个成员的偏移量
    ASSERT_EQ(offsetof(Integral, m_int32_t_data1), TypeParam::template offset<0>());
    ASSERT_EQ(offsetof(Integral, m_int32_t_data2), TypeParam::template offset<1>());
    ASSERT_EQ(offsetof(Integral, m_uint32_t_data1), TypeParam::template offset<2>());
    ASSERT_EQ(offsetof(Integral, m_uint32_t_data2), TypeParam::template offset<3>());
    ASSERT_EQ(offsetof(Integral, m_int64_t_data1), TypeParam::template offset<4>());
    ASSERT_EQ(offsetof(Integral, m_int64_t_data2), TypeParam::template offset<5>());
    ASSERT_EQ(offsetof(Integral, m_uint64_t_data1), TypeParam::template offset<6>());
    ASSERT_EQ(offsetof(Integral, m_uint64_t_data2), TypeParam::template offset<7>());

    // 序列化后所需的内存大小
    ASSERT_EQ(sizeof(Integral), TypeParam::serialized_size(source));

    // 静态断言
    static_assert(offsetof(Integral, m_int32_t_data1) == TypeParam::template offset<0>());
    static_assert(offsetof(Integral, m_int32_t_data2) == TypeParam::template offset<1>());
    static_assert(offsetof(Integral, m_uint32_t_data1) == TypeParam::template offset<2>());
    static_assert(offsetof(Integral, m_uint32_t_data2) == TypeParam::template offset<3>());
    static_assert(offsetof(Integral, m_int64_t_data1) == TypeParam::template offset<4>());
    static_assert(offsetof(Integral, m_int64_t_data2) == TypeParam::template offset<5>());
    static_assert(offsetof(Integral, m_uint64_t_data1) == TypeParam::template offset<6>());
    static_assert(offsetof(Integral, m_uint64_t_data2) == TypeParam::template offset<7>());
    static_assert(sizeof(Integral) == TypeParam::serialized_size(source));
}

TYPED_TEST(CodeECForIntegerTestSuite, BoundsCheckTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        {
            std::span<std::byte> sp { raw.data(), raw.size() - 1 };
            ASSERT_FALSE(TypeParam::serialize(source, sp));
        }
        {
            std::span<std::byte> sp(static_cast<std::byte*>(nullptr), raw.size());
            ASSERT_FALSE(TypeParam::serialize(source, sp));
        }
    }
    {
        Integral res {};
        {
            std::span<const std::byte> sp { raw.data(), raw.size() - 1 };
            ASSERT_FALSE(TypeParam::deserialize(sp, res));
        }
        {
            std::span<const std::byte> sp (static_cast<std::byte*>(nullptr), raw.size()  );
            ASSERT_FALSE(TypeParam::deserialize(sp, res));
        }
    }
}

TYPED_TEST(CodeECForIntegerTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};
    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::template serialize<UncheckedPolicy>(source, sp));

        if constexpr (std::is_same_v<TypeParam, IntegralBigEndianSchema>)
        {
            ASSERT_EQ(expected_big_endian_bytes, raw);
        }

        if constexpr (std::is_same_v<TypeParam, IntegralLittleEndianSchema>)
        {
            ASSERT_EQ(expected_little_endian_bytes, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        Integral res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(source.m_int32_t_data1, res.m_int32_t_data1);
        ASSERT_EQ(source.m_int32_t_data2, res.m_int32_t_data2);
        ASSERT_EQ(source.m_uint32_t_data1, res.m_uint32_t_data1);
        ASSERT_EQ(source.m_uint32_t_data2, res.m_uint32_t_data2);
        ASSERT_EQ(source.m_int64_t_data1, res.m_int64_t_data1);
        ASSERT_EQ(source.m_int64_t_data2, res.m_int64_t_data2);
        ASSERT_EQ(source.m_uint64_t_data1, res.m_uint64_t_data1);
        ASSERT_EQ(source.m_uint64_t_data2, res.m_uint64_t_data2);
    }

    {
        std::span<const std::byte> sp { raw };
        std::int32_t m_int32_t_data1 = TypeParam::template get<0>(sp);
        ASSERT_EQ(16909060, m_int32_t_data1);

        std::int32_t m_int32_t_data2 = TypeParam::template get<1>(sp);
        ASSERT_EQ(-16909060, m_int32_t_data2);

        std::uint32_t m_uint32_t_data1 = TypeParam::template get<2>(sp);
        ASSERT_EQ(287454020u, m_uint32_t_data1);

        std::uint32_t m_uint32_t_data2 = TypeParam::template get<3>(sp);
        ASSERT_EQ(2864434397u, m_uint32_t_data2);

        std::int64_t m_int64_t_data1 = TypeParam::template get<4>(sp);
        ASSERT_EQ(72623859790382856, m_int64_t_data1);

        std::int64_t m_int64_t_data2 = TypeParam::template get<5>(sp);
        ASSERT_EQ(-72623859790382856, m_int64_t_data2);

        std::uint64_t m_uint64_t_data1 = TypeParam::template get<6>(sp);
        ASSERT_EQ(1234605616436508552ULL, m_uint64_t_data1);

        std::uint64_t m_uint64_t_data2 = TypeParam::template get<7>(sp);
        ASSERT_EQ(9843086184167632639ULL, m_uint64_t_data2);
    }

    {
        std::span<const std::byte> sp { raw };
        std::optional<std::int32_t> m_int32_t_data1 = TypeParam::template try_get<0>(sp);
        ASSERT_EQ(16909060, m_int32_t_data1);

        std::optional<std::int32_t> m_int32_t_data2 = TypeParam::template try_get<1>(sp);
        ASSERT_EQ(-16909060, m_int32_t_data2);

        std::optional<std::uint32_t> m_uint32_t_data1 = TypeParam::template try_get<2>(sp);
        ASSERT_EQ(287454020u, m_uint32_t_data1);

        std::optional<std::uint32_t> m_uint32_t_data2 = TypeParam::template try_get<3>(sp);
        ASSERT_EQ(2864434397u, m_uint32_t_data2);

        std::optional<std::int64_t> m_int64_t_data1 = TypeParam::template try_get<4>(sp);
        ASSERT_EQ(72623859790382856, m_int64_t_data1);

        std::optional<std::int64_t> m_int64_t_data2 = TypeParam::template try_get<5>(sp);
        ASSERT_EQ(-72623859790382856, m_int64_t_data2);

        std::optional<std::uint64_t> m_uint64_t_data1 = TypeParam::template try_get<6>(sp);
        ASSERT_EQ(1234605616436508552ULL, m_uint64_t_data1);

        std::optional<std::uint64_t> m_uint64_t_data2 = TypeParam::template try_get<7>(sp);
        ASSERT_EQ(9843086184167632639ULL, m_uint64_t_data2);
    }
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
