/***************************************************************************************************************************************************************
 * @file    ForFieldPadding.hpp 2026-11-24 14:51:32
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include <cstddef>
#include <type_traits>

#include "PodCodeECBase.hpp"

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Protocol byte-padding / reserved field descriptor occupying @p N bytes without binding to any struct member.
 *
 * Used to handle alignment padding bytes or unused reserved fields in binary wire protocols:
 * - **Serialization (`serialize`)**: Writes @p N zero bytes (`0x00`) to the buffer and advances the cursor.
 * - **Deserialization (`deserialize`)**: Skips and ignores @p N bytes from the input stream and advances the cursor.
 * - **In-place conversion (`convert_in_place`)**: Skips @p N bytes and advances the cursor.
 *
 * @tparam N Number of bytes occupied by the padding field (must be greater than `0`).
 * @see IsFieldPadding, is_field_padding_v
 *
 * @code{.cpp}
 * // 2-byte command code + 2-byte reserved padding + 4-byte payload length
 * using PacketFields = std::tuple<
 *     FieldInteger<&Header::cmd>,
 *     FieldPadding<2>,
 *     FieldInteger<&Header::len>
 * >;
 * @endcode
 */
template <std::size_t N>
struct FieldPadding
{
    /// @brief Fixed wire size of the padding field in bytes.
    static constexpr std::size_t size = N;

    static_assert(N != 0, "0 size FieldPadding no sense.");

    /**
     * @brief Skips @p N bytes of reserved padding during deserialization.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Enclosing message struct type (unused).
     * @param[in,out] p Current read cursor; advances by @p N bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer contains at least @p N bytes (or bounds checking is disabled); `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg&) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        p += N;
        return true;
    }

    /**
     * @brief Writes @p N zero bytes (`0x00`) into the buffer during serialization.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Enclosing message struct type (unused).
     * @param[in,out] p Current write cursor; advances by @p N bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has at least @p N writable bytes (or bounds checking is disabled); `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool serialize(const Msg&, std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        std::memset(p, 0, N);
        p += N;
        return true;
    }

    /**
     * @brief Skips @p N bytes of reserved padding during in-place byte-order conversion.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current buffer cursor; advances by @p N bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer contains at least @p N bytes (or bounds checking is disabled); `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const  std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        p += N;
        return true;
    }

};

/**
 * @brief Primary type trait checking whether @p T is a `FieldPadding<N>` descriptor.
 *
 * Defaults to `std::false_type`.
 *
 * @tparam T The field descriptor type to inspect.
 */
template <typename T>
struct IsFieldPadding : std::false_type
{};

/**
 * @brief Partial specialization of IsFieldPadding for `FieldPadding<N>`.
 *
 * @tparam N Number of padding bytes.
 */
template <std::size_t N>
struct IsFieldPadding<FieldPadding<N>> : std::true_type
{};

/**
 * @brief Helper variable template to check at compile time if @p T is a `FieldPadding` descriptor.
 *
 * Strips top-level `const` and `volatile` qualifiers from @p T before evaluation.
 *
 * @tparam T The field descriptor type to inspect.
 */
template <typename T>
inline constexpr bool is_field_padding_v = IsFieldPadding<std::remove_cv_t<T>>::value;

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
