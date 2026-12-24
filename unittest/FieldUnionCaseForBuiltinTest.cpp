/***************************************************************************************************************************************************************
 * @file    FieldUnionCaseForBuiltinTest.cpp 2026-12-18 20:18:42
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "ForFieldUnionType.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    enum class ValueTag : uint8_t
    {
        Int32Val = 1,
        DoubleVal = 2,
        StatusVal = 3
    };

    enum class DeviceStatus : uint16_t
    {
        Online = 0x0102,
        Offline = 0xDEAD
    };

    union ScalarPayloadUnion
    {
        int32_t      i32;
        double       f64;
        DeviceStatus status;
    };

    using Int32Case = CaseBuiltin<ValueTag::Int32Val, &ScalarPayloadUnion::i32, std::endian::big>;
    using DoubleCase = CaseBuiltin<ValueTag::DoubleVal, &ScalarPayloadUnion::f64, std::endian::big>;
    using StatusCase = CaseBuiltin<ValueTag::StatusVal, &ScalarPayloadUnion::status, std::endian::little>;
}

// 1. 静态属性（tag、size、类型萃取）验证
TEST(CaseBuiltinTest, StaticProperties)
{
    static_assert(Int32Case::tag == ValueTag::Int32Val);
    static_assert(Int32Case::size == 4);
    static_assert(std::is_same_v<Int32Case::ScalarType, int32_t>);

    static_assert(DoubleCase::tag == ValueTag::DoubleVal);
    static_assert(DoubleCase::size == 8);
    static_assert(std::is_same_v<DoubleCase::ScalarType, double>);

    static_assert(StatusCase::tag == ValueTag::StatusVal);
    static_assert(StatusCase::size == 2);
    static_assert(std::is_same_v<StatusCase::ScalarType, DeviceStatus>);

    SUCCEED();
}
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    enum class ArrayBranchTag : uint8_t
    {
        RawPrices = 1,
        StdQuantities = 2
    };

    union ArrayPayloadUnion
    {
        uint32_t               raw_prices[3];       // C 风格定长数组：3 * 4 = 12 字节
        std::array<int16_t, 4> std_quantities;      // std::array 定长数组：4 * 2 = 8 字节
    };

    using RawPricesCase = CaseBuiltin<
        ArrayBranchTag::RawPrices,
        &ArrayPayloadUnion::raw_prices>;

    using StdQuantitiesCase = CaseBuiltin<
        ArrayBranchTag::StdQuantities,
        &ArrayPayloadUnion::std_quantities>;
}

// 1. 静态属性（tag、count、size、元素类型）检查
TEST(CaseArrayImplTest, StaticProperties)
{
    static_assert(RawPricesCase::tag == ArrayBranchTag::RawPrices);
    static_assert(RawPricesCase::count == 3);
    static_assert(RawPricesCase::size == 12);
    static_assert(std::is_same_v<RawPricesCase::ScalarType, uint32_t>);

    static_assert(StdQuantitiesCase::tag == ArrayBranchTag::StdQuantities);
    static_assert(StdQuantitiesCase::count == 4);
    static_assert(StdQuantitiesCase::size == 8);
    static_assert(std::is_same_v<StdQuantitiesCase::ScalarType, int16_t>);

    SUCCEED();
}

// 2. C 风格原生数组（T[N]）序列化、反序列化及 get_element<I> 测试
TEST(CaseArrayImplTest, CStyleArrayRoundTripAndGetElement)
{
    ArrayPayloadUnion src {};
    src.raw_prices[0] = 0x00000064u; // 100
    src.raw_prices[1] = 0x12345678u;
    src.raw_prices[2] = 0xABCDEF01u;

    std::array<std::byte, 12> buf {};

    // 序列化
    {
        std::span<std::byte> sp { buf };

        ASSERT_TRUE(RawPricesCase::serialize(src, sp));
        EXPECT_TRUE(sp.empty());
    }
    {
        std::span<const std::byte> sp { buf };
        // 零拷贝按索引随机读取单个元素
        EXPECT_EQ(RawPricesCase::get_element<0>(sp), 0x00000064u);
        EXPECT_EQ(RawPricesCase::get_element<1>(sp), 0x12345678u);
        EXPECT_EQ(RawPricesCase::get_element<2>(sp), 0xABCDEF01u);
    }
    // 反序列化
    {
        ArrayPayloadUnion dst {};
        std::span<const std::byte> sp { buf };
        ASSERT_TRUE(RawPricesCase::deserialize(sp, dst));
        EXPECT_TRUE(sp.empty());

        EXPECT_EQ(dst.raw_prices[0], 0x00000064u);
        EXPECT_EQ(dst.raw_prices[1], 0x12345678u);
        EXPECT_EQ(dst.raw_prices[2], 0xABCDEF01u);
    }
}

// 3. std::array<T, N> 序列化、反序列化及 get_element<I> 测试
TEST(CaseArrayImplTest, StdArrayRoundTripAndGetElement)
{
    ArrayPayloadUnion src {};
    src.std_quantities = { -10, 0, 256, -32000 };

    std::array<std::byte, 8> buf {};

    // 序列化
    {
        std::span<std::byte> sp { buf };
        ASSERT_TRUE(StdQuantitiesCase::serialize(src, sp));
        EXPECT_TRUE(sp.empty());
    }
    {
        std::span<const std::byte> sp { buf };
        // 按索引零拷贝读取
        EXPECT_EQ(StdQuantitiesCase::get_element<0>(sp), -10);
        EXPECT_EQ(StdQuantitiesCase::get_element<1>(sp), 0);
        EXPECT_EQ(StdQuantitiesCase::get_element<2>(sp), 256);
        EXPECT_EQ(StdQuantitiesCase::get_element<3>(sp), -32000);
    }
    // 反序列化
    {
        ArrayPayloadUnion dst {};
        std::span<const std::byte> sp { buf };
        ASSERT_TRUE(StdQuantitiesCase::deserialize(sp, dst));
        EXPECT_TRUE(sp.empty());

        EXPECT_EQ(dst.std_quantities, (std::array<int16_t, 4>{-10, 0, 256, -32000}));
    }
}

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
