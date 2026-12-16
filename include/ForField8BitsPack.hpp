/***************************************************************************************************************************************************************
 * @file    ForField8BitsPack.hpp 2026-12-08 19:15:53
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "PodCodeECBase.hpp"

#include <functional>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Bit packing order within a single byte.
 */
enum class BitOrder
{
    lsb_first, ///< Packed from least-significant bit (bit 0) to most-significant bit (bit 7).
    msb_first  ///< Packed from most-significant bit (bit 7) to least-significant bit (bit 0); common in network protocols.
};

/**
 * @brief Reserved bit-padding descriptor occupying @p Width bits without binding to a message field.
 *
 * Automatically writes `0` during serialization and skips/ignores the corresponding bits during deserialization.
 *
 * @tparam Width Number of padding bits occupied; must be in `[1, 8]`.
 */
template <std::size_t Width>
struct BitPadding
{
    /// @brief Number of bits occupied by this padding segment.
    static constexpr std::size_t width = Width;

    static_assert(Width > 0 && Width <= 8, "BitPadding: width must be in [1, 8]");
    /**
     * @brief Encodes zero-filled padding bits.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (unused for padding).
     * @tparam Msg Message type (unused).
     * @param[out] bits Output byte set to `0`.
     * @return Always returns `true`.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool encode(const Msg&, std::uint8_t& bits) noexcept
    {
        bits = 0;
        return true;
    }
    /**
     * @brief Discards decoded padding bits.
     *
     * @tparam Msg Message type (unused).
     */
    template <typename Msg>
    static void decode(Msg&, std::uint8_t) noexcept
    {}
};

/**
 * @brief Active bit-field descriptor mapping a message member via custom getter and setter callables.
 *
 * Avoids the implementation-defined memory layout of native C++ bit-fields while supporting
 * captureless lambdas, free functions, member function pointers, and data member pointers via `std::invoke`.
 *
 * @tparam Width  Number of bits occupied by this field; must be in `[1, 8]`.
 * @tparam Getter Callable used to extract the field value; must be invocable with `const Msg&` and return `std::uint8_t`.
 * @tparam Setter Callable used to store the decoded field value; must be invocable with `(Msg&, std::uint8_t)`.
 */
template <std::size_t Width, auto Getter, auto Setter>
struct BitsPart
{
    /// @brief Number of bits occupied by this bit-field.
    static constexpr std::size_t width = Width;
    /// @brief Deduces the underlying value type returned by @p Getter for message type @p Msg.
    template <typename Msg>
    using value_type = std::remove_cvref_t<decltype(Getter(std::declval<const Msg&>()))>;

    static_assert(Width > 0u && Width <= 8u, "BitPart: width must be in [1, 8]");

    /**
     * @brief Extracts the bit-field value from @p msg and validates that it fits within @p Width bits.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Source message type.
     * @param[in]  msg  Source message instance.
     * @param[out] bits Output 8-bit unsigned value containing the extracted bits.
     * @return If `Policy::check_values` is `true`, returns `false` when the extracted value exceeds the
     *         maximum representable value for @p Width bits (`(1 << Width) - 1`), and `true` otherwise.
     *         If `Policy::check_values` is `false`, unconditionally returns `true`.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool encode(const Msg& msg, std::uint8_t& bits) noexcept(noexcept(std::invoke(Getter, msg)))
    {
        using T = value_type<Msg>;

        static_assert(std::is_same_v<T, uint8_t>, "BitsPart getter must return an uint8_t");
        static_assert(sizeof(T) * 8 >= Width, "BitsPart width exceeds getter return type");

        const T value = std::invoke(Getter, msg); // 同时兼容无捕获 Lambda、自由函数、成员函数指针以及成员变量指针。
        bits = value;


        if constexpr (CheckedPolicy::check_values == true)
        {
            // Prevent out-of-range values (e.g., 0xFF passed to a 3-bit field) from overflowing
            // and corrupting adjacent bit-fields when shifted into place.
            constexpr std::uint8_t mask = (Width == 8) ? UINT8_MAX : (UINT8_MAX >> (8 - Width));
            if ((bits & ~mask) != 0)
            {
                return false;
            }
        }

        return true;
    }
    /**
     * @brief Writes a decoded @p Width-bit unsigned integer into @p msg.
     *
     * @tparam Msg Target message type.
     * @param[out] msg  Target message instance to update.
     * @param[in]  bits Field value right-aligned to bit 0 and masked to @p Width bits.
     */
    template <typename Msg>
    static void decode(Msg& msg, std::uint8_t bits) noexcept(noexcept(std::invoke(Setter, msg, bits)))
    {
        using T = value_type<Msg>;
        
        static_assert(std::is_same_v<T, uint8_t>, "BitsPart getter must return an uint8_t");
        static_assert(sizeof(T) * 8 >= Width, "BitsPart width exceeds getter return type");

        std::invoke(Setter, msg, bits);
    }
};

/**
 * @brief Single-byte (8-bit) bit-field pack descriptor.
 *
 * Tightly packs multiple `BitsPart` and `BitPadding` descriptors into a single byte
 * according to the specified bit ordering @p Order (`used_bits <= 8`; any remaining
 * lower or upper bits are zero-filled automatically).
 *
 * @tparam Order Bit packing order (`BitOrder::msb_first` or `BitOrder::lsb_first`).
 * @tparam Parts Parameter pack of bit-field descriptors forming the byte (1 to 8 parts, total width `<= 8` bits).
 * @see BitOrder, BitsPart, BitPadding
 */
template <BitOrder Order, typename... Parts>
struct Field8BitsPack
{
    static constexpr std::size_t bit_count = 8; // 一个字节8位
    static constexpr std::size_t size      = 1;
    static constexpr std::size_t used_bits = (Parts::width + ... + std::size_t { 0 });


    static_assert(sizeof...(Parts) > 0, "Field8BitsPack needs at least one BitPart");
    static_assert(sizeof...(Parts) <= bit_count, "Field8BitsPack needs at most 8 BitParts");
    static_assert(used_bits <= bit_count, "FieldBitPack parts exceed the wire integer width");

    /**
     * @brief Directly reads the raw 1-byte bit-field storage unit without advancing the pointer.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the target byte.
     * @return The raw 8-bit unsigned integer value.
     */
    template <WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static uint8_t get(const std::byte* raw_ptr) noexcept
    {
        uint8_t value {};
        std::memcpy(&value, raw_ptr, size);
        return value;
    }

    /**
     * @brief Reads 1 byte from `[p, end)` and unpacks its bit-fields into @p msg.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Target message type.
     * @param[in,out] p Current read cursor; advances by 1 byte on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] msg Reference to the destination message instance.
     * @return If `Policy::check_bounds` is `true`, returns `true` when the buffer has at least 1 byte
     *         and decoding completes, or `false` if the buffer lacks sufficient bytes.
     *         If `Policy::check_bounds` is `false`, skips bounds verification and returns `true`.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg)
    {
        if (!wire_check_bounds<Policy>(p, end, size))[[unlikely]]
        {
            return false;
        }

        uint8_t value {};
        std::memcpy(&value, p, sizeof(uint8_t));
        p += 1u;

        std::size_t consumed = 0;
        ([&]
        {
            constexpr std::size_t width = Parts::width;
            const std::size_t     shift = (Order == BitOrder::msb_first) ? (bit_count - consumed - width) : consumed;
            constexpr uint8_t     mask  = (width == bit_count) ? ~uint8_t { 0 } : static_cast<uint8_t>(~uint8_t { 0 } >> (bit_count - width));
            Parts::decode(msg, static_cast<std::uint8_t>((value >> shift) & mask));
            consumed += width;
        }(), ...);

        return true;
    }

    /**
     * @brief Extracts bit-field values from @p msg, packs them into 1 byte, and writes it to `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @tparam Msg Source message type.
     * @param[in] msg Const reference to the source message instance.
     * @param[in,out] p Current write cursor; advances by 1 byte on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return Behavior depends on @p Policy:
     *         - `check_bounds == true` and `check_values == true`: Returns `true` if buffer space is sufficient
     *           and all field values fit within their bit widths; `false` otherwise.
     *         - `check_bounds == true` and `check_values == false`: Returns `true` if buffer space is sufficient
     *           (skips field range checks); `false` otherwise.
     *         - `check_bounds == false` and `check_values == true`: Returns `true` if all field values fit within
     *           their bit widths (skips buffer bounds checks); `false` otherwise.
     *         - `check_bounds == false` and `check_values == false`: Packs and writes the byte unconditionally and returns `true`.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end)
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        uint8_t     value {};
        std::size_t consumed = 0;
        if constexpr (Policy::check_values == true)
        {
            bool        valid = true;
            ([&]
             {
                 if (!valid)
                 {
                     return;
                 }
                 std::uint8_t bits {};
                 if (!(Parts::template encode<Policy>(msg, bits)))
                 {
                     valid = false;
                     return;
                 }
                 constexpr std::size_t width = Parts::width;
                 const std::size_t     shift = (Order == BitOrder::msb_first) ? (bit_count - consumed - width) : consumed;
                 value |= static_cast<uint8_t>(bits << shift);
                 consumed += width;
             }(), ...);

            if (!valid)
            {
                return false;
            }
        }
        else
        {
            ([&]
             {
                 std::uint8_t bits {};
                 Parts::template encode<Policy>(msg, bits);
                 constexpr std::size_t width = Parts::width;
                 const std::size_t     shift = (Order == BitOrder::msb_first) ? (bit_count - consumed - width) : consumed;
                 value |= static_cast<uint8_t>(bits << shift);
                 consumed += width;
             }(), ...);
        }

        std::memcpy(p, &value, sizeof(uint8_t));
        p += 1u;
        return true;
    }

    /**
     * @brief Performs an in-place endianness conversion for a single-byte bit pack.
     *
     * Since a single byte has no endianness variation, this only verifies buffer bounds
     * (when `Policy::check_bounds` is enabled) and advances the cursor by 1 byte.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current buffer cursor; advances by 1 byte on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return If `Policy::check_bounds` is `true`, returns `true` when at least 1 byte remains, and `false` otherwise.
     *         If `Policy::check_bounds` is `false`, unconditionally returns `true`.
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
