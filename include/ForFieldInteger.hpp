/***************************************************************************************************************************************************************
 * @file    ForFieldInteger.hpp 2026-11-24 13:57:11
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "PodCodeECBase.hpp"

#include <cstring>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Integral field serialization descriptor using compile-time pointer-to-member reflection.
 *
 * Binds an integral or character data member pointer @p MemberPtr of a struct to a specified wire
 * byte order @p Endian, providing single-field zero-copy inspection (`get`), stream deserialization
 * (`deserialize`), serialization (`serialize`), and in-place byte-order conversion (`convert_in_place`).
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the target integral
 *                   field (e.g., `&Header::cmd`).
 * @tparam Endian Target/source byte order in the wire stream; defaults to network byte order (`std::endian::big`).
 * @see MemberTraits, WireInteger, read_integral, write_integral, byte_swap_integral
 *
 * @code{.cpp}
 * struct Header {
 *     uint16_t cmd;
 *     uint32_t seq;
 * };
 * using CmdField = FieldInteger<&Header::cmd, std::endian::big>;
 * @endcode
 */
template <auto MemberPtr, std::endian Endian = std::endian::big>
struct FieldInteger
{
    using ClassType    = MemberTraits<decltype(MemberPtr)>::class_type;  ///< Owning struct or class type.
    using IntegerType  = MemberTraits<decltype(MemberPtr)>::member_type; ///< Integral or character member type.
    /// @brief Fixed wire size of the integral field in bytes.
    static constexpr std::size_t size = sizeof(IntegerType);

    static_assert(WireInteger<IntegerType>, "Member pointed by MemberPtr must satisfy WireInteger");
    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    /**
     * @brief Directly decodes and returns the field value from a raw memory address without advancing the pointer.
     *
     * Useful for inspecting specific packet header fields (such as message type or payload length)
     * without deserializing the entire message. Uses `std::memcpy` internally, safely supporting
     * unaligned buffer addresses.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the field (caller must ensure at least
     *                    `size` readable bytes are available).
     * @return The decoded integral value converted to host byte order.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static inline IntegerType get(const std::byte* raw_ptr) noexcept
    {
        IntegerType value {};
        std::memcpy(&value, raw_ptr, size);
        if constexpr ((size > 1) && (Endian != std::endian::native))
        {
            value = byte_swap_integral(value);
        }

        return value;
    }

    /**
     * @brief Deserializes the integral field from `[p, end)` and stores it in `msg.*MemberPtr`.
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
    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        read_integral<Endian>(p, msg.*MemberPtr);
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
    template <WirePolicy Policy = CheckedPolicy, typename Msg> 
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        write_integral<Endian>(p, msg.*MemberPtr);
        return true;
    }

    /**
     * @brief Performs an in-place endianness conversion on the integral field within `[p, end)`.
     *
     * Copies bytes via `std::memcpy` rather than casting @p p directly to `IntegerType*`,
     * preventing hardware alignment faults (`SIGBUS`) and strict-aliasing undefined behavior
     * on unaligned wire buffers.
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
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        /** 这段代码 convert_endian_inplace<Endian>(reinterpret_cast<IntegerType*>(p)); 
         * 直接将字节流指针强转为 IntegerType* 解引用，在非对齐内存地址上会触发硬件异常（SIGBUS）或违反严格别名规则。
         * 应改用 std::memcpy 读出翻转后再写回（或直接复用 get(p) + write_integral）。
         */
        // convert_endian_inplace<Endian>(reinterpret_cast<IntegerType*>(p));
        // p += size;
        // return true; 

        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr ((size > 1) && (Endian != std::endian::native))
        {
            IntegerType tmp {};
            std::memcpy(&tmp, p, size);
            tmp = byte_swap_integral(tmp);
            std::memcpy(p, &tmp, size);
        }

        p += size;
        return true;
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
