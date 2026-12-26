/***************************************************************************************************************************************************************
 * @file    CodeECForUnionBuiltin.cpp 2026-12-20 22:24:49
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldUnionType.hpp"
#include "ForFieldBuiltInType.hpp"
#include "ForFieldPadding.hpp"
#include "SchemaForStruct.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// Union 类型为 浮点
namespace
{
    enum class Type : uint8_t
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
        FieldBuiltInType<&UnionStructForBuiltin::type>,
        FieldPadding<7>,
        FieldUnion<&UnionStructForBuiltin::payload,
                   [](const UnionStructForBuiltin& m)
                   {
                       return m.type;
                   },
                   CaseBuiltin<Type::FLOAT, &decltype(UnionStructForBuiltin::payload)::fdata>,
                   CaseBuiltin<Type::UINT64, &decltype(UnionStructForBuiltin::payload)::idata>,
                   CaseBuiltin<Type::UINT16_ARRAY, &decltype(UnionStructForBuiltin::payload)::iarray>,
                   CaseBuiltin<Type::ENUM, &decltype(UnionStructForBuiltin::payload)::edata>
        >
    >;

    using UnionStructForBuiltintLittleEndianSchema = Schema<
        FieldBuiltInType<&UnionStructForBuiltin::type, std::endian::little>,
        FieldPadding<7>,
        FieldUnion<&UnionStructForBuiltin::payload,
                   [](const UnionStructForBuiltin& m)
                   {
                       return m.type;
                   },
                   CaseBuiltin<Type::FLOAT, &decltype(UnionStructForBuiltin::payload)::fdata, std::endian::little>,
                   CaseBuiltin<Type::UINT64, &decltype(UnionStructForBuiltin::payload)::idata, std::endian::little>,
                   CaseBuiltin<Type::UINT16_ARRAY, &decltype(UnionStructForBuiltin::payload)::iarray, std::endian::little>,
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
        .type = Type::FLOAT,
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
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(data_for_float, sp));

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_float, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_float, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        UnionStructForBuiltin res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(Type::FLOAT, res.type);
        ASSERT_FLOAT_EQ(3.14f, res.payload.fdata);
    }

    {
        std::span<const std::byte> sp { raw };

        const Type type = TypeParam::template get<0>(sp);
        ASSERT_EQ(Type::FLOAT, type);
        const std::array<std::byte, 8> payload = TypeParam::template get<1>(sp);

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_float[8], payload[0]);
            ASSERT_EQ(expected_be_float[9], payload[1]);
            ASSERT_EQ(expected_be_float[10], payload[2]);
            ASSERT_EQ(expected_be_float[11], payload[3]);

            float            value {};
            std::span<const std::byte> floatSp { payload };

            BuiltinTypeCodec<float>::deserialize(floatSp, value);
            ASSERT_FLOAT_EQ(3.14f, value);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_float[8], payload[0]);
            ASSERT_EQ(expected_le_float[9], payload[1]);
            ASSERT_EQ(expected_le_float[10], payload[2]);
            ASSERT_EQ(expected_le_float[11], payload[3]);

            float            value {};
            std::span<const std::byte> floatSp { payload };
            BuiltinTypeCodec<float, std::endian::little>::deserialize(floatSp, value);
            ASSERT_FLOAT_EQ(3.14f, value);
        }
    }
}
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union 类型为 uint64_t

namespace
{
    template <typename T>
    class CodeECForUnionForUin64TestSuite
        : public testing::Test
    {
    };
}

TYPED_TEST_SUITE(CodeECForUnionForUin64TestSuite, CodeECForUnionBuiltinTestTypes, NameGenerator);

namespace
{
    constexpr UnionStructForBuiltin data_for_int
    {
        .type = Type::UINT64,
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
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(data_for_int, sp));

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_int, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_int, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        UnionStructForBuiltin res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(Type::UINT64, res.type);
        ASSERT_EQ(0x12345678, res.payload.idata);
    }

    {
        std::span<const std::byte> sp { raw };

        const Type type = TypeParam::template get<0>(sp);
        ASSERT_EQ(Type::UINT64, type);
        const std::array<std::byte, 8> payload = TypeParam::template get<1>(sp);

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            uint64_t         value {};
            std::span<const std::byte> intSp { payload };
            BuiltinTypeCodec<uint64_t>::deserialize(intSp, value);
            ASSERT_EQ(0x12345678, value);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            uint64_t         value {};
            std::span<const std::byte> intSp { payload };
            BuiltinTypeCodec<uint64_t, std::endian::little>::deserialize(intSp, value);
            ASSERT_EQ(0x12345678, value);
        }
    }
}
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union 类型为 uint16_t[2]
namespace
{
    template <typename T>
    class CodeECForUnionForUint16ArrayTestSuite
        : public testing::Test
    {
    };
}

TYPED_TEST_SUITE(CodeECForUnionForUint16ArrayTestSuite, CodeECForUnionBuiltinTestTypes, NameGenerator);

namespace
{
    constexpr UnionStructForBuiltin data_for_int_array
    {
        .type = Type::UINT16_ARRAY,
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
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(data_for_int_array, sp));

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_int_array, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_int_array, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        UnionStructForBuiltin res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(Type::UINT16_ARRAY, res.type);
        ASSERT_EQ(0x1234, res.payload.iarray[0]);
        ASSERT_EQ(0x5678, res.payload.iarray[1]);
    }

    {
        std::span<const std::byte> sp { raw };
        const Type type = TypeParam::template get<0>(sp);
        ASSERT_EQ(Type::UINT16_ARRAY, type);
        const std::array<std::byte, 8> payload = TypeParam::template get<1>(sp);

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            uint16_t         value {};
            std::span<const std::byte> intSp { payload };
            BuiltinTypeCodec<uint16_t>::deserialize(intSp, value);
            ASSERT_EQ(0x1234, value);
            BuiltinTypeCodec<uint16_t>::deserialize(intSp, value);
            ASSERT_EQ(0x5678, value);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            uint16_t         value {};
            std::span<const std::byte> intSp { payload };
            BuiltinTypeCodec<uint16_t, std::endian::little>::deserialize(intSp, value);
            ASSERT_EQ(0x1234, value);
            BuiltinTypeCodec<uint16_t, std::endian::little>::deserialize(intSp, value);
            ASSERT_EQ(0x5678, value);
        }
    }
}


//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// Union 类型为 enum
namespace
{
    namespace
    {
        template <typename T>
        class CodeECForUnionForEnumTestSuite
            : public testing::Test
        {
        };
    }
}

TYPED_TEST_SUITE(CodeECForUnionForEnumTestSuite, CodeECForUnionBuiltinTestTypes, NameGenerator);

namespace
{
    constexpr UnionStructForBuiltin data_for_enum
    {
        .type = Type::ENUM,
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
        std::span<std::byte> sp { raw };

        ASSERT_TRUE(TypeParam::serialize(data_for_enum, sp));

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            ASSERT_EQ(expected_be_enum, raw);
        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            ASSERT_EQ(expected_le_enum, raw);
        }

        ASSERT_TRUE(sp.empty());
    }

    {
        UnionStructForBuiltin res {};

        std::span<const std::byte> sp { raw };
        ASSERT_TRUE(TypeParam::deserialize(sp, res));
        ASSERT_TRUE(sp.empty());

        ASSERT_EQ(Type::ENUM, res.type);
        ASSERT_EQ(Version::VER_001, res.payload.edata);
    }


    {
        std::span<const std::byte> sp { raw };
        const Type type = TypeParam::template get<0>(sp);
        ASSERT_EQ(Type::ENUM, type);
        const std::array<std::byte, 8> payload = TypeParam::template get<1>(sp);

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltinBigEndianSchema>)
        {
            Version         value {};
            std::span<const std::byte> sp { payload };

            BuiltinTypeCodec<Version>::deserialize(sp, value);
            ASSERT_EQ(Version::VER_001, value);

        }

        if constexpr (std::is_same_v<TypeParam, UnionStructForBuiltintLittleEndianSchema>)
        {
            Version         value {};
            std::span<const std::byte> bsp { payload };
            BuiltinTypeCodec<Version, std::endian::little>::deserialize(bsp, value);
            ASSERT_EQ(Version::VER_001, value);
        }
    }
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
