/***************************************************************************************************************************************************************
 * @file    PodCodeECBase.hpp 2026-11-24 12:43:59
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include <array>       // std::array
#include <bit>         // std::endian
#include <concepts>    // std::integral<>,std::same_as<>
#include <cstdint>
#include <cstring>     // std::memcpy
#include <limits>
#include <type_traits> // std::make_unsigned_t<>, std::is_constant_evaluated()

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Constrains a type to a fixed-width integer suitable for wire serialization.
 *
 * Ensures that @p T is an integral type (excluding @c bool) with a deterministic
 * byte width of 1, 2, 4, or 8 bytes (e.g., @c std::int8_t through @c std::uint64_t),
 * avoiding platform-dependent sizing ambiguities during binary encoding/decoding.
 *
 * @tparam T The type to check.
 */
template <typename T>
concept WireInteger = std::integral<T> && !std::same_as<T, bool> && (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8);
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

/**
 * @brief Primary template for member pointer type traits.
 *
 * Left intentionally undefined so that only valid data member pointers match the
 * partial specialization, providing SFINAE-friendly behavior on invalid types.
 *
 * @tparam T The type to introspect.
 */
template <typename T>
struct MemberTraits;

/**
 * @brief Partial specialization of MemberTraits for data member pointers.
 *
 * Extracts the owning class type and the member data type from a pointer-to-member
 * type of the form `Member Class::*`. Commonly used when building declarative struct
 * reflection descriptors or binary serializers.
 *
 * @tparam Class  The class or struct type owning the member.
 * @tparam Member The type of the data member (member function types are excluded).
 *
 * @code{.cpp}
 * struct Header {
 *     uint16_t cmd;
 *     uint32_t len;
 * };
 *
 * using Traits = MemberTraits<decltype(&Header::len)>;
 * static_assert(std::is_same_v<Traits::class_type, Header>);
 * static_assert(std::is_same_v<Traits::member_type, uint32_t>);
 * @endcode
 */
template <typename Class, typename Member>
    requires (!std::is_function_v<Member>)
struct MemberTraits<Member Class::*>
{
    using class_type  = Class;   ///< The owning class or struct type.
    using member_type = Member; ///< The underlying type of the data member.
};

/**
 * @brief Convenience alias to extract the owning class type from a data member pointer.
 *
 * Strips top-level cv-qualifiers and references from @p T before instantiation.
 *
 * @tparam T The data member pointer type (possibly cv-ref qualified).
 */
template <typename T>
using member_class_t = MemberTraits<std::remove_cvref_t<T>>::class_type;

/**
 * @brief Convenience alias to extract the member type from a data member pointer.
 *
 * Strips top-level cv-qualifiers and references from @p T before instantiation.
 *
 * @tparam T The data member pointer type (possibly cv-ref qualified).
 */
template <typename T>
using member_value_t = MemberTraits<std::remove_cvref_t<T>>::member_type;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

/**
 * @brief Primary template mapping floating-point types to equal-width unsigned integers.
 *
 * Specializations are provided strictly for fixed-width IEEE 754 (IEC 559)
 * floating-point types (`float` and `double`), intentionally excluding `long double`
 * due to platform-dependent bit widths. Commonly used with `std::bit_cast` for
 * endianness conversion and binary wire serialization.
 *
 * @tparam T The floating-point type to map.
 */
template <typename T>
struct FloatBitsTraits;

/**
 * @brief Bit-width mapping specialization for single-precision `float` (`float` -> `std::uint32_t`).
 */
template <>
struct FloatBitsTraits<float>
{
    static_assert(std::numeric_limits<float>::is_iec559, "float must follow IEEE 754");
    static_assert(sizeof(float) == sizeof(std::uint32_t));

    using type = std::uint32_t; ///< Corresponding 32-bit unsigned integer type.
};

/**
 * @brief Bit-width mapping specialization for double-precision `double` (`double` -> `std::uint64_t`).
 */
template <>
struct FloatBitsTraits<double>
{
    static_assert(std::numeric_limits<double>::is_iec559, "double must follow IEEE 754");
    static_assert(sizeof(double) == sizeof(std::uint64_t));

    using type = std::uint64_t; ///< Corresponding 64-bit unsigned integer type.
};

/**
 * @brief Convenience alias to retrieve the equal-width unsigned integer type for a floating-point type.
 *
 * Strips top-level cv-qualifiers from @p T before instantiation.
 *
 * @tparam T The floating-point type (possibly cv-qualified).
 */
template <typename T>
using float_bits_t = FloatBitsTraits<std::remove_cv_t<T>>::type;

/**
 * @brief Constrains a type to supported fixed-width wire floating-point types (`float` or `double`).
 *
 * Ignores top-level cv-qualifiers when checking for a valid `FloatBitsTraits` specialization.
 *
 * @tparam T The type to constrain.
 */
template <typename T>
concept WireFloat = requires
{
    typename FloatBitsTraits<std::remove_cv_t<T>>::type;
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Primary template for fixed-size array type traits.
 *
 * Left intentionally undefined so that only supported fixed-size array types
 * (`std::array<T, N>` and `T[N]`) match the partial specializations.
 *
 * @tparam T The array type to introspect.
 */
template <typename T>
struct ArrayTraits;

/**
 * @brief Partial specialization of ArrayTraits for `std::array<T, N>`.
 *
 * @tparam T Element type of the array.
 * @tparam N Compile-time element count.
 */
template <typename T, std::size_t N>
struct ArrayTraits<std::array<T, N>>
{
    using value_type                   = T; ///< Element type of the array.
    static constexpr std::size_t count = N; ///< Compile-time number of elements.
};

/**
 * @brief Partial specialization of ArrayTraits for `const std::array<T, N>` (preserves element constness).
 *
 * @tparam T Element type of the array.
 * @tparam N Compile-time element count.
 */
template <typename T, std::size_t N>
struct ArrayTraits<const std::array<T, N>>
{
    using value_type                   = const T; ///< Const-qualified element type of the array.
    static constexpr std::size_t count = N;       ///< Compile-time number of elements.
};

/**
 * @brief Partial specialization of ArrayTraits for C-style fixed-size arrays `T[N]`.
 *
 * @tparam T Element type of the array (deduced as `const U` if the array is `const U[N]`).
 * @tparam N Compile-time element count.
 */
template <typename T, std::size_t N>
struct ArrayTraits<T[N]>
{
    using value_type                   = T; ///< Element type of the array.
    static constexpr std::size_t count = N; ///< Compile-time number of elements.
};

/**
 * @brief Constrains a type to supported fixed-size wire arrays (`std::array<T, N>` or `T[N]`).
 *
 * Strips top-level cv-qualifiers and references from @p T before checking `ArrayTraits`.
 *
 * @tparam T The type to constrain.
 */
template <typename T>
concept WireArray = requires
{
    typename ArrayTraits<std::remove_cvref_t<T>>::value_type;
    {
        ArrayTraits<std::remove_cvref_t<T>>::count
    } -> std::convertible_to<std::size_t>;
};

/**
 * @brief Convenience alias to extract the element type of a fixed-size array data member.
 *
 * @tparam MemberPtr Non-type template parameter specifying the pointer-to-member (e.g., `&Packet::payload`).
 */
template <auto MemberPtr>
using array_element_type_t = ArrayTraits<typename MemberTraits<decltype(MemberPtr)>::member_type>::value_type;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Primary type trait checking whether @p T is a fixed-size array (`std::array<T, N>` or `T[N]`).
 *
 * Defaults to `std::false_type` for non-array types.
 *
 * @tparam T The type to inspect.
 */
template <typename T>
struct IsFixedArray : std::false_type
{};

/**
 * @brief Partial specialization of IsFixedArray for `std::array<T, N>`.
 *
 * @tparam T Element type of the array.
 * @tparam N Compile-time element count.
 */
template <typename T, std::size_t N>
struct IsFixedArray<std::array<T, N>> : std::true_type
{};

/**
 * @brief Partial specialization of IsFixedArray for C-style fixed-size arrays `T[N]`.
 *
 * @tparam T Element type of the array.
 * @tparam N Compile-time element count.
 */
template <typename T, std::size_t N>
struct IsFixedArray<T[N]> : std::true_type
{};

/**
 * @brief Helper variable template to check at compile time if @p T is a fixed-size array.
 *
 * Strips top-level `const` and `volatile` qualifiers from @p T before evaluation.
 *
 * @tparam T The type to inspect.
 */
template <typename T>
inline constexpr bool is_fixed_array_v = IsFixedArray<std::remove_cv_t<T>>::value;

/**
 * @brief Constrains a type to fixed-size arrays (`std::array<T, N>` or `T[N]`).
 *
 * Ignores top-level cv-qualifiers when evaluating `is_fixed_array_v<T>`.
 *
 * @tparam T The type to constrain.
 */
template <typename T>
concept FixedArray = is_fixed_array_v<T>;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Primary type trait checking whether field descriptor @p T represents a variable-length array field.
 *
 * Defaults to `std::false_type`. Inspects whether `T::is_variable_array` is a valid
 * compile-time boolean constant expression to distinguish fixed-size fields from trailing
 * flexible variable-length array fields. Enclosing schemas use this trait for static
 * layout validation (e.g., ensuring variable-length arrays appear only as the final field
 * and are not nested inside fixed-size structs).
 *
 * @tparam T The field descriptor type to inspect.
 */
template <typename T>
struct is_variable_array_field : std::false_type
{};

/**
 * @brief Partial specialization of is_variable_array_field for descriptors defining `T::is_variable_array`.
 *
 * Matches only when `static_cast<bool>(T::is_variable_array)` is a valid compile-time
 * constant expression.
 *
 * @tparam T The field descriptor type declaring a static `is_variable_array` member.
 */
template <typename T>
    requires requires { typename std::bool_constant<static_cast<bool>(T::is_variable_array)>; }
struct is_variable_array_field<T>
        : std::bool_constant<static_cast<bool>(T::is_variable_array)>
{};

/**
 * @brief Helper variable template to check at compile time if field descriptor @p T is a variable-length array field.
 *
 * Strips top-level `const` and `volatile` qualifiers from @p T before evaluation.
 *
 * @tparam T The field descriptor type to inspect.
 */
template <typename T>
inline constexpr bool is_variable_array_field_v = is_variable_array_field<std::remove_cv_t<T>>::value;

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/// @cond INTERNAL
#ifdef _MSC_VER
#include <stdlib.h>
#define DETAIL_BSWAP16(x) _byteswap_ushort(x)
#define DETAIL_BSWAP32(x) _byteswap_ulong(x)
#define DETAIL_BSWAP64(x) _byteswap_uint64(x)
#else
#define DETAIL_BSWAP16(x) __builtin_bswap16(x)
#define DETAIL_BSWAP32(x) __builtin_bswap32(x)
#define DETAIL_BSWAP64(x) __builtin_bswap64(x)
#endif
/// @endcond

/**
 * @brief Reverses the byte order (endianness) of an integral value.
 *
 * Performs an unconditional byte-level reversal of the input value:
 * - **Compile-time evaluation**: Uses standard bitwise shifts and masks when evaluated in a `constexpr` context.
 * - **Runtime evaluation**: Dispatches to compiler intrinsics (`_byteswap_*` on MSVC, `__builtin_bswap*` on GCC/Clang) for single-instruction hardware execution.
 * - **UB-free**: Converts signed types to their unsigned counterparts prior to bit manipulation to prevent undefined behavior on negative values.
 *
 * @tparam T An integral or character type satisfying `WireInteger` (size of 1, 2, 4, or 8 bytes, excluding `bool`).
 * @param val The input value whose bytes are to be reversed.
 * @return T The byte-swapped value (returned unchanged if `sizeof(T) == 1`).
 *
 * @note This function always swaps bytes unconditionally. For conditional host-to-network or host-to-little-endian conversions, prefer `host_to_network` or `host_to_little`.
 * @see WireInteger
 *
 * @code{.cpp}
 * constexpr uint16_t a = byte_swap_integral(uint16_t{0x0001});               // 0x0100
 * constexpr uint64_t b = byte_swap_integral(uint64_t{0x0123456789ABCDEFULL}); // 0xEFCDAB8967452301ULL
 * @endcode
 */
template <WireInteger T>
[[nodiscard]] inline constexpr T byte_swap_integral(T val) noexcept
{
    using U = std::make_unsigned_t<T>;
    U uval  = static_cast<U>(val);

    if constexpr (sizeof(U) == 1)
    {
        return val;
    }
    else if constexpr (sizeof(U) == 2)
    {
        if (std::is_constant_evaluated())
        {
            uval = static_cast<U>((uval >> 8) | (uval << 8));
        }
        else
        {
            uval = DETAIL_BSWAP16(uval);
        }
    }
    else if constexpr (sizeof(U) == 4)
    {
        if (std::is_constant_evaluated())
        {
            uval = ((uval & 0x000000FFu) << 24) |
                    ((uval & 0x0000FF00u) << 8) |
                    ((uval & 0x00FF0000u) >> 8) |
                    ((uval & 0xFF000000u) >> 24);
        }
        else
        {
            uval = DETAIL_BSWAP32(uval);
        }
    }
    else if constexpr (sizeof(U) == 8)
    {
        if (std::is_constant_evaluated())
        {
            uval = ((uval & 0x00000000000000FFull) << 56) |
                    ((uval & 0x000000000000FF00ull) << 40) |
                    ((uval & 0x0000000000FF0000ull) << 24) |
                    ((uval & 0x00000000FF000000ull) << 8) |
                    ((uval & 0x000000FF00000000ull) >> 8) |
                    ((uval & 0x0000FF0000000000ull) >> 24) |
                    ((uval & 0x00FF000000000000ull) >> 40) |
                    ((uval & 0xFF00000000000000ull) >> 56);
        }
        else
        {
            uval = DETAIL_BSWAP64(uval);
        }
    }

    return static_cast<T>(uval);
}

#undef DETAIL_BSWAP16
#undef DETAIL_BSWAP32
#undef DETAIL_BSWAP64
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Converts an integral value pointed to by @p ptr to the specified target endianness in place.
 *
 * Compares the target byte order @p TargetEndian against the host platform's native byte order (`std::endian::native`):
 * - If they **differ** and `sizeof(T) > 1`, reverses the byte order of `*ptr` in place using `byte_swap_integral`.
 * - If they **match** or `sizeof(T) == 1`, compiles down to a no-op via `if constexpr` (zero runtime overhead).
 *
 * @tparam TargetEndian Target byte order (`std::endian::little` or `std::endian::big`).
 * @tparam T An integral or character type satisfying `WireInteger` (size of 1, 2, 4, or 8 bytes, excluding `bool`).
 * @param[in,out] ptr Non-null pointer to the integer object to convert; its value is modified in place.
 *
 * @pre @p ptr must be a valid, non-null pointer (`ptr != nullptr`) properly aligned for type @p T.
 * @warning Do not cast unaligned raw wire buffer addresses directly to `T*` and pass them to this function; 
 * doing so violates strict aliasing rules and may trigger hardware alignment faults (e.g., `SIGBUS`) on strict-alignment architectures.
 * @see byte_swap_integral, WireInteger
 *
 * @code{.cpp}
 * uint32_t length = 0x12345678;
 * convert_endian_inplace<std::endian::big>(&length); // Becomes 0x78563412 in place on little-endian hosts
 * @endcode
 */
template <std::endian TargetEndian, WireInteger T>
inline void convert_endian_inplace(T* ptr) noexcept
{
    static_assert(TargetEndian == std::endian::little || TargetEndian == std::endian::big);

    if constexpr ((TargetEndian != std::endian::native) && (sizeof(T) > 1))
    {
        *ptr = byte_swap_integral(*ptr);
    }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Validation policy with both buffer bounds checking and field value validation enabled.
 *
 * Recommended for untrusted external inputs (e.g., network packets or external files).
 */
struct CheckedPolicy
{
    static constexpr bool check_bounds = true; ///< 检查内存缓冲区区间
    static constexpr bool check_values = true; ///< 检查
};

/**
 * @brief Validation policy with buffer bounds checking disabled and value validation enabled.
 *
 * Suitable when the caller has already verified the total buffer size upfront,
 * while still validating field semantics (e.g., enum ranges or magic numbers).
 */
struct FastPolicy
{
    static constexpr bool check_bounds = false;
    static constexpr bool check_values = true;
};

/**
 * @brief Validation policy with both buffer bounds checking and value validation disabled.
 *
 * Intended strictly for trusted internal data paths where maximum throughput is required.
 */
struct UncheckedPolicy
{
    static constexpr bool check_bounds = false;
    static constexpr bool check_values = false;
};

/**
 * @brief Constrains a type to valid serialization validation policies.
 *
 * Requires compile-time boolean constants `T::check_bounds` and `T::check_values`.
 *
 * @tparam T The policy type to constrain.
 */
template <typename T>
concept WirePolicy = requires
{
    typename std::bool_constant<T::check_bounds>;
    typename std::bool_constant<T::check_values>;
};

/**
 * @brief Safely checks whether the half-open buffer range `[p, end)` contains at least @p n bytes.
 *
 * Designed for pre-read/pre-write bounds validation when parsing binary wire protocols,
 * defending against buffer over-reads triggered by malformed or maliciously large length fields:
 * - **Null & inverted range protection**: Safely returns `false` if `p == nullptr`, `end == nullptr`, or `p > end`.
 * - **Signed overflow protection**: Verifies that @p n does not exceed `std::ptrdiff_t` max before casting, preventing huge values (e.g., `SIZE_MAX`) from wrapping negative and bypassing the comparison.
 * - **No out-of-bounds pointer arithmetic**: Computes remaining capacity via `end - p` instead of forming `p + n`, avoiding undefined behavior from past-the-end pointer addition.
 *
 * @param p   Pointer to the current read/write position in the buffer.
 * @param end Past-the-end sentinel pointer marking the end of the buffer.
 * @param n   Number of bytes required.
 * @return `true` if `[p, end)` is valid and contains at least @p n bytes; `false` otherwise.
 *
 * @pre If non-null, @p p and @p end must point into (or one past the end of) the same contiguous memory buffer.
 * @note Marked `[[nodiscard]]` to enforce checking the result. Consider `std::span<const std::byte>` at higher-level API boundaries.
 *
 * @code{.cpp}
 * std::array<std::byte, 8> buffer{};
 * const std::byte* p   = buffer.data();
 * const std::byte* end = buffer.data() + buffer.size();
 *
 * if (wire_has_bytes(p, end, sizeof(uint32_t))) {
 *     // Safe to read 4 bytes...
 * }
 * @endcode
 */
[[nodiscard]] inline bool wire_has_bytes(const std::byte* p, const std::byte* end, const std::size_t n) noexcept
{
    if (p == nullptr || end == nullptr || p > end) [[unlikely]]
    {
        return false;
    }
    if (n > static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max())) [[unlikely]]
    {
        return false;
    }
    return (end - p) >= static_cast<std::ptrdiff_t>(n);
}

/**
 * @brief Policy-driven wrapper around `wire_has_bytes` to conditionally check buffer bounds.
 *
 * Enables or disables bounds verification on `[p, end)` at compile time based on `Policy::check_bounds`.
 *
 * @tparam Policy Validation policy satisfying `WirePolicy`.
 * @param p    Pointer to the current read/write position in the buffer.
 * @param end  Past-the-end sentinel pointer marking the end of the buffer.
 * @param size Number of bytes required.
 * @return If `Policy::check_bounds` is `true`, returns `true` when `[p, end)` is valid and has at least @p size bytes, and `false` otherwise. 
 * If `Policy::check_bounds` is `false`, unconditionally returns `true`.
 *
 * @see wire_has_bytes, WirePolicy
 */
template <WirePolicy Policy>
[[nodiscard]] inline constexpr bool wire_check_bounds(
    [[maybe_unused]] const std::byte*  p,
    [[maybe_unused]] const std::byte*  end,
    [[maybe_unused]] const std::size_t size) noexcept
{
    if constexpr (Policy::check_bounds)
    {
        return wire_has_bytes(p, end, size);
    }
    else
    {
        return true;
    }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Reads an integral value of the specified endianness from byte stream cursor @p p and advances the cursor by `sizeof(T)` bytes.
 *
 * Follows modern C++ zero-overhead, safe deserialization practices:
 * - **Alignment & strict-aliasing safety**: Copies raw bytes via `std::memcpy` to completely avoid unaligned memory access faults (`SIGBUS`) 
 *   and strict-aliasing undefined behavior (UB); modern optimizing compilers lower this to a single load instruction.
 * - **Compile-time endianness conversion**: Invokes `byte_swap_integral` only when `sizeof(T) > 1` 
 *   and the wire byte order @p Endian differs from the host's `std::endian::native`.
 *
 * @tparam Endian Source byte order of the serialized data (`std::endian::little` or `std::endian::big`).
 * @tparam T An integral or character type satisfying `WireInteger` (size of 1, 2, 4, or 8 bytes, excluding `bool`).
 * @param[in,out] p Reference to the current read cursor; automatically incremented by `sizeof(T)` bytes upon return.
 * @param[out] out Reference to the output variable receiving the decoded value in host byte order.
 *
 * @pre @p p **must** be non-null and point to a buffer with at least `sizeof(T)` readable bytes remaining (verify with `wire_has_bytes` beforehand).
 * @see wire_has_bytes, byte_swap_integral, WireInteger
 *
 * @code{.cpp}
 * const std::byte* p   = buffer.data();
 * const std::byte* end = buffer.data() + buffer.size();
 *
 * uint32_t msg_len = 0;
 * if (wire_has_bytes(p, end, sizeof(msg_len))) {
 *     read_integral<std::endian::big>(p, msg_len); // Reads big-endian uint32_t and advances p by 4
 * }
 * @endcode
 */
template <std::endian Endian, WireInteger T>
inline void read_integral(const std::byte*& p, T& out) noexcept
{
    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    std::memcpy(&out, p, sizeof(T));
    if constexpr (sizeof(T) > 1 && Endian != std::endian::native)
    {
        out = byte_swap_integral(out);
    }
    p += sizeof(T);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Writes a host-endian integral value in the specified target byte order to stream cursor @p p and advances the cursor by `sizeof(T)` bytes.
 *
 * Follows modern C++ zero-overhead, safe serialization practices:
 * - **Alignment & strict-aliasing safety**: Copies raw bytes via `std::memcpy` to completely avoid hardware alignment faults (`SIGBUS`) 
 *   and strict-aliasing undefined behavior (UB) caused by casting unaligned buffer pointers; modern optimizing compilers lower this to a single store instruction.
 * - **Compile-time endianness pruning**: Invokes `byte_swap_integral` only when `sizeof(T) > 1` and the target byte order @p Endian differs from the host's `std::endian::native`.
 *
 * @tparam Endian Target byte order for the serialized stream (`std::endian::little` or `std::endian::big`).
 * @tparam T An integral or character type satisfying `WireInteger` (size of 1, 2, 4, or 8 bytes, excluding `bool`).
 * @param[in,out] p Reference to the current write cursor; automatically incremented by `sizeof(T)` bytes upon return.
 * @param[in] value The host-endian integral value to serialize.
 *
 * @pre @p p **must** be non-null and point to a buffer with at least `sizeof(T)` writable bytes remaining (verify with `wire_has_bytes` beforehand).
 * @see read_integral, wire_has_bytes, byte_swap_integral, WireInteger
 *
 * @code{.cpp}
 * std::array<std::byte, 8> buffer{};
 * std::byte* p         = buffer.data();
 * const std::byte* end = buffer.data() + buffer.size();
 *
 * constexpr uint32_t magic = 0x12345678;
 * if (wire_has_bytes(p, end, sizeof(magic))) {
 *     write_integral<std::endian::big>(p, magic); // Writes big-endian uint32_t and advances p by 4
 * }
 * @endcode
 */
template <std::endian Endian, WireInteger T>
inline void write_integral(std::byte*& p, T value) noexcept
{
    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    if constexpr (sizeof(T) > 1 && Endian != std::endian::native)
    {
        value = byte_swap_integral(value);
    }

    std::memcpy(p, &value, sizeof(T));
    p += sizeof(T);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Codec adapter for nested struct types.
 *
 * Wraps a user-defined struct @p T and its serialization schema (@p ElementSchema)
 * into the standard `TypeCodec` interface, allowing nested sub-structs to be composed
 * as regular fields within outer protocol messages.
 *
 * @tparam T The target struct type.
 * @tparam ElementSchema The schema describing the wire layout of @p T. Must provide a static
 *         constant `size` along with static `deserialize`, `serialize`, and `convert_in_place` methods.
 *
 * @note When using `convert_in_place` to convert a struct directly in memory, @p T must be
 *       tightly packed with no internal or trailing padding (`sizeof(T) == ElementSchema::size`).
 */
template <typename T, typename ElementSchema>
struct StructTypeCodec
{
    /// @brief Total serialized size of the nested struct in bytes (compile-time constant).
    static constexpr std::size_t size = ElementSchema::size;

    /**
     * @brief Deserializes the nested struct @p T from the byte stream `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] value Reference to the destination struct receiving the decoded fields.
     * @return `true` if the buffer has sufficient bytes and deserialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool deserialize(const std::byte*& p, const std::byte* end, T& value) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        return ElementSchema::template deserialize<Policy>(p, end, value);
    }

    /**
     * @brief Serializes the nested struct @p T into the byte stream `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] value Const reference to the source struct to serialize.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity and serialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool serialize(const T& value, std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        return ElementSchema::template serialize<Policy>(value, p, end);
    }

    /**
     * @brief Performs an in-place endianness conversion on the nested struct within `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Cursor pointing to the start of the struct in the buffer; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient bytes and in-place conversion succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }
        return ElementSchema::template convert_in_place<Policy>(p, end);
    }
};

/**
 * @brief Constrains a type to supported built-in wire scalar types.
 *
 * Satisfied when @p T is one of:
 * - A fixed-width integral or character type satisfying `WireInteger` (1, 2, 4, or 8 bytes, excluding `bool`).
 * - An enumeration type whose underlying type satisfies `WireInteger`.
 * - A fixed-width IEEE 754 (IEC 559) floating-point type (`float` or `double`).
 *
 * @tparam T The type to constrain.
 * @see WireInteger, WireFloat
 */
template <typename T>
concept WireBuiltinScalar =
        WireInteger<T> ||
        (std::is_enum_v<T> && WireInteger<std::underlying_type_t<T>>) ||
        ((std::same_as<T, float> || std::same_as<T, double>) && std::numeric_limits<T>::is_iec559);

/**
 * @brief Codec for built-in scalar types (integers, characters, enumerations, and single/double-precision floats).
 *
 * Provides uniform compile-time static serialization, deserialization, and in-place byte-order
 * conversion interfaces for composition within protocol schemas:
 * - **Integers & characters**: Dispatches directly to `read_integral` and `write_integral`.
 * - **Enumerations**: Extracts `std::underlying_type_t<T>` automatically for type-safe encoding and decoding.
 * - **Floating-point types (`float` / `double`)**: Validates IEEE 754 compliance and converts via `std::bit_cast`
 *   to an equal-width unsigned integer for lossless byte-order reversal.
 * - **Memory & alignment safety**: All reads, writes, and in-place conversions operate on raw bytes via
 *   `std::memcpy`. Network buffer cursors (`std::byte*`) frequently sit at unaligned offsets (e.g., a 4-byte
 *   `uint32_t` immediately following a 1-byte header); casting `std::byte*` directly to `uint32_t*` or
 *   `uint64_t*` and dereferencing it causes both unaligned memory accesses (triggering `SIGBUS` hardware faults
 *   on strict-alignment ARM/RISC targets) and C++ strict-aliasing violations (leading to miscompilation under
 *   `-O2`/`-O3`).
 *
 * @tparam T A scalar type satisfying `WireBuiltinScalar`.
 * @tparam Endian Target/source byte order in the wire stream; defaults to network byte order (`std::endian::big`).
 * @see WireBuiltinScalar, read_integral, write_integral, byte_swap_integral
 */
template <WireBuiltinScalar T, std::endian Endian = std::endian::big>
struct BuiltinTypeCodec
{
    /// @brief Fixed wire size of the scalar type in bytes.
    static constexpr std::size_t size = sizeof(T);

    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    /**
     * @brief Deserializes a scalar value @p value from the byte stream `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Current read cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] value Reference to the destination variable receiving the decoded value in host byte order.
     * @return `true` if the buffer has sufficient bytes and deserialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool deserialize(const std::byte*& p, const std::byte* end, T& value) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr (WireInteger<T>)
        {
            read_integral<Endian>(p, value);
            return true;
        }
        else if constexpr (std::is_enum_v<T>)
        {
            using U = std::underlying_type_t<T>;

            U raw {};
            read_integral<Endian>(p, raw);
            value = static_cast<T>(raw);
            return true;
        }
        else if constexpr (std::same_as<T, float> || std::same_as<T, double>)
        {
            using U = FloatBitsTraits<T>::type;
            static_assert(sizeof(T) == sizeof(U));

            U bits {};
            read_integral<Endian>(p, bits);
            value = std::bit_cast<T>(bits);
            return true;
        }
    }

    /**
     * @brief Serializes a host-endian scalar value @p value into the byte stream `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] value The host-endian scalar value to serialize.
     * @param[in,out] p Current write cursor; advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient capacity and serialization succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool serialize(const T& value, std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr (WireInteger<T>)
        {
            write_integral<Endian>(p, value);
            return true;
        }
        else if constexpr (std::is_enum_v<T>)
        {
            using U = std::underlying_type_t<T>;
            write_integral<Endian>(p, static_cast<U>(value));
            return true;
        }
        else if constexpr (std::same_as<T, float> || std::same_as<T, double>)
        {
            using U = FloatBitsTraits<T>::type;
            static_assert(sizeof(T) == sizeof(U));

            write_integral<Endian>(p, std::bit_cast<U>(value));
            return true;
        }
    }

    /**
     * @brief Performs an in-place endianness conversion on the scalar field within `[p, end)`.
     *
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in,out] p Cursor pointing to the start of the field in the buffer (unaligned addresses are permitted);
     *                  advances by `size` bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return `true` if the buffer has sufficient bytes and in-place conversion succeeds; `false` otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr (sizeof(T) > 1 && Endian != std::endian::native)
        {
            // Defer ::type lookup via trait wrappers (std::underlying_type, FloatBitsTraits, std::type_identity)
            // so unselected branches of std::conditional_t do not trigger hard instantiation errors.
            using BitsType = std::conditional_t<std::is_enum_v<T>, std::underlying_type<T>,
                                                std::conditional_t<std::is_floating_point_v<T>, FloatBitsTraits<T>, std::type_identity<T>>>::type;

            /* 以下编译错误，
             * 在编译器处理 std::conditional_t<Cond, A, B> 时，无论条件 Cond 是 true 还是 false，编译器都会同时实例化并检查 A 和 B 两个分支中的类型。这导致了以下两个致命的实例化错误：
                1. 非枚举类型触发 std::underlying_type_t<T> 错误： 
                   当传入的 T 不是枚举（例如 int 或 float）时，编译器依然会去实例化第一个分支的 std::underlying_type_t<T>。由于非枚举类型没有底层类型，直接导致硬编译错误。
                2. 非浮点类型触发 FloatBitsTraits<T>::type 错误： 
                   当传入的 T 不是浮点数（例如 int 或某个 enum）时，内层 std::conditional_t 依然会实例化 typename FloatBitsTraits<T>::type。
                   如果 FloatBitsTraits<T> 的主模板没有定义 ::type（或未特化该类型），同样会触发编译错误。
             */
            //using BitsType = std::conditional_t<
            //    std::is_enum_v<T>,
            //    std::underlying_type_t<T>,
            //    std::conditional_t<std::is_floating_point_v<T>, typename FloatBitsTraits<T>::type, T>>;

            BitsType tmp {};
            std::memcpy(&tmp, p, sizeof(BitsType));
            tmp = byte_swap_integral(tmp);
            std::memcpy(p, &tmp, sizeof(BitsType));
        }

        p += size;
        return true;
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
