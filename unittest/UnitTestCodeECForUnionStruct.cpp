/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForUnionStruct.hpp 2026-12-03 16:00:18
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeEC.hpp"
#include "ForFieldInteger.hpp"
#include "ForFieldUnion.hpp"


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
        FieldInteger<&AStruct::a_a>,
        FieldInteger<&AStruct::a_b>
    >;

    using ALittleEndianSchema = Schema<
        FieldInteger<&AStruct::a_a, std::endian::little>,
        FieldInteger<&AStruct::a_b, std::endian::little>
    >;

    using BBigEndianSchema = Schema<
        FieldInteger<&BStruct::b_a>
    >;

    using BLittleEndianSchema = Schema<
        FieldInteger<&BStruct::b_a, std::endian::little>
    >;

    using CBigEndianSchema = Schema<
        FieldInteger<&CStruct::c_a>,
        FieldInteger<&CStruct::c_b>
    >;

    using CLittleEndianSchema = Schema<
        FieldInteger<&CStruct::c_a, std::endian::little>,
        FieldInteger<&CStruct::c_b, std::endian::little>
    >;

    using UnionStructBigEndianSchema = Schema<
        FieldInteger<&UnionStruct::type>,
        FieldPadding<3>,
        FieldUnion<&UnionStruct::payload,
                   [](const UnionStruct& m)
                   {
                       return m.type;
                   },
                   CaseStruct<1, &decltype(UnionStruct::payload)::a, ABigEndianSchema>,
                   CaseStruct<2, &decltype(UnionStruct::payload)::b, BBigEndianSchema>,
                   CaseStructArray<3, &decltype(UnionStruct::payload)::c, CBigEndianSchema>
        >
    >;

    using UnionStructLittleEndianSchema = Schema<
        FieldInteger<&UnionStruct::type, std::endian::little>,
        FieldPadding<3>,
        FieldUnion<&UnionStruct::payload,
                   [](const UnionStruct& m)
                   {
                       return m.type;
                   },
                   CaseStruct<1, &decltype(UnionStruct::payload)::a, ALittleEndianSchema>,
                   CaseStruct<2, &decltype(UnionStruct::payload)::b, BLittleEndianSchema>,
                   CaseStructArray<3, &decltype(UnionStruct::payload)::c, CLittleEndianSchema>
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
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(aMessage, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            ASSERT_EQ(kAlignedA_BE, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            ASSERT_EQ(kAlignedA_LE, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        UnionStruct res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(1u, res.type);
        ASSERT_EQ(0x1234U, res.payload.a.a_a);
        ASSERT_EQ(0x56U, res.payload.a.a_b);
    }

    {
        const std::uint8_t type = TypeParam::template get<0>(raw.data());
        ASSERT_EQ(1, type);
        const std::array<std::byte, 4> payload = TypeParam::template get<1>(raw.data());

        AStruct a {};

        const std::byte* p     = payload.data();
        const std::byte* p_end = payload.data() + payload.size();

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            ABigEndianSchema::deserialize(p, p_end, a);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            ALittleEndianSchema::deserialize(p, p_end, a);
        }

        ASSERT_EQ(0x1234U, a.a_a);
        ASSERT_EQ(0x56U, a.a_b);
    }
}

TYPED_TEST(CodeECForUnionAStructTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, 8> messageStream = []()
    {
        if constexpr (std::is_same_v<UnionStructBigEndianSchema, TypeParam>)
        {
            return kAlignedA_BE;
        }

        if constexpr (std::is_same_v<UnionStructLittleEndianSchema, TypeParam>)
        {
            return kAlignedA_LE;
        }
    }();

    std::byte* write_p   = messageStream.data();
    std::byte* write_end = messageStream.data() + messageStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);
    std::byte* union_p   = messageStream.data() + offsetof(UnionStruct, payload);
    std::byte* union_end = union_p + sizeof(UnionStruct::payload);

    if constexpr (std::is_same_v<UnionStructBigEndianSchema, TypeParam>)
    {
        ABigEndianSchema::convert_in_place(union_p, union_end);
    }

    if constexpr (std::is_same_v<UnionStructLittleEndianSchema, TypeParam>)
    {
        ALittleEndianSchema::convert_in_place(union_p, union_end);
    }

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(kAlignedA_LE, messageStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(kAlignedA_BE, messageStream);
    }

    const UnionStruct* pod = reinterpret_cast<UnionStruct*>(messageStream.data());

    ASSERT_EQ(1u, pod->type);
    ASSERT_EQ(0x1234U, pod->payload.a.a_a);
    ASSERT_EQ(0x56U, pod->payload.a.a_b);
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
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(bMessage, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            ASSERT_EQ(kAlignedB_BE, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            ASSERT_EQ(kAlignedB_LE, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        UnionStruct res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(2u, res.type);
        ASSERT_EQ(0x12345678u, res.payload.b.b_a);
    }

    {
        const std::uint8_t type = TypeParam::template get<0>(raw.data());
        ASSERT_EQ(2u, type);
        const std::array<std::byte, 4> payload = TypeParam::template get<1>(raw.data());

        BStruct b {};

        const std::byte* p     = payload.data();
        const std::byte* p_end = payload.data() + payload.size();

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            BBigEndianSchema::deserialize(p, p_end, b);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            BLittleEndianSchema::deserialize(p, p_end, b);
        }

        ASSERT_EQ(0x12345678u, b.b_a);
    }
}

TYPED_TEST(CodeECForUnionBStructTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, 8> messageStream = []()
    {
        if constexpr (std::is_same_v<UnionStructBigEndianSchema, TypeParam>)
        {
            return kAlignedB_BE;
        }

        if constexpr (std::is_same_v<UnionStructLittleEndianSchema, TypeParam>)
        {
            return kAlignedB_LE;
        }
    }();

    std::byte* write_p   = messageStream.data();
    std::byte* write_end = messageStream.data() + messageStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);
    std::byte* union_p   = messageStream.data() + offsetof(UnionStruct, payload);
    std::byte* union_end = union_p + sizeof(UnionStruct::payload);

    if constexpr (std::is_same_v<UnionStructBigEndianSchema, TypeParam>)
    {
        BBigEndianSchema::convert_in_place(union_p, union_end);
    }

    if constexpr (std::is_same_v<UnionStructLittleEndianSchema, TypeParam>)
    {
        BLittleEndianSchema::convert_in_place(union_p, union_end);
    }

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(kAlignedB_LE, messageStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ALittleEndianSchema::convert_in_place(union_p, union_end);
        ASSERT_EQ(kAlignedB_BE, messageStream);
    }

    const UnionStruct* pod = reinterpret_cast<UnionStruct*>(messageStream.data());

    ASSERT_EQ(2u, pod->type);
    ASSERT_EQ(0x12345678u, pod->payload.b.b_a);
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
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(CMessage, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            ASSERT_EQ(kAlignedC_BE, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            ASSERT_EQ(kAlignedC_LE, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        UnionStruct res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(3u, res.type);
        ASSERT_EQ(0x12, res.payload.c[0].c_a);
        ASSERT_EQ(0x34, res.payload.c[0].c_b);
        ASSERT_EQ(0x56, res.payload.c[1].c_a);
        ASSERT_EQ(0x78, res.payload.c[1].c_b);
    }

    {
        const std::uint8_t type = TypeParam::template get<0>(raw.data());
        ASSERT_EQ(3u, type);
        const std::array<std::byte, 4> payload = TypeParam::template get<1>(raw.data());

        CStruct c {};

        const std::byte* p     = payload.data();
        const std::byte* p_end = payload.data() + payload.size();

        if constexpr (std::is_same_v<TypeParam, UnionStructBigEndianSchema>)
        {
            CBigEndianSchema::deserialize(p, p_end, c);
            ASSERT_EQ(0x12, c.c_a);
            ASSERT_EQ(0x34, c.c_b);
            CBigEndianSchema::deserialize(p, p_end, c);
            ASSERT_EQ(0x56, c.c_a);
            ASSERT_EQ(0x78, c.c_b);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructLittleEndianSchema>)
        {
            CLittleEndianSchema::deserialize(p, p_end, c);
            ASSERT_EQ(0x12, c.c_a);
            ASSERT_EQ(0x34, c.c_b);
            CLittleEndianSchema::deserialize(p, p_end, c);
            ASSERT_EQ(0x56, c.c_a);
            ASSERT_EQ(0x78, c.c_b);
        }
    }
}

TYPED_TEST(CodeECForUnionCStructArrayTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, 8> messageStream = []()
    {
        if constexpr (std::is_same_v<UnionStructBigEndianSchema, TypeParam>)
        {
            return kAlignedC_BE;
        }

        if constexpr (std::is_same_v<UnionStructLittleEndianSchema, TypeParam>)
        {
            return kAlignedC_LE;
        }
    }();

    std::byte* write_p   = messageStream.data();
    std::byte* write_end = messageStream.data() + messageStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);
    std::byte* union_p   = messageStream.data() + offsetof(UnionStruct, payload);
    std::byte* union_end = union_p + sizeof(UnionStruct::payload);

    if constexpr (std::is_same_v<UnionStructBigEndianSchema, TypeParam>)
    {
        CBigEndianSchema::convert_in_place(union_p, union_end);
        CBigEndianSchema::convert_in_place(union_p, union_end);
    }

    if constexpr (std::is_same_v<UnionStructLittleEndianSchema, TypeParam>)
    {
        CLittleEndianSchema::convert_in_place(union_p, union_end);
        CLittleEndianSchema::convert_in_place(union_p, union_end);
    }

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(kAlignedC_LE, messageStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ALittleEndianSchema::convert_in_place(union_p, union_end);
        ASSERT_EQ(kAlignedC_BE, messageStream);
    }

    const UnionStruct* pod = reinterpret_cast<UnionStruct*>(messageStream.data());

    ASSERT_EQ(3u, pod->type);
    ASSERT_EQ(0x12, pod->payload.c[0].c_a);
    ASSERT_EQ(0x34, pod->payload.c[0].c_b);
    ASSERT_EQ(0x56, pod->payload.c[1].c_a);
    ASSERT_EQ(0x78, pod->payload.c[1].c_b);
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------