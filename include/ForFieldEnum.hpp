/***************************************************************************************************************************************************************
 * @file    ForFieldEnum.hpp 2026-11-24 14:05:50
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "PodCodeECBase.hpp"

#include <cstring>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Enumeration field serialization descriptor using compile-time pointer-to-member reflection.
 *
 * Binds an enumeration data member pointer @p MemberPtr of a struct to a specified wire byte order @p Endian,
 * automatically extracting its underlying integer type (`std::underlying_type_t`) to perform serialization,
 * deserialization, and endianness conversion.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member of the target enum field (e.g., `&Order::side`).
 * @tparam Endian Target/source byte order in the wire stream; defaults to network byte order (`std::endian::big`).
 * @see MemberTraits, WireInteger, read_integral, write_integral
 *
 * @code{.cpp}
 * enum class Side : uint8_t { Buy = 1, Sell = 2 };
 * struct Order { Side side; };
 * using SideField = FieldEnum<&Order::side, std::endian::big>;
 * @endcode
 */
template <auto MemberPtr, std::endian Endian = std::endian::big>
struct FieldEnum
{
    using ClassType   = typename MemberTraits<decltype(MemberPtr)>::class_type;  ///< Owning struct or class type.
    using EnumType    = typename MemberTraits<decltype(MemberPtr)>::member_type; ///< Enumeration member type.
    using IntegerType = std::underlying_type_t<EnumType>;                        ///< Underlying integral type of the enum.

    /// @brief Fixed wire size of the enumeration field in bytes.
    static constexpr std::size_t size = sizeof(std::underlying_type_t<EnumType>);

    static_assert(std::is_enum_v<EnumType>, "FieldEnum only supports enum types");
    static_assert(WireInteger<IntegerType>, "Enum underlying type must satisfy WireInteger");
    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    /**
     * @brief Directly decodes and returns the enumeration value from a raw memory address without advancing the pointer.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the field (unaligned addresses are permitted;
     *                    caller must ensure at least `size` readable bytes are available).
     * @return The decoded enumeration value converted to host byte order.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static inline EnumType get(const std::byte* raw_ptr) noexcept
    {
        IntegerType value {};
        std::memcpy(&value, raw_ptr, sizeof(value));
        if constexpr (sizeof(value) > 1 && Endian != std::endian::native)
        {
            value = byte_swap_integral(value);
        }
        return static_cast<EnumType>(value);
    }

    /**
     * @brief Deserializes the enumeration field from `[p, end)` and stores it in `msg.*MemberPtr`.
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

        IntegerType value {};
        read_integral<Endian>(p, value);
        msg.*MemberPtr = static_cast<EnumType>(value);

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
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        write_integral<Endian>(p, static_cast<IntegerType>(msg.*MemberPtr));
        return true;
    }

    /**
     * @brief Performs an in-place endianness conversion on the enumeration field within `[p, end)`.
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
