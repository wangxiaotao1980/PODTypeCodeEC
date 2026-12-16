/***************************************************************************************************************************************************************
 * @file    ForFixedBytesField.hpp 2026-11-24 14:27:00
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "PodCodeECBase.hpp"

#include <array>
#include <cstring>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Fixed-size single-byte array field serialization descriptor (bulk `memcpy` fast path).
 *
 * Specialized for fixed-length raw byte blocks or character arrays in wire protocols
 * (such as `char[N]`, `uint8_t[N]`, or `std::array<std::byte, N>`):
 * - **Zero-loop bulk copy**: Reads and writes the entire contiguous buffer in a single `std::memcpy`,
 *   eliminating per-element loop overhead.
 * - **No byte-order swapping**: Single-byte elements have no endianness variation, so `convert_in_place`
 *   only verifies buffer bounds and advances the cursor.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the fixed-size
 *                   single-byte array field within the target struct (e.g., `&Order::symbol`).
 * @see MemberTraits, ArrayTraits, is_fixed_array_v, FixedArrayFieldImpl
 */
template <auto MemberPtr>
struct FixedBytesField
{
    using ClassType   = typename MemberTraits<decltype(MemberPtr)>::class_type;
    using ArrayType   = MemberTraits<decltype(MemberPtr)>::member_type;
    using ElementType = ArrayTraits<ArrayType>::value_type;
    /// @brief Number of single-byte elements in the fixed-size array.
    static constexpr std::size_t count = ArrayTraits<ArrayType>::count;
    /// @brief Total wire size of the field in bytes (equal to `count`).
    static constexpr std::size_t size  = count;
    /// @brief Compile-time metadata tag allowing reflection utilities to distinguish raw byte/text blocks from numeric arrays.
    static constexpr bool        is_byte_field = true;

    static_assert(is_fixed_array_v<ArrayType>, "FixedBytesField requires a fixed array (T[N] or std::array<T, N>)");
    static_assert(sizeof(ElementType) == 1u &&
                  std::is_trivially_copyable_v<ElementType> &&
                  !std::is_same_v<std::remove_cv_t<ElementType>, bool>,
                  "FixedBytesField: element type must be a 1-byte non-bool trivially copyable type");

    /**
     * @brief Directly copies and returns `std::array<ElementType, count>` from a raw memory address without advancing the pointer.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the block (caller must ensure at least
     *                    `size` readable bytes are available).
     * @return A `std::array<ElementType, count>` copy of the raw bytes.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static inline std::array<ElementType, count> get(const std::byte* raw_ptr) noexcept
    {
        std::array<ElementType, count> value {};
        if constexpr (size > 0)
        {
            std::memcpy(value.data(), raw_ptr, size);
        }
        return value;
    }

    /**
     * @brief Bulk-copies `size` bytes from `[p, end)` into `msg.*MemberPtr`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] msg Reference to the destination struct receiving the copied bytes.
     * @return `true` if the buffer has sufficient bytes and copying succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr (size > 0)
        {
            auto& array = msg.*MemberPtr;
            static_assert(requires { std::data(array); std::size(array); }, "FixedBytesField requires a contiguous array");
            std::memcpy(std::data(array), p, size);
            p += size;
        }
        return true;
    }

    /**
     * @brief Bulk-writes `size` bytes from `msg.*MemberPtr` into `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in] msg Const reference to the source struct to serialize.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity and writing succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr (size > 0)
        {
            const auto& array = msg.*MemberPtr;
            static_assert(requires { std::data(array); std::size(array); }, "FixedBytesField requires a contiguous array");
            std::memcpy(p, std::data(array), size);
            p += size;
        }
        return true;
    }

    /**
     * @brief Advances past the single-byte array during in-place byte-order conversion.
     *
     * Since single-byte elements have no endianness variation, this only checks buffer bounds
     * (when `Policy::check_bounds` is enabled) and advances @p p by `size` bytes.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current buffer cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer contains at least `size` bytes (or bounds checking is disabled); `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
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
