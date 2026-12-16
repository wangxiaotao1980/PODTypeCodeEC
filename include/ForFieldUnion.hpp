/***************************************************************************************************************************************************************
 * @file    ForFieldUnion.hpp 2022-07-24 14:59:27
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "PodCodeECBase.hpp"

#include <cstring>
#include <memory>
#include <functional>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 
/**
 * @brief Serialization descriptor for a single branch of a tagged union.
 *
 * Binds a compile-time discriminant tag @p Tag, a pointer-to-member @p UnionMemberPtr inside a C++ `union`,
 * and the wire layout @p Schema for that variant payload, allowing an outer variant field descriptor
 * (such as `FieldUnion`) to dispatch serialization and deserialization dynamically.
 *
 * @tparam Tag Compile-time discriminant tag value matching this branch (e.g., an enumerator or integral constant).
 * @tparam UnionMemberPtr Non-type template parameter specifying the pointer-to-member of the target `union`
 *                        variant (e.g., `&PayloadUnion::login_req`).
 * @tparam Schema Schema type describing the wire layout of the branch struct.
 * @see MemberTraits
 *
 * @note To ensure safe active-member switching in C++ unions, `ElementType` must be both trivially
 *       default-constructible and trivially destructible.
 */
template <auto Tag, auto UnionMemberPtr, typename Schema>
struct CaseStruct
{
    using UnionType   = MemberTraits<decltype(UnionMemberPtr)>::class_type;   ///< Owning C++ `union` type.
    using ElementType = MemberTraits<decltype(UnionMemberPtr)>::member_type;  ///< Variant payload struct type.
    /// @brief Compile-time discriminant tag value identifying this branch
    static constexpr auto        tag  = Tag;
    /// @brief Fixed wire size of this variant branch in bytes.
    static constexpr std::size_t size = Schema::size;

    static_assert(std::is_union_v<UnionType>, "CaseStruct: UnionMemberPtr must point to a union member");
    static_assert(std::is_trivially_default_constructible_v<ElementType> && std::is_trivially_destructible_v<ElementType>,
                  "UnionCase requires trivially default-constructible and destructible members"
                 );

    /**
     * @brief Deserializes this variant branch from `[p, end)` into `u.*UnionMemberPtr`.
     *
     * Explicitly starts the lifetime of `u.*UnionMemberPtr` via `std::construct_at` prior to decoding
     * so switching active union members complies strictly with the C++ object model (including `constexpr`
     * evaluation and strict lifetime sanitizers).
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Union Target union type (must match `UnionType`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] u Reference to the destination union receiving the decoded branch payload.
     * @return `true` if the buffer has sufficient bytes and deserialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Union> requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Union& u) noexcept(noexcept(Schema::template deserialize<Policy>(p, end, u.*UnionMemberPtr)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        // 活跃成员初始化提示（C++20 std::construct_at）：
        // 在反序列化 union 时，如果 u 之前激活的是另一个成员，
        // 严格意义上在 C++ 对象模型中写入 u.*UnionMemberPtr 前最好通过 std::construct_at(&(u.*UnionMemberPtr))
        // （或 u.*UnionMemberPtr = ElementType {}）显式激活该成员，这样在 constexpr 或开启严格生命周期分析（如 ASan / UBSan）下也 100 % 合规。
        // Explicitly activate the target union member under the C++20 object model before writing to it,
        // ensuring strict compliance when switching from a previously active member.
        std::construct_at(std::addressof(u.*UnionMemberPtr));
        return Schema::template deserialize<Policy>(p, end, u.*UnionMemberPtr);
    }

    /**
     * @brief Serializes the active union branch `u.*UnionMemberPtr` according to @p Schema into `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Union Source union type (must match `UnionType`).
     * @param[in] u Const reference to the source union holding the active branch payload.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity and serialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Union> requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    static bool serialize(const Union& u, std::byte*& p, const std::byte* end) noexcept(noexcept(Schema::template serialize<Policy>(u.*UnionMemberPtr, p, end)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        return Schema::template serialize<Policy>(u.*UnionMemberPtr, p, end);
    }

    /**
     * @brief Performs an in-place endianness conversion on this variant branch within `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current buffer cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient bytes and in-place conversion succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(noexcept(Schema::template convert_in_place<Policy>(p, end)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        return Schema::template convert_in_place<Policy>(p, end);
    }

};

/**
 * @brief Serialization descriptor for a built-in scalar branch of a tagged union.
 *
 * Binds a compile-time discriminant tag @p Tag, a scalar pointer-to-member @p UnionMemberPtr inside a C++
 * `union` (supporting integers, characters, enumerations, and IEEE 754 floating-point types), and a wire
 * byte order @p Endian, delegating to `BuiltinTypeCodec` for UB-free encoding and decoding.
 *
 * @tparam Tag Compile-time discriminant tag value matching this branch (e.g., an enumerator or integral constant).
 * @tparam UnionMemberPtr Non-type template parameter specifying the pointer-to-member of the target scalar
 *                        variant within the `union` (e.g., `&PayloadUnion::int_val`).
 * @tparam Endian Target/source byte order in the wire stream; defaults to network byte order (`std::endian::big`).
 * @see BuiltinTypeCodec, CaseStruct, MemberTraits
 *
 * @note To ensure safe active-member switching in C++ unions, `ElementType` must be both trivially
 *       default-constructible and trivially destructible.
 */
template <auto Tag, auto UnionMemberPtr, std::endian Endian = std::endian::big>
struct CaseBuiltin
{
    using UnionType   = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using ElementType = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    using Codec       = BuiltinTypeCodec<ElementType, Endian>;

    /// @brief Compile-time discriminant tag value identifying this branch.
    static constexpr auto tag = Tag;

    /// @brief Fixed wire size of this scalar variant branch in bytes.
    static constexpr std::size_t size = Codec::size;

    static_assert(std::is_union_v<UnionType>, "CaseBuiltin: UnionMemberPtr must point to a union member");
    static_assert(std::is_trivially_default_constructible_v<ElementType> &&
                  std::is_trivially_destructible_v<ElementType>,
                  "CaseBuiltin requires trivially default-constructible and destructible members"
                 );

    /**
     * @brief Deserializes this scalar variant branch from `[p, end)` into `u.*UnionMemberPtr`.
     *
     * Explicitly starts the lifetime of `u.*UnionMemberPtr` via `std::construct_at` prior to decoding
     * so switching active union members complies strictly with the C++20 object model.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Union Target union type (must match `UnionType`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] u Reference to the destination union receiving the decoded scalar value.
     * @return `true` if the buffer has sufficient bytes and deserialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    [[nodiscard]] static bool deserialize(const std::byte*& p, const std::byte* end, Union& u) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        std::construct_at(std::addressof(u.*UnionMemberPtr));
        return Codec::template deserialize<Policy>(p, end, u.*UnionMemberPtr);
    }

    /**
     * @brief Serializes the active scalar branch `u.*UnionMemberPtr` into `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Union Source union type (must match `UnionType`).
     * @param[in] u Const reference to the source union holding the active branch value.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity and serialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    [[nodiscard]] static bool serialize(const Union& u, std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        return Codec::template serialize<Policy>(u.*UnionMemberPtr, p, end);
    }

    /**
     * @brief Performs an in-place endianness conversion on this scalar branch within `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current buffer cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient bytes and in-place conversion succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        return Codec::template convert_in_place<Policy>(p, end);
    }
};

/**
 * @brief Serialization descriptor for a fixed-size array branch of a tagged union.
 *
 * Binds a compile-time discriminant tag @p Tag, a fixed-size array pointer-to-member @p UnionMemberPtr
 * inside a C++ `union` (supporting both `T[N]` and `std::array<T, N>`), and an element codec @p ElementCodec
 * (such as `BuiltinTypeCodec` or `StructTypeCodec`).
 *
 * @tparam Tag Compile-time discriminant tag value matching this branch.
 * @tparam UnionMemberPtr Non-type template parameter specifying the pointer-to-member of the fixed-size array
 *                        variant within the `union` (e.g., `&PayloadUnion::prices`).
 * @tparam ElementCodec Codec type for a single array element; must provide `size`, `deserialize`,
 *                      `serialize`, and `convert_in_place`.
 * @see MemberTraits, ArrayTraits, is_fixed_array_v, CaseStructArray, CaseBuiltinArray
 */
template <auto Tag, auto UnionMemberPtr, typename ElementCodec>
struct CaseArrayImpl
{
    using UnionType   = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using ArrayType   = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    using ElementType = ArrayTraits<ArrayType>::value_type;              // 获取数组元素类型
    using Codec       = ElementCodec;

    /// @brief Compile-time discriminant tag value identifying this branch.
    static constexpr auto        tag   = Tag;
    /// @brief Total number of elements in the fixed-size array.
    static constexpr std::size_t count = ArrayTraits<ArrayType>::count;
    /// @brief Total wire size of the entire fixed-size array branch in bytes.
    static constexpr std::size_t size  = count * Codec::size;

    static_assert(std::is_union_v<UnionType>, "CaseArrayImpl: UnionMemberPtr must point to a union member");
    static_assert(is_fixed_array_v<ArrayType>, "CaseArrayImpl requires a fixed array (T[N] or std::array<T, N>)");
    static_assert(std::is_trivially_default_constructible_v<ArrayType> &&
                  std::is_trivially_destructible_v<ArrayType>,
                  "CaseArrayImpl requires trivially default-constructible and destructible array members"
                 );

    /**
     * @brief Directly decodes and returns the element at compile-time index @p ElementIndex without advancing the pointer.
     *
     * @tparam ElementIndex Compile-time array element index (must satisfy `ElementIndex < count`).
     * @param[in] raw_ptr Read-only pointer to the start of the array in the wire buffer.
     * @return The decoded element at @p ElementIndex converted to host byte order.
     */
    template <std::size_t ElementIndex, WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static ElementType get_element(const std::byte* raw_ptr) noexcept(std::is_nothrow_default_constructible_v<ElementType> &&
        noexcept(Codec::template deserialize<UncheckedPolicy>(raw_ptr, raw_ptr + Codec::size, std::declval<ElementType&>())))
    {
        static_assert(ElementIndex < count, "array element index out of range");

        const std::byte* p   = raw_ptr + ElementIndex * Codec::size;
        const std::byte* end = p + Codec::size;
        ElementType      value {};
        Codec::template deserialize<Policy>(p, end, value);
        return value;
    }

    /**
     * @brief Deserializes the entire fixed-size array from `[p, end)` into `u.*UnionMemberPtr`.
     *
     * Explicitly starts the lifetime of `u.*UnionMemberPtr` via `std::construct_at` prior to decoding
     * so switching active union members complies strictly with the C++20 object model.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Union Target union type (must match `UnionType`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] u Reference to the destination union receiving the decoded array.
     * @return `true` if the buffer has sufficient bytes and all elements decode successfully; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Union> 
        requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Union& u) noexcept(
        noexcept(Codec::template deserialize<Policy>(p, end, std::declval<ElementType&>())))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        std::construct_at(std::addressof(u.*UnionMemberPtr));
        auto& arr = u.*UnionMemberPtr;

        for (std::size_t i = 0; i < count; ++i)
        {

            if constexpr (Policy::check_bounds == true)
            {
                if (!Codec::template deserialize<Policy>(p, end, arr[i])) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template deserialize<Policy>(p, end, arr[i]);
            }
        }

        return true;
    }

    /**
     * @brief Serializes the active fixed-size array branch `u.*UnionMemberPtr` into `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Union Source union type (must match `UnionType`).
     * @param[in] u Const reference to the source union holding the active array branch.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity and all elements serialize successfully; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Union> 
        requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    static bool serialize(const Union& u, std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::template serialize<Policy>(std::declval<const ElementType&>(), p, end)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        const auto& arr = u.*UnionMemberPtr;
        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds)
            {
                if (!Codec::template serialize<Policy>(arr[i], p, end)) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template serialize<Policy>(arr[i], p, end);
            }
        }
        return true;
    }

    /**
     * @brief Performs an in-place endianness conversion on the fixed-size array branch within `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current buffer cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient bytes and all elements convert successfully; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::template convert_in_place<Policy>(p, end)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds)
            {
                if (!Codec::template convert_in_place<Policy>(p, end)) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template convert_in_place<Policy>(p, end);
            }
        }
        return true;
    }
};

/**
 * @brief Convenience alias for a tagged union branch containing a fixed-size array of nested structs.
 *
 * Simplifies `CaseArrayImpl` instantiation by automatically deducing the element struct type
 * and wiring up `StructTypeCodec`.
 *
 * @tparam Tag Compile-time discriminant tag value matching this branch.
 * @tparam UnionMemberPtr Non-type template parameter specifying the pointer-to-member of the struct array
 *                        within the `union` (e.g., `&Payload::ticks`).
 * @tparam Schema Schema type describing the wire layout of a single element struct.
 * @see CaseArrayImpl, StructTypeCodec
 *
 * @code{.cpp}
 * union Payload {
 *     TickItem ticks[4];
 * };
 * using TicksCase = CaseStructArray<MsgType::Ticks, &Payload::ticks, TickItemSchema>;
 * @endcode
 */
template <auto Tag, auto UnionMemberPtr, typename Schema>
using CaseStructArray = CaseArrayImpl<Tag, UnionMemberPtr, StructTypeCodec<array_element_type_t<UnionMemberPtr>, Schema>>;
/**
 * @brief Convenience alias for a tagged union branch containing a fixed-size array of built-in scalars.
 *
 * Simplifies `CaseArrayImpl` instantiation by automatically deducing the scalar element type
 * (integers, enumerations, or IEEE 754 floats) and wiring up `BuiltinTypeCodec`.
 *
 * @tparam Tag Compile-time discriminant tag value matching this branch.
 * @tparam UnionMemberPtr Non-type template parameter specifying the pointer-to-member of the scalar array
 *                        within the `union` (e.g., `&Payload::ids`).
 * @tparam Endian Target/source byte order in the wire stream; defaults to network byte order (`std::endian::big`).
 * @see CaseArrayImpl, BuiltinTypeCodec
 *
 * @code{.cpp}
 * union Payload {
 *     std::array<uint32_t, 8> ids;
 * };
 * using IdsCase = CaseBuiltinArray<MsgType::Ids, &Payload::ids, std::endian::big>;
 * @endcode
 */
template <auto Tag, auto UnionMemberPtr, std::endian Endian = std::endian::big>
using CaseBuiltinArray = CaseArrayImpl<Tag, UnionMemberPtr, BuiltinTypeCodec<array_element_type_t<UnionMemberPtr>, Endian>>;

/**
 * @brief Fixed-slot tagged union field serialization descriptor.
 *
 * Designed for binary wire protocols where variant payloads occupy a fixed slot equal to the
 * largest branch size (`size = max(Cases::size...)`):
 * - **Serialization (`serialize`)**: Evaluates `Selector(msg)` to obtain the active discriminant tag,
 *   matches and encodes the corresponding branch descriptor, zero-fills (`0x00`) any remaining trailing
 *   bytes up to `size`, and advances the cursor by `size` bytes.
 * - **Deserialization (`deserialize`)**: Evaluates `Selector(msg)` (whose discriminant field must have
 *   been deserialized earlier in the schema) to decode the matching branch, then advances the cursor
 *   to `p + size` (skipping any trailing padding bytes for shorter variants).
 * - **In-place conversion (`convert_in_place`)**: Because the active discriminant tag is unavailable without
 *   the enclosing message context, simply verifies bounds and advances the cursor by `size` bytes.
 *
 * @tparam UnionPtr Non-type template parameter specifying the pointer-to-member of the `union` field
 *                  within the enclosing struct (e.g., `&Packet::payload`).
 * @tparam Selector Callable used to extract the discriminant tag from `const Msg&` (supports captureless
 *                  lambdas, free functions, member function pointers, and data member pointers).
 * @tparam Cases Parameter pack of branch descriptors (`CaseStruct`, `CaseBuiltin`, `CaseArrayImpl`, etc.).
 * @see CaseStruct, CaseBuiltin, CaseArrayImpl, MemberTraits
 */
template <auto UnionPtr, auto Selector, typename... Cases>
struct FieldUnion
{
    using ClassType = MemberTraits<decltype(UnionPtr)>::class_type;
    using UnionType = MemberTraits<decltype(UnionPtr)>::member_type;

    /// @brief Fixed wire slot size in bytes, equal to the maximum size across all @p Cases.
    static constexpr std::size_t size = []
    {
        std::size_t result = 0;
        ((result           = result < Cases::size ? Cases::size : result), ...);
        return result;
    }();

    static_assert(std::is_union_v<UnionType>, "FieldUnion needs a union member");
    static_assert(sizeof...(Cases) > 0, "FieldUnion needs at least one case");
    static_assert((std::same_as<typename Cases::UnionType, UnionType> && ...), "All Cases in FieldUnion must target the same union type");

    /**
     * @brief Reads the raw fixed-slot bytes of the union from a raw memory address without advancing the pointer.
     *
     * Because the enclosing message's discriminant tag is unavailable here, the active variant cannot
     * be determined, so the raw bytes are returned as a `std::array<std::byte, size>`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the union slot.
     * @return A `std::array<std::byte, size>` copy of the raw slot bytes.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static std::array<std::byte, size> get(const std::byte* raw_ptr) noexcept
    {
        std::array<std::byte, size> bytes {};
        std::memcpy(bytes.data(), raw_ptr, size);
        return bytes;
    }

    /**
     * @brief Dispatches on `Selector(msg)` to deserialize the matching branch from `[p, end)` into `msg.*UnionPtr`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Enclosing message struct type (must match `ClassType`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] msg Reference to the destination message struct (its discriminant field must already be decoded).
     * @return `true` if the buffer has sufficient bytes, a matching tag is found, and branch deserialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg> 
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg)
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }


        const auto       tag       = std::invoke(Selector, msg);
        const std::byte* field_end = p + size;
        const std::byte* branch_p  = p;
        bool             found     = false;
        bool             success   = false;
        ([&]
         {
             if (found || tag != Cases::tag)
             {
                 return;
             }
             found = true;
             success = Cases::template deserialize<Policy>(branch_p, field_end, msg.*UnionPtr);
         }(), ...);

        if constexpr (Policy::check_bounds == true)
        {
            if (!found || !success) [[unlikely]]
            {
                return false;
            }
        }

        p = field_end; /// Consume the entire fixed slot, skipping trailing padding of shorter variants.
        return true;
    }

    /**
     * @brief Dispatches on `Selector(msg)` to serialize the active branch into `[p, end)` and zero-fills remaining slot bytes.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Enclosing message struct type (must match `ClassType`).
     * @param[in] msg Const reference to the source message struct.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity, a matching tag is found, and branch serialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg> 
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end)
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        const auto       tag = std::invoke(Selector, msg);
        std::byte* const field_end = p + size;
        std::byte* branch_p = p;
        bool             found = false;
        bool             success = false;

        ([&]
         {
             if (found || tag != Cases::tag)
             {
                 return;
             }
             found = true;
             success = Cases::template serialize<Policy>(msg.*UnionPtr, branch_p, field_end);
         }(), ...);

        if constexpr (Policy::check_bounds == true)
        {
            if (!found || !success) [[unlikely]]
            {
                return false;
            }
        }

        std::memset(branch_p, 0, static_cast<std::size_t>(field_end - branch_p));
        p = field_end;
        return true;
    }

    /**
     * @brief Advances past the union slot during in-place conversion.
     *
     * Because the active discriminant tag is unknown without the enclosing message context,
     * this only checks buffer bounds and advances @p p by `size` bytes.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current buffer cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer contains at least `size` bytes (or bounds checking is disabled); `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end)
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        p += size;
        return true;
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
