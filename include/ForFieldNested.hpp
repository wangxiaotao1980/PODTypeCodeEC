/***************************************************************************************************************************************************************
 * @file    ForFieldNested.hpp 2026-11-24 14:45:38
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include <optional>
#include "PodCodeECBase.hpp"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
/**
 * @brief Nested struct field serialization descriptor using compile-time pointer-to-member reflection.
 *
 * Binds a sub-struct data member pointer @p MemberPtr of an enclosing struct to its corresponding
 * wire schema @p SubSchema, enabling arbitrary levels of nested struct serialization, deserialization,
 * and in-place byte-order conversion.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the sub-struct field
 *                   within the enclosing struct (e.g., `&OrderPacket::header`).
 * @tparam SubSchema Schema type describing the wire layout of the nested sub-struct.
 * @see MemberTraits, StructTypeCodec
 *
 * @note Nested sub-structs must be fixed-size; if `SubSchema::has_variable_array` evaluates to `true`,
 *       compilation is rejected via `static_assert`.
 */
template <auto MemberPtr, typename SubSchema>
struct FieldNested
{
    using ClassType                   = MemberTraits<decltype(MemberPtr)>::class_type; ///< Enclosing struct or class type.
    using NestedType                  = MemberTraits<decltype(MemberPtr)>::member_type;///< Nested sub-struct member type.

    /// @brief Total fixed wire size of the nested sub-struct in bytes.
    static constexpr std::size_t size = SubSchema::size;

    static_assert([]
                  {
                      if constexpr (requires { SubSchema::has_variable_array; })
                      {
                          return !SubSchema::has_variable_array;
                      }
                      else
                      {
                          return true;
                      }
                  }(), "FieldNested: a variable-length nested schema cannot determine its boundary"
                 );

    /**
     * @brief Directly deserializes and returns the complete sub-struct from a raw buffer address without advancing the pointer.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the sub-struct (caller must ensure at least
     *                    `size` readable bytes are available).
     * @return The decoded sub-struct object in host byte order.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static NestedType get(const std::byte* raw_ptr) noexcept(std::is_nothrow_default_constructible_v<NestedType> &&
        noexcept(SubSchema::template deserialize<Policy>(raw_ptr, raw_ptr + size, std::declval<NestedType&>())))
    {
        NestedType  result {};
        const std::byte* p   = raw_ptr;
        const std::byte* end = p + size;
        SubSchema::template deserialize<Policy>(p, end, result);
        return result;
    }

    /**
     * @brief Deserializes the nested sub-struct from `[p, end)` and stores it in `msg.*MemberPtr`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Enclosing message struct type (must match `ClassType`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] msg Reference to the destination enclosing struct receiving the decoded sub-struct.
     * @return `true` if the buffer has sufficient bytes and sub-schema deserialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept(
        noexcept(SubSchema::template deserialize<Policy>(p, end, msg.*MemberPtr)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        return SubSchema::template deserialize<Policy>(p, end, msg.*MemberPtr);
    }

    /**
     * @brief Serializes `msg.*MemberPtr` according to @p SubSchema into `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Enclosing message struct type (must match `ClassType`).
     * @param[in] msg Const reference to the source enclosing struct to serialize.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity and sub-schema serialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept(
        noexcept(SubSchema::serialize(msg.*MemberPtr, p, end)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        return SubSchema::template serialize<Policy>(msg.*MemberPtr, p, end);
    }

    /**
     * @brief Performs an in-place endianness conversion on the nested sub-struct within `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Cursor pointing to the start of the sub-struct in the buffer; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient bytes and sub-schema conversion succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(
        noexcept(SubSchema::convert_in_place(p, end)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        return SubSchema::template convert_in_place<Policy>(p, end);
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
