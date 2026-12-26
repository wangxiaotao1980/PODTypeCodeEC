/***************************************************************************************************************************************************************
 * @file    ForFieldUnionType.hpp 2026-12-18 20:09:10
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "CodeECBasic.hpp"

#include <optional>
#include <span>
#include <cstring>
#include <functional>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <auto Tag, auto UnionMemberPtr, std::endian Endian = std::endian::big>
    requires MemberObjectPointer<UnionMemberPtr>
struct CaseBuiltin
{
    using ClassType  = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    using ScalarType = MemberType;
    using Codec      = BuiltinTypeCodec<ScalarType, Endian>;

    static constexpr FieldKind   field_kind = FieldKind::Scalar;
    static constexpr std::size_t size       = sizeof(ScalarType);
    static constexpr auto        tag        = Tag;

    static_assert(std::is_union_v<ClassType>, "CaseBuiltin: UnionMemberPtr must point to a union member");
    static_assert(std::is_trivially_default_constructible_v<ScalarType> && std::is_trivially_destructible_v<ScalarType>,
                  "CaseBuiltin requires trivially default-constructible and destructible members"
                 );

    template <WirePolicy Policy = CheckedPolicy, typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, ClassType>
    static inline bool deserialize(std::span<const std::byte>& sp, Union& u) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}
        std::construct_at(std::addressof(u.*UnionMemberPtr));
        return Codec::template deserialize<Policy>(sp, u.*UnionMemberPtr);
    }

    template <WirePolicy Policy = CheckedPolicy, typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, ClassType>
    static inline bool serialize(const Union& u, std::span<std::byte>& sp) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}
        return Codec::template serialize<Policy>(u.*UnionMemberPtr, sp);
    }
};

template <auto Tag, auto UnionMemberPtr, std::endian Endian>
    requires MemberObjectPointer<UnionMemberPtr> && WireArray<typename MemberTraits<decltype(UnionMemberPtr)>::member_type>
struct CaseBuiltin<Tag, UnionMemberPtr, Endian>
{
    using ClassType  = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    using ScalarType = ArrayTraits<MemberType>::value_type;
    using Codec      = BuiltinTypeCodec<ScalarType, Endian>;

    static constexpr FieldKind   field_kind = FieldKind::FixedArray;
    static constexpr auto        tag        = Tag;
    static constexpr std::size_t count      = ArrayTraits<MemberType>::count;
    static constexpr std::size_t size       = count * sizeof(ScalarType);

    static_assert(std::is_union_v<ClassType>, "CaseBuiltin: UnionMemberPtr must point to a union member");
    static_assert(std::is_trivially_default_constructible_v<ScalarType> && std::is_trivially_destructible_v<ScalarType>,
                  "CaseBuiltin requires trivially default-constructible and destructible array members"
                 );

    template <std::size_t ElementIndex>
    static inline ScalarType get_element(std::span<const std::byte> sp) noexcept
    {
        static_assert(ElementIndex < count, "array element index out of range");

        sp = sp.subspan(ElementIndex * Codec::size);
        ScalarType      value {};
        Codec::template deserialize<UncheckedPolicy>(sp, value);
        return value;
    }


    template <std::size_t ElementIndex>
    static inline std::optional<ScalarType> try_get_element(std::span<const std::byte> sp) noexcept
    {
        static_assert(ElementIndex < count, "array element index out of range");
        if (!wire_check_bounds<CheckedPolicy>(sp, (ElementIndex + 1) * Codec::size)) [[unlikely]]
        {
            return std::nullopt;
        }

        sp = sp.subspan(ElementIndex * Codec::size);
        ScalarType      value {};
        if (!Codec::template deserialize<CheckedPolicy>(sp, value))[[unlikely]]
        {
            return std::nullopt;
        }
        return value;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Union> requires std::same_as<std::remove_cvref_t<Union>, ClassType>
    static inline bool deserialize(std::span<const std::byte>& sp, Union& u) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}

        std::construct_at(std::addressof(u.*UnionMemberPtr));
        auto& arr = u.*UnionMemberPtr;

        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (!Codec::template deserialize<Policy>(sp, arr[i])) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template deserialize<Policy>(sp, arr[i]);
            }
        }
        return true;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Union> requires std::same_as<std::remove_cvref_t<Union>, ClassType>
    static inline bool serialize(const Union& u, std::span<std::byte>& sp) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}

        const auto& arr = u.*UnionMemberPtr;
        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds)
            {
                if (!Codec::template serialize<Policy>(arr[i], sp)) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template serialize<Policy>(arr[i], sp);
            }
        }
        return true;
    }
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <auto Tag, auto UnionMemberPtr, typename ElementSchema>
    requires MemberObjectPointer<UnionMemberPtr>
struct CaseStruct
{
    using ClassType  = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    using ScalarType = ArrayTraits<MemberType>::value_type;

    static constexpr FieldKind   field_kind = FieldKind::Scalar;
    static constexpr std::size_t size       = ElementSchema::size;
    static constexpr auto        tag        = Tag;

    template <WirePolicy Policy = CheckedPolicy, typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, ClassType>
    static bool deserialize(std::span<const std::byte>& sp, Union& u) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}
        std::construct_at(std::addressof(u.*UnionMemberPtr));
        return ElementSchema::template deserialize<Policy>(sp, u.*UnionMemberPtr);
    }

    template <WirePolicy Policy = CheckedPolicy, typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, ClassType>
    [[nodiscard]] static bool serialize(const Union& u, std::span<std::byte>& sp) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}
        return ElementSchema::template serialize<Policy>(u.*UnionMemberPtr, sp);
    }
};

template <auto Tag, auto UnionMemberPtr, typename ElementSchema>
    requires MemberObjectPointer<UnionMemberPtr> && WireArray<typename MemberTraits<decltype(UnionMemberPtr)>::member_type>
struct CaseStruct<Tag, UnionMemberPtr, ElementSchema>
{
    using ClassType  = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    using ScalarType = ArrayTraits<MemberType>::value_type;

    static constexpr FieldKind   field_kind = FieldKind::FixedArray;
    static constexpr auto        tag        = Tag;
    static constexpr std::size_t count      = ArrayTraits<MemberType>::count;
    static constexpr std::size_t size       = count * ElementSchema::size;


    template <std::size_t ElementIndex>
    static inline ScalarType get_element(std::span<const std::byte> sp) noexcept
    {
        static_assert(ElementIndex < count, "array element index out of range");
        sp = sp.subspan(ElementIndex * ElementSchema::size);
        ScalarType      value {};
        ElementSchema::template deserialize<UncheckedPolicy>(sp, value);
        return value;
    }

    template <std::size_t ElementIndex>
    static inline std::optional<ScalarType> try_get_element(std::span<const std::byte> sp) noexcept
    {
        static_assert(ElementIndex < count, "array element index out of range");

        if (!wire_check_bounds<CheckedPolicy>(sp, (ElementIndex + 1) * ElementSchema::size)) [[unlikely]]
        {
            return std::nullopt;
        }
        sp = sp.subspan(ElementIndex * ElementSchema::size);
        ScalarType      value {};
        if (!ElementSchema::template deserialize<CheckedPolicy>(sp, value)) [[unlikely]]
        {
            return std::nullopt;
        }
        return value;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, ClassType>
    static bool deserialize(std::span<const std::byte>& sp, Union& u) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}

        std::construct_at(std::addressof(u.*UnionMemberPtr));
        auto& arr = u.*UnionMemberPtr;

        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (!ElementSchema::template deserialize<Policy>(sp, arr[i])) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                ElementSchema::template deserialize<Policy>(sp, arr[i]);
            }
        }
        return true;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, ClassType>
    static bool serialize(const Union& u, std::span<std::byte>& sp) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}

        const auto& arr = u.*UnionMemberPtr;
        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds)
            {
                if (!ElementSchema::template serialize<Policy>(arr[i], sp)) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                ElementSchema::template serialize<Policy>(arr[i], sp);
            }
        }
        return true;
    }
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <auto UnionPtr, auto Selector, typename... Cases>
struct FieldUnion
{
    using ClassType = MemberTraits<decltype(UnionPtr)>::class_type;
    using UnionType = MemberTraits<decltype(UnionPtr)>::member_type;

    static constexpr FieldKind   field_kind = FieldKind::Union;
    static constexpr std::size_t size       = []
    {
        std::size_t result = 0;
        ((result           = result < Cases::size ? Cases::size : result), ...);
        return result;
    }();

    static std::array<std::byte, size> get(std::span<const std::byte> sp) noexcept
    {
        std::array<std::byte, size> bytes {};
        std::memcpy(bytes.data(), sp.data(), size);
        return bytes;
    }

    static std::optional<std::array<std::byte, size>> try_get(std::span<const std::byte> sp) noexcept
    {
        if (!wire_check_bounds<CheckedPolicy>(sp, size)) [[unlikely]]
        {
            return std::nullopt;
        }
        std::array<std::byte, size> bytes {};
        std::memcpy(bytes.data(), sp.data(), size);
        return bytes;
    }

    static inline std::span<const std::byte> view(std::span<const std::byte> sp) noexcept
    {
        return sp.first(size);
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(std::span<const std::byte>& sp, Msg& msg) noexcept(noexcept(std::invoke(Selector, msg)))
    {
        // 这个判断不能省略，因为union的deserialize消耗的内存可能少于size，Cases::template deserialize<Policy>导致成立，
        // 而到sp = sp.subspan(size); 不成立
        if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        {
            return false;
        }

        std::span<const std::byte> tsp { sp };
        const auto       tag       = std::invoke(Selector, msg);
        bool             found     = false;
        bool             success   = false;
        ([&]
        {
            if (found || tag != Cases::tag)
            {
                return;
            }
            found   = true;
            success = Cases::template deserialize<Policy>(tsp, msg.*UnionPtr);
        }(), ...);

        if constexpr (Policy::check_bounds == true)
        {
            if (!found || !success) [[unlikely]]
            {
                return false;
            }
        }
        sp = sp.subspan(size);
        return true;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::span<std::byte>& sp) noexcept(noexcept(std::invoke(Selector, msg)))
    {
        // 这个判断不能省略，因为union的serialize消耗的内存可能少于size，Cases::template serialize<Policy>导致成立，
        // 而到sp = sp.subspan(size)崩溃
        if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        {
            return false;
        }

        const auto       tag       = std::invoke(Selector, msg);
        std::span<std::byte> tsp { sp };
        bool             found     = false;
        bool             success   = false;

        ([&]
        {
            if (found || tag != Cases::tag)
            {
                return;
            }
            found   = true;
            success = Cases::template serialize<Policy>(msg.*UnionPtr, tsp);
        }(), ...);

        if constexpr (Policy::check_bounds == true)
        {
            if (!found || !success) [[unlikely]]
            {
                return false;
            }
        }

        std::memset(tsp.data(), 0, size - (sp.size_bytes() - tsp.size_bytes()));
        sp = sp.subspan(size);
        return true;
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
