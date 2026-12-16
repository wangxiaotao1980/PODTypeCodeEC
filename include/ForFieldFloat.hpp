/***************************************************************************************************************************************************************
 * @file    ForFieldFloat.hpp 2026-11-24 14:14:01
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once

#include "PodCodeECBase.hpp"

#include <bit>
#include <cstring>
#include <limits>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Floating-point field serialization descriptor using compile-time pointer-to-member reflection.
 *
 * Binds an IEEE 754 floating-point data member pointer @p MemberPtr (`float` or `double`) of a struct
 * to a specified wire byte order @p WireEndian, mapping it via `std::bit_cast` to an equal-width
 * unsigned integer for lossless endianness conversion.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the target `float`
 *                   or `double` field (e.g., `&MarketQuote::ask`).
 * @tparam WireEndian Target/source byte order in the wire stream; defaults to network byte order (`std::endian::big`).
 * @see MemberTraits, FloatBitsTraits, read_integral, write_integral, byte_swap_integral
 *
 * @code{.cpp}
 * struct MarketQuote {
 *     float  bid;
 *     double ask;
 * };
 * using AskField = FieldFloat<&MarketQuote::ask, std::endian::big>;
 * @endcode
 */
template <auto MemberPtr, std::endian WireEndian = std::endian::big>
struct FieldFloat
{
    using ClassType                   = MemberTraits<decltype(MemberPtr)>::class_type; ///< Owning struct or class type.
    using FloatType                   = MemberTraits<decltype(MemberPtr)>::member_type;///< Floating-point member type (`float` or `double`).
    using IntegerType                 = FloatBitsTraits<FloatType>::type;              ///< Equal-width unsigned integer type (`uint32_t` or `uint64_t`).
    /// @brief Fixed wire size of the floating-point field in bytes (4 or 8 bytes).
    static constexpr std::size_t size = sizeof(FloatType);

    static_assert(std::floating_point<FloatType>, "FieldFloat requires floating point type");
    static_assert(std::same_as<FloatType, float> || std::same_as<FloatType, double>, "FieldFloat only supports float and double");
    static_assert(std::numeric_limits<FloatType>::is_iec559, "FieldFloat requires IEEE 754 floating point");
    static_assert(sizeof(FloatType) == sizeof(IntegerType));
    static_assert(WireEndian == std::endian::little || WireEndian == std::endian::big);


    /**
     * @brief Directly decodes and returns the floating-point value from a raw memory address without advancing the pointer.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the field (unaligned addresses are permitted;
     *                    caller must ensure at least `size` readable bytes are available).
     * @return The decoded floating-point value converted to host byte order.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static inline FloatType get(const std::byte* raw_ptr) noexcept
    {
        IntegerType bits {};
        std::memcpy(&bits, raw_ptr, sizeof(bits));
        if constexpr (sizeof(bits) > 1 && WireEndian != std::endian::native)
        {
            bits = byte_swap_integral(bits);
        }
        return std::bit_cast<FloatType>(bits);
    }

    /**
     * @brief Deserializes the floating-point field from `[p, end)` and stores it in `msg.*MemberPtr`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] msg Reference to the destination struct receiving the decoded field.
     * @return If `Policy::check_bounds` is `true`, returns `true` when the buffer has sufficient bytes
     *         and decoding succeeds, and `false` otherwise.
     *         If `Policy::check_bounds` is `false`, skips bounds verification and always returns `true`.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>  requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        IntegerType bits {};
        read_integral<WireEndian>(p, bits);
        msg.*MemberPtr = std::bit_cast<FloatType>(bits);

        return true;
    }

    /**
     * @brief Serializes `msg.*MemberPtr` in the specified byte order into `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in] msg Const reference to the source struct to serialize.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return If `Policy::check_bounds` is `true`, returns `true` when the buffer has sufficient capacity
     *         and serialization succeeds, and `false` otherwise.
     *         If `Policy::check_bounds` is `false`, skips bounds verification and always returns `true`.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        const FloatType   value = msg.*MemberPtr;
        const IntegerType bits  = std::bit_cast<IntegerType>(value);

        write_integral<WireEndian>(p, bits);

        return true;
    }

    /**
     * @brief Performs an in-place endianness conversion on the floating-point field within `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Cursor pointing to the start of the field in the buffer (unaligned addresses are permitted);
     *                  advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return If `Policy::check_bounds` is `true`, returns `true` when the buffer has sufficient bytes
     *         and in-place conversion succeeds, and `false` otherwise.
     *         If `Policy::check_bounds` is `false`, skips bounds verification and always returns `true`.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static inline bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr ((size > 1) && (WireEndian != std::endian::native))
        {
            IntegerType bits {};
            std::memcpy(&bits, p, size);
            bits = byte_swap_integral(bits);
            std::memcpy(p, &bits, size);
        }

        p += size;
        return true;
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
