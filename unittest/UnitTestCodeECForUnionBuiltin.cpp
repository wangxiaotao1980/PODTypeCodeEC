/***************************************************************************************************************************************************************
 * @file    UnitTestCodeECForUnionBuiltin.cpp 2026-12-10 21:57:51
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeEC.hpp"
#include "ForFieldEnum.hpp"
#include "ForFieldUnion.hpp"


#include <array>

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union 类型为 浮点
namespace
{
    enum class Type: uint8_t
    {
        FLOAT        = 1,
        UINT64       = 2,
        UINT16_ARRAY = 3,
        ENUM         = 4,
    };

    enum class Version : uint16_t
    {
        VER_000 = 0,
        VER_001 = 1,
        VER_002 = 2,
    };

    struct UnionStructForBuiltin
    {
        Type type;

        union
        {
            float    fdata;
            uint64_t idata;
            uint16_t iarray[2];
            Version  edata;
        } payload;
    };

    static_assert(8 == offsetof(UnionStructForBuiltin, payload));

    using UnionStructForBuiltinBigEndianSchema = Schema<
        FieldEnum<&UnionStructForBuiltin::type>,
        FieldPadding<7>,
        FieldUnion<&UnionStructForBuiltin::payload,
                   [](const UnionStructForBuiltin& m)
                   {
                       return m.type;
                   },
                   CaseBuiltin<Type::FLOAT, &decltype(UnionStructForBuiltin::payload)::fdata>,
                   CaseBuiltin<Type::UINT64, &decltype(UnionStructForBuiltin::payload)::idata>,
                   CaseBuiltinArray<Type::UINT16_ARRAY, &decltype(UnionStructForBuiltin::payload)::iarray>,
                   CaseBuiltin<Type::ENUM, &decltype(UnionStructForBuiltin::payload)::edata>
        >
    >;

    using UnionStructForBuiltintLittleEndianSchema = Schema<
        FieldEnum<&UnionStructForBuiltin::type, std::endian::little>,
        FieldPadding<7>,
        FieldUnion<&UnionStructForBuiltin::payload,
                   [](const UnionStructForBuiltin& m)
                   {
                       return m.type;
                   },
                   CaseBuiltin<Type::FLOAT, &decltype(UnionStructForBuiltin::payload)::fdata, std::endian::little>,
                   CaseBuiltin<Type::UINT64, &decltype(UnionStructForBuiltin::payload)::idata, std::endian::little>,
                   CaseBuiltinArray<Type::UINT16_ARRAY, &decltype(UnionStructForBuiltin::payload)::iarray, std::endian::little>,
                   CaseBuiltin<Type::ENUM, &decltype(UnionStructForBuiltin::payload)::edata, std::endian::little>
        >
    >;

    template <typename T>
    class CodeECForUnionForFloatTestSuite
            : public testing::Test
    {};

    using CodeECForUnionBuiltinTestTypes = ::testing::Types<UnionStructForBuiltinBigEndianSchema, UnionStructForBuiltintLittleEndianSchema>;

    class NameGenerator
    {
    public:
        template <typename T>
        static std::string GetName(const int i)
        {
            if constexpr (std::is_same_v<T, UnionStructForBuiltinBigEndianSchema>)
            {
                return "UnionStructForBuiltinBigEndianSchema";
            }
            if constexpr (std::is_same_v<T, UnionStructForBuiltintLittleEndianSchema>)
            {
                return "UnionStructForBuiltintLittleEndianSchema";
            }
            return std::to_string(i);
        }
    };
}

TYPED_TEST_SUITE(CodeECForUnionForFloatTestSuite, CodeECForUnionBuiltinTestTypes, NameGenerator);

namespace
{
    constexpr UnionStructForBuiltin data_for_float
            {
                .type    = Type::FLOAT,
                .payload = { .fdata = 3.14f },
            };

    constexpr std::array<std::byte, 16> expected_be_float = {
                std::byte { 0x01 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x40 }, std::byte { 0x48 }, std::byte { 0xF5 }, std::byte { 0xC3 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },

            };

    constexpr std::array<std::byte, 16> expected_le_float = {
                std::byte { 0x01 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0xC3 }, std::byte { 0xF5 }, std::byte { 0x48 }, std::byte { 0x40 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };
}

TYPED_TEST(CodeECForUnionForFloatTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};

    {
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(data_for_float, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_float, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_float, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        UnionStructForBuiltin res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(Type::FLOAT, res.type);
        ASSERT_FLOAT_EQ(3.14f, res.payload.fdata);
    }

    {
        const Type type = TypeParam::template get<0>(raw.data());
        ASSERT_EQ(Type::FLOAT, type);
        const std::array<std::byte, 8> payload = TypeParam::template get<1>(raw.data());

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_float[8], payload[0]);
            ASSERT_EQ(expected_be_float[9], payload[1]);
            ASSERT_EQ(expected_be_float[10], payload[2]);
            ASSERT_EQ(expected_be_float[11], payload[3]);

            float            value {};
            const std::byte* float_p   = payload.data();
            const std::byte* float_end = payload.data() + payload.size();
            BuiltinTypeCodec<float>::deserialize(float_p, float_end, value);
            ASSERT_FLOAT_EQ(3.14f, value);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_float[8], payload[0]);
            ASSERT_EQ(expected_le_float[9], payload[1]);
            ASSERT_EQ(expected_le_float[10], payload[2]);
            ASSERT_EQ(expected_le_float[11], payload[3]);

            float            value {};
            const std::byte* float_p   = payload.data();
            const std::byte* float_end = payload.data() + payload.size();
            BuiltinTypeCodec<float, std::endian::little>::deserialize(float_p, float_end, value);
            ASSERT_FLOAT_EQ(3.14f, value);
        }
    }
}

TYPED_TEST(CodeECForUnionForFloatTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, TypeParam::size> unionStructStream = []()
    {
        if constexpr (std::is_same_v<UnionStructForBuiltinBigEndianSchema, TypeParam>)
        {
            return expected_be_float;
        }

        if constexpr (std::is_same_v<UnionStructForBuiltintLittleEndianSchema, TypeParam>)
        {
            return expected_le_float;
        }
    }();

    std::byte* write_p   = unionStructStream.data();
    std::byte* write_end = unionStructStream.data() + unionStructStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);
    std::byte* union_p   = unionStructStream.data() + offsetof(UnionStructForBuiltin, payload);
    std::byte* union_end = union_p + sizeof(UnionStructForBuiltin::payload);

    if constexpr (std::is_same_v<UnionStructForBuiltinBigEndianSchema, TypeParam>)
    {
        BuiltinTypeCodec<float>::convert_in_place(union_p, union_end);
    }

    if constexpr (std::is_same_v<UnionStructForBuiltintLittleEndianSchema, TypeParam>)
    {
        BuiltinTypeCodec<float, std::endian::little>::convert_in_place(union_p, union_end);
    }

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_le_float, unionStructStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_be_float, unionStructStream);
    }

    const UnionStructForBuiltin* pod = reinterpret_cast<UnionStructForBuiltin*>(unionStructStream.data());

    ASSERT_EQ(Type::FLOAT, pod->type);
    ASSERT_FLOAT_EQ(3.14f, pod->payload.fdata);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union 类型为 uint64_t

namespace
{
    template <typename T>
    class CodeECForUnionForUin64TestSuite
            : public testing::Test
    {};
}

TYPED_TEST_SUITE(CodeECForUnionForUin64TestSuite, CodeECForUnionBuiltinTestTypes, NameGenerator);

namespace
{
    constexpr UnionStructForBuiltin data_for_int
            {
                .type    = Type::UINT64,
                .payload = { .idata = 0x12345678 },
            };

    constexpr std::array<std::byte, sizeof(UnionStructForBuiltin)> expected_be_int = {
                std::byte { 0x02 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x12 }, std::byte { 0x34 }, std::byte { 0x56 }, std::byte { 0x78 },

            };

    constexpr std::array<std::byte, sizeof(UnionStructForBuiltin)> expected_le_int = {
                std::byte { 0x02 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x78 }, std::byte { 0x56 }, std::byte { 0x34 }, std::byte { 0x12 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };
}

TYPED_TEST(CodeECForUnionForUin64TestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, sizeof(UnionStructForBuiltin)> raw {};

    {
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(data_for_int, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_int, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_int, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        UnionStructForBuiltin res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(Type::UINT64, res.type);
        ASSERT_EQ(0x12345678, res.payload.idata);
    }

    {
        const Type type = TypeParam::template get<0>(raw.data());
        ASSERT_EQ(Type::UINT64, type);
        const std::array<std::byte, 8> payload = TypeParam::template get<1>(raw.data());

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            uint64_t         value {};
            const std::byte* float_p   = payload.data();
            const std::byte* float_end = payload.data() + payload.size();
            BuiltinTypeCodec<uint64_t>::deserialize(float_p, float_end, value);
            ASSERT_EQ(0x12345678, value);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            uint64_t         value {};
            const std::byte* float_p   = payload.data();
            const std::byte* float_end = payload.data() + payload.size();
            BuiltinTypeCodec<uint64_t, std::endian::little>::deserialize(float_p, float_end, value);
            ASSERT_EQ(0x12345678, value);
        }
    }
}

TYPED_TEST(CodeECForUnionForUin64TestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, sizeof(UnionStructForBuiltin)> unionStructStream = []()
    {
        if constexpr (std::is_same_v<UnionStructForBuiltinBigEndianSchema, TypeParam>)
        {
            return expected_be_int;
        }

        if constexpr (std::is_same_v<UnionStructForBuiltintLittleEndianSchema, TypeParam>)
        {
            return expected_le_int;
        }
    }();

    std::byte* write_p   = unionStructStream.data();
    std::byte* write_end = unionStructStream.data() + unionStructStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);
    std::byte* union_p   = unionStructStream.data() + offsetof(UnionStructForBuiltin, payload);
    std::byte* union_end = union_p + sizeof(UnionStructForBuiltin::payload);

    if constexpr (std::is_same_v<UnionStructForBuiltinBigEndianSchema, TypeParam>)
    {
        BuiltinTypeCodec<uint64_t>::convert_in_place(union_p, union_end);
    }

    if constexpr (std::is_same_v<UnionStructForBuiltintLittleEndianSchema, TypeParam>)
    {
        BuiltinTypeCodec<uint64_t, std::endian::little>::convert_in_place(union_p, union_end);
    }

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_le_int, unionStructStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_be_int, unionStructStream);
    }

    const UnionStructForBuiltin* pod = reinterpret_cast<UnionStructForBuiltin*>(unionStructStream.data());

    ASSERT_EQ(Type::UINT64, pod->type);
    ASSERT_EQ(0x12345678u, pod->payload.idata);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union 类型为 uint16_t[2]
namespace
{
    template <typename T>
    class CodeECForUnionForUint16ArrayTestSuite
            : public testing::Test
    {};
}

TYPED_TEST_SUITE(CodeECForUnionForUint16ArrayTestSuite, CodeECForUnionBuiltinTestTypes, NameGenerator);

namespace
{
    constexpr UnionStructForBuiltin data_for_int_array
            {
                .type    = Type::UINT16_ARRAY,
                .payload = { .iarray = { 0x1234, 0x5678 } },
            };

    constexpr std::array<std::byte, sizeof(UnionStructForBuiltin)> expected_le_int_array = {
                std::byte { 0x03 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x34 }, std::byte { 0x12 }, std::byte { 0x78 }, std::byte { 0x56 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };

    constexpr std::array<std::byte, sizeof(UnionStructForBuiltin)> expected_be_int_array = {
                std::byte { 0x03 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x12 }, std::byte { 0x34 }, std::byte { 0x56 }, std::byte { 0x78 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };
}

TYPED_TEST(CodeECForUnionForUint16ArrayTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};

    {
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(data_for_int_array, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_int_array, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_int_array, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        UnionStructForBuiltin res {};

        const std::byte* read_p   = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(Type::UINT16_ARRAY, res.type);
        ASSERT_EQ(0x1234, res.payload.iarray[0]);
        ASSERT_EQ(0x5678, res.payload.iarray[1]);
    }

    {
        const Type type = TypeParam::template get<0>(raw.data());
        ASSERT_EQ(Type::UINT16_ARRAY, type);
        const std::array<std::byte, 8> payload = TypeParam::template get<1>(raw.data());

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            uint16_t         value {};
            const std::byte* float_p   = payload.data();
            const std::byte* float_end = payload.data() + payload.size();
            BuiltinTypeCodec<uint16_t>::deserialize(float_p, float_end, value);
            ASSERT_EQ(0x1234, value);
            BuiltinTypeCodec<uint16_t>::deserialize(float_p, float_end, value);
            ASSERT_EQ(0x5678, value);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            uint16_t         value {};
            const std::byte* float_p   = payload.data();
            const std::byte* float_end = payload.data() + payload.size();
            BuiltinTypeCodec<uint16_t, std::endian::little>::deserialize(float_p, float_end, value);
            ASSERT_EQ(0x1234, value);
            BuiltinTypeCodec<uint16_t, std::endian::little>::deserialize(float_p, float_end, value);
            ASSERT_EQ(0x5678, value);
        }
    }
}

TYPED_TEST(CodeECForUnionForUint16ArrayTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, TypeParam::size> unionStructStream = []()
    {
        if constexpr (std::is_same_v<UnionStructForBuiltinBigEndianSchema, TypeParam>)
        {
            return expected_be_int_array;
        }

        if constexpr (std::is_same_v<UnionStructForBuiltintLittleEndianSchema, TypeParam>)
        {
            return expected_le_int_array;
        }
    }();

    std::byte* write_p   = unionStructStream.data();
    std::byte* write_end = unionStructStream.data() + unionStructStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);
    std::byte* union_p   = unionStructStream.data() + offsetof(UnionStructForBuiltin, payload);
    std::byte* union_end = union_p + sizeof(UnionStructForBuiltin::payload);

    if constexpr (std::is_same_v<UnionStructForBuiltinBigEndianSchema, TypeParam>)
    {
        BuiltinTypeCodec<uint16_t>::convert_in_place(union_p, union_end);
        BuiltinTypeCodec<uint16_t>::convert_in_place(union_p, union_end);
    }

    if constexpr (std::is_same_v<UnionStructForBuiltintLittleEndianSchema, TypeParam>)
    {
        BuiltinTypeCodec<uint32_t, std::endian::little>::convert_in_place(union_p, union_end);
        BuiltinTypeCodec<uint32_t, std::endian::little>::convert_in_place(union_p, union_end);
    }

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_le_int_array, unionStructStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_be_int_array, unionStructStream);
    }

    const UnionStructForBuiltin* pod = reinterpret_cast<UnionStructForBuiltin*>(unionStructStream.data());

    ASSERT_EQ(Type::UINT16_ARRAY, pod->type);
    ASSERT_EQ(0x1234u, pod->payload.iarray[0]);
    ASSERT_EQ(0x5678u, pod->payload.iarray[1]);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union 类型为 enum
namespace
{ namespace
{
    template <typename T>
    class CodeECForUnionForEnumTestSuite
            : public testing::Test
    {};
}}

TYPED_TEST_SUITE(CodeECForUnionForEnumTestSuite, CodeECForUnionBuiltinTestTypes, NameGenerator);

namespace
{
    constexpr UnionStructForBuiltin data_for_enum
            {
                .type    = Type::ENUM,
                .payload = { .edata = Version::VER_001 },
            };

    constexpr std::array<std::byte, sizeof(UnionStructForBuiltin)> expected_be_enum = {
                std::byte { 0x04 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x01 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };

    constexpr std::array<std::byte, sizeof(UnionStructForBuiltin)> expected_le_enum = {
                std::byte { 0x04 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x01 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
                std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 }, std::byte { 0x00 },
            };
}


TYPED_TEST(CodeECForUnionForEnumTestSuite, SerialationAndDeSerialationTestCase)
{
    std::array<std::byte, TypeParam::size> raw {};

    {
        std::byte* write_p   = raw.data();
        const std::byte* write_end = raw.data() + raw.size();

        ASSERT_TRUE(TypeParam::serialize(data_for_enum, write_p, write_end));

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_enum, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_enum, raw);
        }

        ASSERT_EQ(write_p, write_end);
    }

    {
        UnionStructForBuiltin res {};

        const std::byte* read_p = raw.data();
        const std::byte* read_end = raw.data() + raw.size();
        ASSERT_TRUE(TypeParam::deserialize(read_p, read_end, res));
        ASSERT_EQ(read_p, read_end);

        ASSERT_EQ(Type::ENUM, res.type);
        ASSERT_EQ(Version::VER_001, res.payload.edata);
    }


    {
        const Type type = TypeParam::template get<0>(raw.data());
        ASSERT_EQ(Type::ENUM, type);
        const std::array<std::byte, 8> payload = TypeParam::template get<1>(raw.data());

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            Version         value {};
            const std::byte* float_p = payload.data();
            const std::byte* float_end = payload.data() + payload.size();
            BuiltinTypeCodec<Version>::deserialize(float_p, float_end, value);
            ASSERT_EQ(Version::VER_001, value);

        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            Version         value {};
            const std::byte* float_p = payload.data();
            const std::byte* float_end = payload.data() + payload.size();
            BuiltinTypeCodec<Version, std::endian::little>::deserialize(float_p, float_end, value);
            ASSERT_EQ(Version::VER_001, value);
        }
    }

}

TYPED_TEST(CodeECForUnionForEnumTestSuite, ConvertInPlaceTestCase)
{
    std::array<std::byte, TypeParam::size> unionStructStream = []()
        {
            if constexpr (std::is_same_v<UnionStructForBuiltinBigEndianSchema, TypeParam>)
            {
                return expected_be_enum;
            }

            if constexpr (std::is_same_v<UnionStructForBuiltintLittleEndianSchema, TypeParam>)
            {
                return expected_le_enum;
            }
        }();

    std::byte* write_p = unionStructStream.data();
    std::byte* write_end = unionStructStream.data() + unionStructStream.size();

    ASSERT_TRUE(TypeParam::convert_in_place(write_p, write_end));
    ASSERT_EQ(write_p, write_end);
    std::byte* union_p = unionStructStream.data() + offsetof(UnionStructForBuiltin, payload);
    std::byte* union_end = union_p + sizeof(UnionStructForBuiltin::payload);

    if constexpr (std::is_same_v<UnionStructForBuiltinBigEndianSchema, TypeParam>)
    {
        BuiltinTypeCodec<Version>::convert_in_place(union_p, union_end);
    }

    if constexpr (std::is_same_v<UnionStructForBuiltintLittleEndianSchema, TypeParam>)
    {
        BuiltinTypeCodec<Version, std::endian::little>::convert_in_place(union_p, union_end);
    }

    if constexpr (std::endian::little == std::endian::native)
    {
        ASSERT_EQ(expected_le_enum, unionStructStream);
    }

    if constexpr (std::endian::big == std::endian::native)
    {
        ASSERT_EQ(expected_be_enum, unionStructStream);
    }

    const UnionStructForBuiltin* pod = reinterpret_cast<UnionStructForBuiltin*>(unionStructStream.data());

    ASSERT_EQ(Type::ENUM, pod->type);
    ASSERT_EQ(Version::VER_001, pod->payload.edata);
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------