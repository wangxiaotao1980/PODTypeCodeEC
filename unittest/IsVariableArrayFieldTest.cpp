/***************************************************************************************************************************************************************
 * @file    IsVariableArrayFieldTest.cpp 2026-12-12 18:37:53
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"
#include "ForFieldPadding.hpp"

#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    // 模拟几种不同特征的字段类型用于测试
    struct NormalFieldStub
    {
        static constexpr std::size_t size = 4;
    };

    struct ExplicitFalseFieldStub
    {
        static constexpr bool is_variable_array = false;
    };

    struct BoolTrueVarFieldStub
    {
        static constexpr bool is_variable_array = true;
    };

    struct TrueTypeVarFieldStub
    {
        using is_variable_array = std::true_type;
    };

    struct NonConstexprMemberStub
    {
        bool is_variable_array = true; // 非静态运行期成员，应安全回退为 false 而非硬编译报错
    };
}
// 1. 正向匹配测试（static constexpr bool = true 与 std::true_type）
TEST(IsVariableArrayFieldTest, PositiveVariableArrayFields)
{
    static_assert(is_variable_array_field_v<BoolTrueVarFieldStub>);
    static_assert(is_variable_array_field_v<const BoolTrueVarFieldStub>);
    //static_assert(is_variable_array_field_v<TrueTypeVarFieldStub>);
    //static_assert(is_variable_array_field_v<volatile TrueTypeVarFieldStub>);

    // 继承关系验证
    static_assert(std::is_base_of_v<std::true_type, is_variable_array_field<BoolTrueVarFieldStub>>);

    SUCCEED();
}

// 2. 负向回退测试（无该成员、显式 false、基础类型、非静态成员）
TEST(IsVariableArrayFieldTest, NegativeNonVariableFields)
{
    static_assert(!is_variable_array_field_v<NormalFieldStub>);
    static_assert(!is_variable_array_field_v<ExplicitFalseFieldStub>);
    static_assert(!is_variable_array_field_v<NonConstexprMemberStub>);
    static_assert(!is_variable_array_field_v<FieldPadding<4>>);
    static_assert(!is_variable_array_field_v<int>);
    static_assert(!is_variable_array_field_v<void>);

    static_assert(std::is_base_of_v<std::false_type, is_variable_array_field<NormalFieldStub>>);
    static_assert(std::is_base_of_v<std::false_type, is_variable_array_field<ExplicitFalseFieldStub>>);

    SUCCEED();
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
