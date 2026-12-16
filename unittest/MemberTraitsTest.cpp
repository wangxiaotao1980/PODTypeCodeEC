/***************************************************************************************************************************************************************
 * @file    MemberTraitsTest.cpp 2026-12-12 17:41:09
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"
#include "gmock/gmock.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
// 辅助概念：检测类型是否能成功实例化 MemberTraits
namespace
{
    template <typename T>
    concept HasMemberTraits = requires {
        typename MemberTraits<T>::class_type;
        typename MemberTraits<T>::member_type;
    };

    struct SamplePacket
    {
        uint8_t       version;
        const uint16_t magic;
        int64_t       timestamp;
        int           arr[4];

        void reset()
        {
        }
    };
}
// 1. 常规数据成员指针萃取测试
TEST(MemberTraitsTest, DataMemberPointers)
{
    using VersionTraits = MemberTraits<decltype(&SamplePacket::version)>;
    static_assert(std::is_same_v<VersionTraits::class_type, SamplePacket>);
    static_assert(std::is_same_v<VersionTraits::member_type, uint8_t>);

    using TimestampTraits = MemberTraits<decltype(&SamplePacket::timestamp)>;
    static_assert(std::is_same_v<TimestampTraits::class_type, SamplePacket>);
    static_assert(std::is_same_v<TimestampTraits::member_type, int64_t>);

    // 数组成员指针测试
    using ArrayTraits = MemberTraits<decltype(&SamplePacket::arr)>;
    static_assert(std::is_same_v<ArrayTraits::class_type, SamplePacket>);
    static_assert(std::is_same_v<ArrayTraits::member_type, int[4]>);

    SUCCEED();
}

// 2. const 成员与便捷别名（_t）测试（含带 const 修饰的成员指针变量）
TEST(MemberTraitsTest, ConstMembersAndAliases)
{
    // 成员本身是 const
    using MagicTraits = MemberTraits<decltype(&SamplePacket::magic)>;
    static_assert(std::is_same_v<MagicTraits::class_type, SamplePacket>);
    static_assert(std::is_same_v<MagicTraits::member_type, const uint16_t>);

    // 成员指针变量本身带有 const / 引用修饰
    constexpr auto ptr = &SamplePacket::timestamp;
    static_assert(std::is_same_v<member_class_t<decltype(ptr)>, SamplePacket>);
    static_assert(std::is_same_v<member_value_t<decltype(ptr)>, int64_t>);
}

// 3. 负向约束测试：非成员指针与成员函数指针均应被拦截
TEST(MemberTraitsTest, InvalidTypesRejected)
{
    static_assert(!HasMemberTraits<int>);
    static_assert(!HasMemberTraits<int*>);
    static_assert(!HasMemberTraits<SamplePacket>);
    static_assert(!HasMemberTraits<SamplePacket*>);

    // 成员函数指针应被 (!std::is_function_v<Member>) 排除
    static_assert(!HasMemberTraits<decltype(&SamplePacket::reset)>);

    SUCCEED();
}
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
