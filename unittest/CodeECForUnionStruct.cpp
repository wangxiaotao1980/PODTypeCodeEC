/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForUnionStruct.hpp 2026-12-03 16:00:18
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "SchemaForStruct.hpp"
#include "ForFieldBuiltInType.hpp"
#include "ForFieldUnionType.hpp"
#include "ForFieldPadding.hpp"

#include <array>


#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union for AStruct
namespace
{
    struct AStruct
    {
        std::uint16_t a_a;
        std::uint8_t  a_b;
    };

    struct BStruct
    {
        std::uint32_t b_a;
    };

    struct CStruct
    {
        std::uint8_t c_a;
        std::uint8_t c_b;
    };

    struct UnionStruct
    {
        std::uint8_t type;

        union
        {
            AStruct a;
            BStruct b;
            CStruct c[2];
        } payload;
    };

    using ABigEndianSchema = Schema<
        FieldBuiltInType<&AStruct::a_a>,
        FieldBuiltInType<&AStruct::a_b>
    >;

    using ALittleEndianSchema = Schema<
        FieldBuiltInType<&AStruct::a_a, std::endian::little>,
        FieldBuiltInType<&AStruct::a_b, std::endian::little>
    >;

    using BBigEndianSchema = Schema<
        FieldBuiltInType<&BStruct::b_a>
    >;

    using BLittleEndianSchema = Schema<
        FieldBuiltInType<&BStruct::b_a, std::endian::little>
    >;

    using CBigEndianSchema = Schema<
        FieldBuiltInType<&CStruct::c_a>,
        FieldBuiltInType<&CStruct::c_b>
    >;

    using CLittleEndianSchema = Schema<
        FieldBuiltInType<&CStruct::c_a, std::endian::little>,
        FieldBuiltInType<&CStruct::c_b, std::endian::little>
    >;

    using UnionStructBigEndianSchema = Schema<
        FieldBuiltInType<&UnionStruct::type>,
        FieldPadding<3>,
        FieldUnion<&UnionStruct::payload,
                   [](const UnionStruct& m)
                   {
                       return m.type;
                   },
                   CaseStruct<1, &decltype(UnionStruct::payload)::a, ABigEndianSchema>,
                   CaseStruct<2, &decltype(UnionStruct::payload)::b, BBigEndianSchema>,
                   CaseStruct<3, &decltype(UnionStruct::payload)::c, CBigEndianSchema>
        >
    >;

    using UnionStructLittleEndianSchema = Schema<
        FieldBuiltInType<&UnionStruct::type, std::endian::little>,
        FieldPadding<3>,
        FieldUnion<&UnionStruct::payload,
                   [](const UnionStruct& m)
                   {
                       return m.type;
                   },
                   CaseStruct<1, &decltype(UnionStruct::payload)::a, ALittleEndianSchema>,
                   CaseStruct<2, &decltype(UnionStruct::payload)::b, BLittleEndianSchema>,
                   CaseStruct<3, &decltype(UnionStruct::payload)::c, CLittleEndianSchema>
        >
    >;

    template <typename T>
    class CodeECForUnionAStructTestSuite
            : public testing::Test
    {};

    using UnitTestCodeECForUnionTestTypes = ::testing::Types<UnionStructBigEndianSchema, UnionStructLittleEndianSchema>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, UnionStructBigEndianSchema>)
            {
                return "UnionStructBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, UnionStructLittleEndianSchema>)
            {
                return "UnionStructLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}

TYPED_TEST_SUITE(CodeECForUnionAStructTestSuite, UnitTestCodeECForUnionTestTypes, NameGenerator);

namespace
{
    UnionStruct aMessage {
                .type    = 1u,
                .payload = { .a = { .a_a = 0x1234u, .a_b = 0x56u } },
            };

    // Case A: type = 0x01, a_a = 0x1234, a_b = 0x56 (含4字节padding)
    constexpr std::array<std::byte, 8> kAlignedA_BE = { std::byte { 0x01 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                                                        std::byte { 0x12 }, std::byte { 0x34 }, std::byte { 0x56 }, std::byte { 0x00 } };
    constexpr std::array<std::byte, 8> kAlignedA_LE = { std::byte { 0x01 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                                                        std::byte { 0x34 }, std::byte { 0x12 }, std::byte { 0x56 }, std::byte { 0x00 } };
}

TYPED_TEST(CodeECForUnionAStructTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};

    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(aMessage, sp));

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            ASSERT_EQ(kAlignedA_BE, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            ASSERT_EQ(kAlignedA_LE, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        UnionStruct res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(1u, res.type);
        ASSERT_EQ(0x1234U, res.payload.a.a_a);
        ASSERT_EQ(0x56U, res.payload.a.a_b);
    }

    {
        
        const std::uint8_t type = TypeParam::template get<0>(std::span<const std::byte>  { raw });
        ASSERT_EQ(1, type);
        const std::array<std::byte, 4> payload = TypeParam::template get<1>(std::span<const std::byte>  { raw });

        AStruct a {};

        std::span<const std::byte> sp { payload };


        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            ABigEndianSchema::deserialize(sp, a);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            ALittleEndianSchema::deserialize(sp, a);
        }

        ASSERT_EQ(0x1234U, a.a_a);
        ASSERT_EQ(0x56U, a.a_b);
    }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union for BStruct
namespace
{
    template <typename T>
    class CodeECForUnionBStructTestSuite
            : public testing::Test
    {};
}

TYPED_TEST_SUITE(CodeECForUnionBStructTestSuite, UnitTestCodeECForUnionTestTypes, NameGenerator);

namespace
{
    UnionStruct bMessage {
                .type    = 2u,
                .payload = { .b = { .b_a = 0x12345678u } },
            };

    // Case B: type = 0x02, b_a = 0x12345678 (含3字节padding)
    constexpr std::array<std::byte, 8> kAlignedB_BE = { std::byte { 0x02 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                                                        std::byte { 0x12 }, std::byte { 0x34 }, std::byte { 0x56 }, std::byte { 0x78 } };
    constexpr std::array<std::byte, 8> kAlignedB_LE = { std::byte { 0x02 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                                                        std::byte { 0x78 }, std::byte { 0x56 }, std::byte { 0x34 }, std::byte { 0x12 } };
}

TYPED_TEST(CodeECForUnionBStructTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};

    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(bMessage, sp));

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            ASSERT_EQ(kAlignedB_BE, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            ASSERT_EQ(kAlignedB_LE, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        UnionStruct res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(2u, res.type);
        ASSERT_EQ(0x12345678u, res.payload.b.b_a);
    }

    {
        const std::uint8_t type = TypeParam::template get<0>(std::span<const std::byte>  { raw });
        ASSERT_EQ(2u, type);
        const std::array<std::byte, 4> payload = TypeParam::template get<1>(std::span<const std::byte>  { raw });

        BStruct b {};

        std::span<const std::byte> sp { payload };

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            BBigEndianSchema::deserialize(sp, b);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            BLittleEndianSchema::deserialize(sp, b);
        }

        ASSERT_EQ(0x12345678u, b.b_a);
    }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union for CStruct[2]
namespace
{
    template <typename T>
    class CodeECForUnionCStructArrayTestSuite
            : public testing::Test
    {};
}

TYPED_TEST_SUITE(CodeECForUnionCStructArrayTestSuite, UnitTestCodeECForUnionTestTypes, NameGenerator);

namespace
{
    UnionStruct CMessage {
                .type    = 3u,
                .payload = { .c = { { .c_a = 0x12, .c_b = 0x34 }, { .c_a = 0x56, .c_b = 0x78 } } },
            };

    // Case B: type = 0x02, b_a = 0x12345678 (含3字节padding)
    constexpr std::array<std::byte, 8> kAlignedC_BE = { std::byte { 0x03 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                                                        std::byte { 0x12 }, std::byte { 0x34 }, std::byte { 0x56 }, std::byte { 0x78 } };
    constexpr std::array<std::byte, 8> kAlignedC_LE = { std::byte { 0x03 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                                                        std::byte { 0x12 }, std::byte { 0x34 }, std::byte { 0x56 }, std::byte { 0x78 } };
}

TYPED_TEST(CodeECForUnionCStructArrayTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};

    {
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(CMessage, sp));

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            ASSERT_EQ(kAlignedC_BE, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            ASSERT_EQ(kAlignedC_LE, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        UnionStruct res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(3u, res.type);
        ASSERT_EQ(0x12, res.payload.c[0].c_a);
        ASSERT_EQ(0x34, res.payload.c[0].c_b);
        ASSERT_EQ(0x56, res.payload.c[1].c_a);
        ASSERT_EQ(0x78, res.payload.c[1].c_b);
    }

    {
        const std::uint8_t type = TypeParam::template get<0>(std::span<const std::byte> { raw });
        ASSERT_EQ(3u, type);
        const std::array<std::byte, 4> payload = TypeParam::template get<1>(std::span<const std::byte> { raw });

        CStruct c {};


        std::span<const std::byte> sp { payload };

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            CBigEndianSchema::deserialize(sp, c);
            ASSERT_EQ(0x12, c.c_a);
            ASSERT_EQ(0x34, c.c_b);
            CBigEndianSchema::deserialize(sp, c);
            ASSERT_EQ(0x56, c.c_a);
            ASSERT_EQ(0x78, c.c_b);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            CLittleEndianSchema::deserialize(sp, c);
            ASSERT_EQ(0x12, c.c_a);
            ASSERT_EQ(0x34, c.c_b);
            CLittleEndianSchema::deserialize(sp, c);
            ASSERT_EQ(0x56, c.c_a);
            ASSERT_EQ(0x78, c.c_b);
        }
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------