/***************************************************************************************************************************************************************
 * @file    ForFixedArrayField.hpp 2026-11-24 14:32:19
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "PodCodeECBase.hpp"

#include <array>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Fixed-size array field serialization descriptor using compile-time pointer-to-member reflection.
 *
 * Binds a fixed-size array data member pointer @p MemberPtr (supporting both C-style `T[N]` and
 * `std::array<T, N>`) to an element codec @p ElementCodec, providing full-array decoding (`get`),
 * compile-time indexed single-element zero-copy reads (`get_element`), stream serialization/deserialization,
 * and in-place byte-order conversion.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the fixed-size array
 *                   field within the target struct (e.g., `&Packet::samples`).
 * @tparam ElementCodec Codec type for a single array element (such as `BuiltinTypeCodec` or `StructTypeCodec`).
 * @see MemberTraits, ArrayTraits, is_fixed_array_v, FixedArrayFieldForStruct, FixedArrayFieldForBuiltin
 */
template <auto MemberPtr, typename ElementCodec>
struct FixedArrayFieldImpl
{
    using ClassType   = MemberTraits<decltype(MemberPtr)>::class_type;
    using ArrayType   = MemberTraits<decltype(MemberPtr)>::member_type;
    using ElementType = ArrayTraits<ArrayType>::value_type;
    using Codec       = ElementCodec;

    /// @brief Total number of elements in the fixed-size array.
    static constexpr std::size_t count = ArrayTraits<ArrayType>::count;
    /// @brief Total wire size of the entire fixed-size array in bytes.
    static constexpr std::size_t size  = count * Codec::size;

    static_assert(is_fixed_array_v<ArrayType>, "FixedArrayField requires a fixed array"); // 检查是否为 std::array 或原始数组

    /**
     * @brief Directly decodes the entire fixed-size array from a raw memory address into a `std::array` without advancing the pointer.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the array (caller must ensure at least
     *                    `size` readable bytes are available).
     * @return A `std::array<ElementType, count>` copy of the decoded elements in host byte order.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static std::array<ElementType, count> get(const std::byte* raw_ptr) noexcept(
        std::is_nothrow_default_constructible_v<ElementType> &&
        noexcept(Codec::template deserialize<Policy>(raw_ptr, raw_ptr + size, std::declval<ElementType&>())))
    {
        std::array<ElementType, count> result {};
        const std::byte*               p   = raw_ptr;
        const std::byte*               end = p + size;
        for (auto& element : result)
        {
            (void)Codec::template deserialize<Policy>(p, end, element);
        }
        return result;
    }

    /**
     * @brief Directly decodes and returns the element at compile-time index @p ElementIndex without advancing the pointer.
     *
     * @tparam ElementIndex Compile-time array element index (must satisfy `ElementIndex < count`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the array.
     * @return The decoded element at @p ElementIndex in host byte order.
     */
    template <std::size_t ElementIndex, WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static ElementType get_element(const std::byte* raw_ptr) noexcept(
        std::is_nothrow_default_constructible_v<ElementType> &&
        noexcept(Codec::template deserialize<UncheckedPolicy>(raw_ptr, raw_ptr + Codec::size, std::declval<ElementType&>())))
    {
        static_assert(ElementIndex < count, "array element index out of range");

        const std::byte* p   = raw_ptr + ElementIndex * Codec::size;
        const std::byte* end = p + Codec::size;
        ElementType      value {};
        (void)Codec::template deserialize<Policy>(p, end, value);
        return value;
    }

    /**
     * @brief Deserializes the entire fixed-size array from `[p, end)` into `msg.*MemberPtr`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] msg Reference to the destination struct receiving the decoded array.
     * @return `true` if the buffer has sufficient bytes and all elements decode successfully; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) 
         noexcept(noexcept(Codec::template deserialize<Policy>(p, end, std::declval<ElementType&>())))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        auto& array = msg.*MemberPtr;
        for (auto& element : array)
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (!Codec::template deserialize<Policy>(p, end, element)) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template deserialize<Policy>(p, end, element);
            }
        }
        return true;
    }

    /**
     * @brief Serializes the fixed-size array `msg.*MemberPtr` into `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Message struct type (must be `ClassType` or derived from `ClassType`).
     * @param[in] msg Const reference to the source struct to serialize.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity and all elements serialize successfully; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::template serialize<Policy>(std::declval<const ElementType&>(), p, end)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        const auto& array = msg.*MemberPtr;
        for (const auto& element : array)
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (!Codec::template serialize<Policy>(element, p, end)) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template serialize<Policy>(element, p, end);
            }
        }
        return true;
    }

    /**
     * @brief Performs an in-place endianness conversion on all elements of the fixed-size array within `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Cursor pointing to the start of the array in the buffer; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient bytes and all elements convert successfully; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(noexcept(Codec::template convert_in_place<Policy>(p, end)))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds == true)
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
 * @brief Convenience alias for a fixed-size array field of nested structs.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the struct array.
 * @tparam ElementSchema Schema type describing the wire layout of a single element struct.
 * @see FixedArrayFieldImpl, StructTypeCodec
 */
template <auto MemberPtr, typename ElementSchema>
using FixedArrayFieldForStruct = FixedArrayFieldImpl<MemberPtr, StructTypeCodec<array_element_type_t<MemberPtr>, ElementSchema>>;

/**
 * @brief Convenience alias for a fixed-size array field of built-in scalars (integers, enumerations, or floats).
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the scalar array.
 * @tparam Endian Target/source byte order in the wire stream; defaults to network byte order (`std::endian::big`).
 * @see FixedArrayFieldImpl, BuiltinTypeCodec
 */
template <auto MemberPtr, std::endian Endian = std::endian::big>
using FixedArrayFieldForBuiltin = FixedArrayFieldImpl<MemberPtr, BuiltinTypeCodec<array_element_type_t<MemberPtr>, Endian>>;

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
