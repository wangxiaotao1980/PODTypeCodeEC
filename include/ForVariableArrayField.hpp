/***************************************************************************************************************************************************************
 * @file    ForVariableArrayField.hpp 2026-11-24 14:38:38
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "PodCodeECBase.hpp"

#include <concepts>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>
#include <functional>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Variable-length flexible array field serialization descriptor (based on a trailing `T[]` / `T[0]` member).
 *
 * Designed for trailing variable-length arrays at the end of wire messages whose element count is
 * dynamically determined by a preceding length field extracted via @p CountGetter:
 * - `size` is fixed at `0` (excluded from the static header size; actual payload size is computed via `serialized_size(msg)`).
 * - `is_variable_array = true` allows enclosing schemas to enforce layout rules (preventing embedding inside fixed-size sub-structs).
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the trailing `T[]` or `T[0]` array.
 * @tparam CountGetter Callable extracting the unsigned element count from `const Msg&` (supports lambdas, free functions,
 *                     member function pointers, and data member pointers).
 * @tparam ElementCodec Codec type for a single array element (such as `BuiltinTypeCodec` or `StructTypeCodec`).
 * @see MemberTraits, is_variable_array_field_v, VariableArrayFieldForStruct, VariableArrayFieldForBuiltin
 *
 * @warning Before calling `deserialize`, the caller **must** ensure @p msg has been allocated with at least
 *          `sizeof(Msg) + element_count(msg) * sizeof(ElementType)` bytes of contiguous backing storage.
 */
template <auto MemberPtr, auto CountGetter, typename ElementCodec>
struct VariableArrayFieldImpl
{
    using ClassType   = MemberTraits<decltype(MemberPtr)>::class_type;
    using MemberArray = MemberTraits<decltype(MemberPtr)>::member_type;
    using ElementType = std::remove_extent_t<MemberArray>;
    using ArrayType   = std::vector<ElementType>;
    using Codec       = ElementCodec;

    /// @brief Static wire size contribution in bytes (always `0`; see `serialized_size` for dynamic byte count).
    static constexpr std::size_t size = 0;

    /// @brief Compile-time marker identifying this descriptor as a variable-length array field.
    static constexpr bool is_variable_array = true;

    /// @brief Deduces the unsigned integer count type returned by @p CountGetter for message type @p Msg.
    template <typename Msg>
    using value_type = std::remove_cvref_t<decltype(std::invoke(CountGetter, std::declval<const Msg&>()))>;

    static_assert(std::is_array_v<MemberArray>&& std::extent_v<MemberArray> == 0,
                  "VariableArrayField requires a trailing T[] or T[0] member");
    static_assert(!std::is_const_v<ElementType>, "VariableArrayField requires writable elements");
    static_assert(Codec::size > 0, "VariableArrayField: zero-sized elements are invalid");

    /**
     * @brief Extracts the runtime element count of the variable-length array from @p msg.
     *
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in] msg Const reference to the message instance.
     * @return Number of elements in the array.
     */
    template <typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    [[nodiscard]] static std::size_t element_count(const Msg& msg) noexcept
    {
        using T = value_type<Msg>;
        static_assert(std::unsigned_integral<T>, "CountGetter must return an unsigned integral count");
        const T n = std::invoke(CountGetter, msg);
        return static_cast<std::size_t>(n);
    }

    /**
     * @brief Computes the dynamic wire size in bytes occupied by this variable-length array field.
     *
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in] msg Const reference to the message instance.
     * @return Total serialized byte count (`element_count(msg) * Codec::size`).
     */
    template <typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    [[nodiscard]] static std::size_t serialized_size(const Msg& msg) noexcept
    {
        return element_count(msg) * Codec::size;
    }

    /**
     * @brief Decodes all elements from a byte span @p raw into an owning `std::vector<ElementType>`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw Byte span covering only this variable-length array payload (byte length must be a multiple of `Codec::size`).
     * @return A `std::vector<ElementType>` containing the decoded elements in host byte order.
     * @throws std::out_of_range If `Policy::check_bounds` is `true` and @p raw size is not a multiple of `Codec::size`
     *                           or element deserialization fails.
     */
    template<WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static ArrayType get(const std::span<const std::byte> raw)
    {

        if constexpr (Policy::check_bounds == true)
        {
            if (raw.size() % Codec::size != 0) [[unlikely]]
            {
                throw std::out_of_range("VariableArrayField's length is not a multiple of element size.");
            }
        }

        const std::size_t count = raw.size() / Codec::size;
        ArrayType         result;
        result.reserve(count);

        const std::byte* p = raw.data();
        const std::byte* end = raw.data() + raw.size();
        for (std::size_t i = 0; i < count; ++i)
        {
            ElementType value {};
            if constexpr (Policy::check_bounds == true)
            {
                if (!Codec::template deserialize<Policy>(p, end, value)) [[unlikely]]
                {
                    throw std::out_of_range("VariableArrayField deserialize error.");
                }
            }
            else
            {
                Codec::template deserialize<Policy>(p, end, value);
            }

            result.push_back(std::move(value));
        }
        return result;
    }

    /**
     * @brief Directly decodes and returns the element at compile-time index @p ElementIndex from @p raw.
     *
     * @tparam ElementIndex Compile-time array element index.
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw Byte span covering this variable-length array payload.
     * @return The decoded element at @p ElementIndex in host byte order.
     * @throws std::out_of_range If `Policy::check_bounds` is `true` and @p raw is misaligned, @p ElementIndex is out of bounds,
     *                           or element deserialization fails.
     */
    template <std::size_t ElementIndex, WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static ElementType get_element(std::span<const std::byte> raw)
    {
        if constexpr (Policy::check_bounds == true)
        {
            if (raw.size() % Codec::size != 0 || ElementIndex >= raw.size() / Codec::size) [[unlikely]]
            {
                throw std::out_of_range("VariableArrayField element index out of range.");
            }
        }

        const std::byte* p = raw.data() + ElementIndex * Codec::size;
        const std::byte* end = p + Codec::size;
        ElementType      result {};
        if constexpr (Policy::check_bounds == true)
        {
            if (!Codec::template deserialize<Policy>(p, end, result) || p != end) [[unlikely]]
            {
                throw std::out_of_range("VariableArrayField deserialize element error.");
            }
        }
        else
        {
            Codec::template deserialize<Policy>(p, end, result);
        }
        return result;
    }

    /**
     * @brief Deserializes the trailing variable-length array from `[p, end)` into `msg.*MemberPtr`.
     *
     * Requires the remaining byte count `end - p` to match `element_count(msg) * Codec::size` exactly
     * (preventing truncated reads or unexpected trailing bytes).
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in,out] p Current read cursor; advances to @p end on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] msg Reference to the destination struct (its count field must already be decoded and sufficient trailing memory allocated).
     * @return `true` if the byte count matches exactly and all elements decode successfully; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept(
        noexcept(Codec::template deserialize<Policy>(p, end, std::declval<ElementType&>())))
    {
        const std::size_t count = element_count(msg);
        if constexpr (Policy::check_bounds == true)
        {
            if (count > std::numeric_limits<std::size_t>::max() / Codec::size) [[unlikely]]
            {
                return false;
            }


            const std::size_t bytes = count * Codec::size;
            if (!wire_has_bytes(p, end, bytes) || static_cast<std::size_t>(end - p) != bytes) [[unlikely]]
            {
                return false;
            }
        }

        auto& array = msg.*MemberPtr;
        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (!Codec::template deserialize<Policy>(p, end, array[i])) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template deserialize<Policy>(p, end, array[i]);
            }
        }
        return true;
    }

    /**
     * @brief Serializes element_count(msg) elements from msg.*MemberPtr into [p, end).
     *
     * @tparam Policy Validation policy satisfying WirePolicy (defaults to CheckedPolicy).
     * @tparam Msg Message struct type (must be ClassType or derived from ClassType).
     * @param[in] msg Const reference to the source struct to serialize.
     * @param[in,out] p Current write cursor; advances by serialized_size(msg) bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return true if the buffer has sufficient remaining space and all elements serialize successfully; false otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::template serialize<Policy>(std::declval<const ElementType&>(), p, end)))
    {
        const std::size_t count = element_count(msg);
        if constexpr (Policy::check_bounds == true)
        {
            if (count > std::numeric_limits<std::size_t>::max() / Codec::size) [[unlikely]]
            {
                return false;
            }

            const std::size_t bytes = count * Codec::size;
            if (!wire_has_bytes(p, end, bytes)) [[unlikely]]
            {
                return false;
            }
        }

        const auto& array = msg.*MemberPtr;
        for (std::size_t i = 0; i < count; ++i)
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (!Codec::template serialize<Policy>(array[i], p, end)) [[unlikely]]
                {
                    return false;
                }
            }
            else
            {
                Codec::template serialize<Policy>(array[i], p, end);
            }
        }
        return true;
    }

    /**
     * @brief Performs an in-place endianness conversion on all elements in the remaining buffer range [p, end).
     *
     * @tparam Policy Validation policy satisfying WirePolicy (defaults to CheckedPolicy).
     * @param[in,out] p Current buffer cursor; advances to @p end on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return true if the buffer range is valid, its byte length is a multiple of Codec::size,
     *         and all elements convert successfully; false otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::template convert_in_place<Policy>(p, end)))
    {
        if constexpr (Policy::check_bounds == true)
        {
            if (p == nullptr || end == nullptr || p > end) [[unlikely]]
            {
                return false;
            }
        }
        const auto remaining = static_cast<std::size_t>(end - p);


        if constexpr (Policy::check_bounds == true)
        {
            if (remaining % Codec::size != 0) [[unlikely]]
            {
                return false;
            }
        }

        const std::size_t count = remaining / Codec::size;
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

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Convenience alias to extract the element type of a flexible array member pointer.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of a T[] or T[0] field.
 * @see MemberTraits
 */
template <auto MemberPtr>
using variable_array_element_type_t = std::remove_extent_t<typename MemberTraits<decltype(MemberPtr)>::member_type>;

/**
 * @brief Convenience alias for a variable-length flexible array field of nested structs.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the trailing struct array.
 * @tparam CountGetter Callable extracting the unsigned element count from const Msg&.
 * @tparam ElementSchema Schema type describing the wire layout of a single element struct.
 * @see VariableArrayFieldImpl, StructTypeCodec
*/
template <auto MemberPtr, auto CountGetter, typename ElementSchema>
using VariableArrayFieldForStruct = VariableArrayFieldImpl<MemberPtr, CountGetter, StructTypeCodec<variable_array_element_type_t<MemberPtr>, ElementSchema>>;

/**
 * @brief Convenience alias for a variable-length flexible array field of built-in scalars (integers, enumerations, or floats).
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the trailing scalar array.
 * @tparam CountGetter Callable extracting the unsigned element count from const Msg&.
 * @tparam Endian Target/source byte order in the wire stream; defaults to network byte order (std::endian::big).
 * @see VariableArrayFieldImpl, BuiltinTypeCodec
 */
template <auto MemberPtr, auto CountGetter, std::endian Endian = std::endian::big>
using VariableArrayFieldForBuiltin = VariableArrayFieldImpl<MemberPtr, CountGetter, BuiltinTypeCodec<variable_array_element_type_t<MemberPtr>, Endian>>;

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
