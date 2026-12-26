/***************************************************************************************************************************************************************
 * @file    CodeECBasic.hpp 2026-12-19 16:24:32
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once

#include <cstring>
#include <cstdint>
#include <array>
#include <bit>
#include <concepts>
#include <limits>
#include <span>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
enum class FieldKind : uint8_t
{
    Scalar,
    FixedArray,
    FlexibleArray,
    Padding,
    BitsPackForOneByte,
    Union,
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Constrains a type to a fixed-width integer suitable for wire serialization.
 *
 * Ensures that `T` is an integral type (excluding `bool`) with a deterministic
 * byte width of 1, 2, 4, or 8 bytes (e.g., `std::int8_t` through `std::uint64_t`),
 * avoiding platform-dependent sizing ambiguities during binary encoding and decoding.
 *
 * @tparam T The type to check.
 */
/**
 * @brief 将类型约束为适用于二进制协议序列化的定长整数类型。
 *
 * 确保 `T` 为整数类型（排除 `bool`），且具有确定的 1、2、4 或 8 字节宽度
 * （例如 `std::int8_t` 至 `std::uint64_t`），从而在二进制编解码过程中避免
 * 因平台差异导致的类型长度歧义。
 *
 * @tparam T 待检查的类型。
 */
template <typename T>
concept WireInteger = std::integral<T> && !std::same_as<T, bool> && (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8);

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Primary template for extracting class and member types from a pointer-to-member type.
 *
 * Left undefined for non-member-object-pointer types; specialized for valid
 * data member pointers (`Member Class::*`).
 *
 * @tparam T The pointer-to-member type to inspect.
 */
/**
 * @brief 用于从成员指针类型中提取所属类类型与成员类型的主模板。
 *
 * 对于非数据成员指针类型保持未定义；仅针对有效的数据成员指针（`Member Class::*`）提供偏特化实现。
 *
 * @tparam T 待萃取的成员指针类型。
 */
template <typename T>
struct MemberTraits;

/**
 * @brief Partial specialization of @c MemberTraits for non-function data member pointers.
 *
 * Decomposes a pointer-to-data-member type (`Member Class::*`) into its enclosing
 * class type and underlying member value type, excluding pointers to member functions.
 *
 * @tparam Class  The enclosing class or struct type owning the member.
 * @tparam Member The type of the data member (constrained to non-function types).
 */
/**
 * @brief 针对非函数数据成员指针的 @c MemberTraits 偏特化。
 *
 * 将数据成员指针类型（`Member Class::*`）拆解为其所属的类类型与底层成员类型，
 * 并通过约束排除成员函数指针。
 *
 * @tparam Class  拥有该成员的外部类或结构体类型。
 * @tparam Member 数据成员的类型（约束为非函数类型）。
 */
template <typename Class, typename Member> requires (!std::is_function_v<Member>)
struct MemberTraits<Member Class::*>
{
    using class_type  = Class;  ///< The owning class or struct type.
    using member_type = Member; ///< The underlying type of the data member.
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Type trait mapping IEEE 754 floating-point types to unsigned integer types of identical bit-width.
 *
 * Used to reinterpret floating-point bit patterns via `std::bit_cast` so that byte-order
 * swaps and memory reads/writes can be safely performed without violating strict aliasing rules.
 *
 * @tparam T The floating-point type to map (specialized for `float` and `double`).
 */
/**
 * @brief 类型萃取（Type Trait），用于将 IEEE 754 浮点数类型映射到等位宽的无符号整数类型。
 *
 * 配合 `std::bit_cast` 提取或还原浮点数的底层二进制位模式，从而在不违反严格别名规则
 * （Strict Aliasing）的前提下安全地执行字节序翻转与内存读写。
 *
 * @tparam T 待映射的浮点数类型（仅对 `float` 和 `double` 提供特化）。
 */
template <typename T>
struct FloatBitsTraits;
/**
 * @brief Bit-width mapping specialization for single-precision `float` (`float` -> `std::uint32_t`).
 *
 * Enforces IEEE 754 (`is_iec559`) compliance and a 32-bit storage width at compile time.
 */
/**
 * @brief 单精度浮点数 `float` 的位宽映射特化（`float` -> `std::uint32_t`）。
 *
 * 在编译期强制校验 `float` 符合 IEEE 754（`is_iec559`）标准且占用 32 位存储空间。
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
 *
 * Enforces IEEE 754 (`is_iec559`) compliance and a 64-bit storage width at compile time.
 */
/**
 * @brief 双精度浮点数 `double` 的位宽映射特化（`double` -> `std::uint64_t`）。
 *
 * 在编译期强制校验 `double` 符合 IEEE 754（`is_iec559`）标准且占用 64 位存储空间。
 */
template <>
struct FloatBitsTraits<double>
{
    static_assert(std::numeric_limits<double>::is_iec559, "double must follow IEEE 754");
    static_assert(sizeof(double) == sizeof(std::uint64_t));

    using type = std::uint64_t; ///< Corresponding 64-bit unsigned integer type.
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 
/**
 * @brief Primary type trait for inspecting array-like types in binary serialization.
 *
 * Evaluates to `std::false_type` for non-array types. Specialized for `std::array<T, N>`,
 * `const std::array<T, N>`, bounded C-style arrays `T[N]`, and unbounded/flexible
 * C-style arrays `T[]`.
 *
 * @tparam T The type to inspect.
 */
/**
 * @brief 用于在二进制序列化中萃取数组类型信息的主模板（Type Trait）。
 *
 * 对于非数组类型默认继承自 `std::false_type`。针对 `std::array<T, N>`、
 * `const std::array<T, N>`、定长 C 数组 `T[N]` 以及未指定长度的柔性数组 `T[]` 提供了特化。
 *
 * @tparam T 待萃取的目标类型。
 */
template <typename T>
struct ArrayTraits : std::false_type
{
};
/**
 * @brief Specialization of `ArrayTraits` for fixed-size `std::array<T, N>`.
 *
 * @tparam T Element type of the `std::array`.
 * @tparam N Compile-time element count.
 */
/**
 * @brief 定长标准库数组 `std::array<T, N>` 的 `ArrayTraits` 特化。
 *
 * @tparam T 数组元素类型。
 * @tparam N 编译期确定的数组元素个数。
 */
template <typename T, std::size_t N>
struct ArrayTraits<std::array<T, N>> : std::true_type
{
    using value_type = T; ///< Element type of the array.
    static constexpr std::size_t count = N; ///< Compile-time number of elements.
};

/**
 * @brief Specialization of `ArrayTraits` for const-qualified `const std::array<T, N>`.
 *
 * Preserves `const` qualification on `value_type`.
 *
 * @tparam T Element type of the `std::array`.
 * @tparam N Compile-time element count.
 */
/**
 * @brief 常量限定 `const std::array<T, N>` 的 `ArrayTraits` 特化。
 *
 * 在 `value_type` 中保留 `const` 限定符。
 *
 * @tparam T 数组元素类型。
 * @tparam N 编译期确定的数组元素个数。
 */
template <typename T, std::size_t N>
struct ArrayTraits<const std::array<T, N>> : std::true_type
{
    using value_type = const T; ///< Const-qualified element type of the array.
    static constexpr std::size_t count = N;       ///< Compile-time number of elements.
};

/**
 * @brief Specialization of `ArrayTraits` for bounded C-style arrays `T[N]`.
 *
 * @tparam T Element type of the array.
 * @tparam N Compile-time element count.
 */
/**
 * @brief 定长原生 C 数组 `T[N]` 的 `ArrayTraits` 特化。
 *
 * @tparam T 数组元素类型。
 * @tparam N 编译期确定的数组元素个数。
 */
template <typename T, std::size_t N>
struct ArrayTraits<T[N]> : std::true_type
{
    using value_type = T; ///< Element type of the array.
    static constexpr std::size_t count = N; ///< Compile-time number of elements.
};

/**
 * @brief Specialization of `ArrayTraits` for unbounded/flexible C-style arrays `T[]`.
 *
 * Sets `count` to `0` to distinguish variable-length flexible array members from
 * fixed-size arrays at compile time.
 *
 * @tparam T Element type of the flexible array.
 */
/**
 * @brief 无界/柔性 C 数组 `T[]` 的 `ArrayTraits` 特化。
 *
 * 将 `count` 设为 `0`，以便在编译期将其与已知长度的定长数组区分开。
 *
 * @tparam T 柔性数组的元素类型。
 */
template <typename T>
struct ArrayTraits<T[]> : std::true_type
{
    using value_type = T;
    static constexpr std::size_t count = 0;
};
/**
 * @brief Concept matching non-empty fixed-size arrays supported for wire serialization.
 *
 * Strips top-level `const`/`volatile` qualifiers via `std::remove_cv_t` and requires
 * `ArrayTraits<...>::value` to be `true` with a positive compile-time element count (`count > 0`),
 * thereby accepting `std::array<T, N>` (`N > 0`) and `T[N]` (`N > 0`) while excluding
 * zero-length arrays and unbounded flexible arrays `T[]`.
 *
 * @tparam T The candidate type to check.
 */
/**
 * @brief 约束非空定长数组的概念（Concept），用于二进制协议序列化。
 *
 * 先通过 `std::remove_cv_t` 剥离顶层 `const`/`volatile` 限定符，再要求满足 `ArrayTraits`
 * 且编译期元素数量大于 `0`（`count > 0`）。该约束允许非空的 `std::array<T, N>` 和 `T[N]`，
 * 同时排除零长数组及运行期定长的柔性数组 `T[]`。
 *
 * @tparam T 待检查的候选类型。
 */
template <typename T>
concept WireArray = ArrayTraits<std::remove_cv_t<T>>::value && (ArrayTraits<std::remove_cv_t<T>>::count > 0);
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Primary type trait for detecting flexible (variable-length) array member types.
 *
 * Evaluates to `std::false_type` for non-flexible-array types. Specialized for standard C-style
 * unbounded arrays (`T[]`) and compiler-extension zero-length arrays (`T[0]`).
 *
 * @tparam T The type to inspect.
 */
/**
 * @brief 用于检测柔性数组（运行时变长末尾数组）成员的主模板（Type Trait）。
 *
 * 对于非柔性数组类型默认继承自 `std::false_type`。针对标准 C 风格无界数组（`T[]`）
 * 以及编译器扩展的零长数组（`T[0]`）提供了特化。
 *
 * @tparam T 待检测的目标类型。
 */
template <typename T>
struct FlexibleArrayTraits : std::false_type
{
};
/**
 * @brief Specialization of `FlexibleArrayTraits` for unbounded flexible arrays `T[]`.
 *
 * @tparam T Element type of the flexible array.
 */
/**
 * @brief 无界柔性数组 `T[]` 的 `FlexibleArrayTraits` 特化。
 *
 * @tparam T 柔性数组的元素类型。
 */
template <typename T>
struct FlexibleArrayTraits<T[]> : std::true_type
{
    using value_type = T;
};
/**
 * @brief Specialization of `FlexibleArrayTraits` for zero-length arrays `T[0]`.
 *
 * Supports GCC/Clang/MSVC compiler extensions where `T[0]` is used as a trailing
 * flexible array member inside a struct.
 *
 * @tparam T Element type of the zero-length array.
 */
/**
 * @brief 零长数组 `T[0]` 的 `FlexibleArrayTraits` 特化。
 *
 * 兼容 GCC/Clang/MSVC 等编译器扩展语法中以 `T[0]` 作为结构体末尾变长成员的写法。
 *
 * @tparam T 零长数组的元素类型。
 */
template <typename T>
struct FlexibleArrayTraits<T[0]> : std::true_type
{
    using value_type = T;
};
/**
 * @brief Concept matching flexible (runtime-sized trailing) array types.
 *
 * Strips top-level `const`/`volatile` qualifiers via `std::remove_cv_t` and checks
 * whether the resulting type satisfies `FlexibleArrayTraits` (i.e., `T[]` or `T[0]`).
 *
 * @tparam T The candidate type to check.
 */
/**
 * @brief 约束柔性数组（运行时确定长度的末尾数组）类型的概念（Concept）。
 *
 * 先通过 `std::remove_cv_t` 剥离顶层 `const`/`volatile` 限定符，再校验结果类型是否满足
 * `FlexibleArrayTraits`（即 `T[]` 或 `T[0]`）。
 *
 * @tparam T 待检查的候选类型。
 */
template <typename T>
concept FlexibleArray = FlexibleArrayTraits<std::remove_cv_t<T>>::value;

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <typename...>
inline constexpr bool always_false = false;

// 约束非类型模板参数（auto MemberPtr）必须是数据成员指针
template <auto MemberPtr>
concept MemberObjectPointer = std::is_member_object_pointer_v<decltype(MemberPtr)>;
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

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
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
concept BuiltinScalar = WireInteger<T> || (std::is_enum_v<T> && WireInteger<std::underlying_type_t<T>>) ||
((std::same_as<T, float> || std::same_as<T, double>) && std::numeric_limits<T>::is_iec559);

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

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
/**
 * @brief Reverses the byte order of an integral value (1, 2, 4, or 8 bytes).
 *
 * Performs byte-swapping in both compile-time (`constexpr`) and runtime contexts.
 * During constant evaluation (`std::is_constant_evaluated()`), portable bitwise shifts
 * and masks are used; at runtime, platform-specific compiler intrinsics (`_byteswap_*` on MSVC,
 * `__builtin_bswap*` on GCC/Clang) are invoked for optimal hardware instruction generation.
 *
 * Internally casts @p val to its unsigned counterpart (`std::make_unsigned_t<T>`) before
 * shifting to avoid undefined behavior with signed arithmetic. For 1-byte types, the input
 * is returned unchanged.
 *
 * @tparam T   The integral type to byte-swap (must satisfy `WireInteger`).
 * @param[in]  val The input integer value.
 * @return The value with its byte order reversed.
 */
/**
 * @brief 翻转整数值的字节序（支持 1、2、4 或 8 字节整型）。
 *
 * 同时支持编译期常量求值（`constexpr`）和运行期高效执行：
 * - 编译期（`std::is_constant_evaluated()`）：使用可移植的无符号位掩码与移位运算；
 * - 运行期：调用平台编译器内建指令（MSVC 下为 `_byteswap_*`，GCC/Clang 下为 `__builtin_bswap*`）以生成最优硬件指令（如 `bswap`）。
 *
 * 实现内部先将 @p val 转换为对应的无符号类型（`std::make_unsigned_t<T>`）再进行位运算，
 * 避免有符号整数移位引发的未定义行为（UB）。对于单字节整数（`sizeof(T) == 1`），直接原样返回。
 *
 * @tparam T   待翻转字节序的整数类型（需满足 `WireInteger` 约束）。
 * @param[in]  val 输入的整数值。
 * @return 字节序翻转后的整数值。
 */
template <WireInteger T>
[[nodiscard]] inline constexpr T byte_swap_integral(T val) noexcept
{
    using U = std::make_unsigned_t<T>;
    U uval = static_cast<U>(val);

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
 * @brief Checks whether a byte span has a valid data pointer and at least @p n bytes remaining.
 *
 * Validates that the underlying pointer of @p sp is non-null, ensures the requested
 * byte count @p n does not exceed `std::ptrdiff_t` maximum (to prevent signed pointer-offset
 * overflow), and verifies that the span contains at least @p n bytes.
 *
 * @param sp A non-owning view over a contiguous sequence of read-only bytes.
 * @param n  The minimum number of bytes required.
 * @return `true` if @p sp has a non-null pointer, @p n is within valid pointer-difference bounds,
 *         and `sp.size_bytes() >= n`; `false` otherwise.
 * @note This function is `noexcept` and never throws exceptions.
 */

/**
 * @brief 检查字节视图是否拥有有效的数据指针，且至少包含 @p n 个可用字节。
 *
 * 该函数会依次校验：
 * 1. @p sp 的底层数据指针不为 `nullptr`；
 * 2. 请求的字节数 @p n 未超过 `std::ptrdiff_t` 的最大值（防止后续有符号指针偏移计算溢出）；
 * 3. 视图的剩余字节数（`sp.size_bytes()`）不少于 @p n。
 *
 * @param sp 指向只读连续字节序列的非拥有式视图（`std::span`）。
 * @param n  所需的最小字节数。
 * @return 若 @p sp 指针有效、@p n 未超出指针差值上限且 `sp.size_bytes() >= n`，则返回 `true`；否则返回 `false`。
 * @note 该函数声明为 `noexcept`，保证不会抛出任何异常。
 */
inline bool wire_has_bytes(std::span<const std::byte> sp, const std::size_t n) noexcept
{
    if (sp.data() == nullptr) [[unlikely]]
    {
        return false;
    }

    if (n > static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max())) [[unlikely]]
    {
        return false;
    }
    return sp.size_bytes() >= n;
}


/**
 * @brief Conditionally validates whether a byte span has at least @p size bytes based on @p Policy.
 *
 * Evaluates `Policy::check_bounds` at compile time (`if constexpr`). When bounds checking is
 * enabled, it delegates validation to `wire_has_bytes(sp, size)`; when disabled (e.g., under an
 * unchecked policy), it becomes a compile-time no-op that unconditionally returns `true`.
 *
 * @tparam Policy A policy type satisfying the `WirePolicy` concept, exposing a `static constexpr bool check_bounds` flag.
 * @param sp   A non-owning view over a contiguous sequence of read-only bytes.
 * @param size The minimum number of bytes required.
 * @return `true` if `Policy::check_bounds` is `false`, or if `wire_has_bytes(sp, size)` succeeds;
 *         `false` otherwise.
 * @note This function is `constexpr` and `noexcept`, incurring zero runtime overhead when bounds checking is disabled.
 * @see wire_has_bytes
 */
/**
 * @brief 根据校验策略 @p Policy 在编译期决定是否检查字节视图至少包含 @p size 个字节。
 *
 * 通过 `if constexpr` 在编译期评估 `Policy::check_bounds`：
 * - 当开启边界检查时，调用 `wire_has_bytes(sp, size)` 执行实际的指针与长度校验；
 * - 当关闭边界检查时（例如无检查策略），函数在编译期直接折叠为无操作并恒返回 `true`。
 *
 * @tparam Policy 满足 `WirePolicy` 概念的策略类型，需提供 `static constexpr bool check_bounds` 常量。
 * @param sp   指向只读连续字节序列的非拥有式视图（`std::span`）。
 * @param size 所需的最小字节数。
 * @return 若 `Policy::check_bounds` 为 `false`，或 `wire_has_bytes(sp, size)` 校验通过，则返回 `true`；否则返回 `false`。
 * @note 该函数声明为 `constexpr` 且 `noexcept`，在关闭边界检查时零运行时开销。
 * @see wire_has_bytes
 */
template <WirePolicy Policy>
inline constexpr bool wire_check_bounds([[maybe_unused]] std::span<const std::byte> sp, [[maybe_unused]] const std::size_t size) noexcept
{
    if constexpr (Policy::check_bounds)
    {
        return wire_has_bytes(sp, size);
    }
    else
    {
        return true;
    }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Reads an integral value from a byte span with compile-time endianness conversion.
 *
 * Copies `sizeof(T)` bytes from the beginning of @p sp via `std::memcpy`, converts the byte order
 * from @p Endian to host native endianness when necessary, and advances @p sp by `sizeof(T)` bytes.
 *
 * @tparam Endian Source wire byte order (`std::endian::big` or `std::endian::little`).
 * @tparam T      The integral type to read (must satisfy `WireInteger`).
 * @param[in,out] sp  Source byte span; advanced past the read bytes upon completion.
 * @param[out]    out Output variable to store the decoded integral value.
 *
 * @pre `sp.size() >= sizeof(T)`. This low-level primitive performs no bounds checking;
 *      callers must ensure sufficient buffer capacity beforehand.
 */
/**
 * @brief 从字节视图中读取一个整数，并在编译期按需执行字节序转换。
 *
 * 通过 `std::memcpy` 从 @p sp 起始位置拷贝 `sizeof(T)` 字节，若 @p Endian 与本机字节序不一致且
 * `sizeof(T) > 1` 则执行字节序翻转，随后将 @p sp 向后推进 `sizeof(T)` 字节。
 *
 * @tparam Endian 输入数据流的源字节序（`std::endian::big` 或 `std::endian::little`）。
 * @tparam T      待读取的整数类型（需满足 `WireInteger` 约束）。
 * @param[in,out] sp  只读字节流视图；读取完成后自动向后偏移 `sizeof(T)` 字节。
 * @param[out]    out 用于接收解码结果的整数引用。
 *
 * @pre `sp.size() >= sizeof(T)`。此底层原语不执行边界检查，调用方必须在调用前确保缓冲区长度充足。
 */
template <std::endian Endian, WireInteger T>
inline void read_integral_from_memory(std::span<const std::byte>& sp, T& out) noexcept
{
    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    std::memcpy(&out, sp.data(), sizeof(T));
    if constexpr (sizeof(T) > 1 && Endian != std::endian::native)
    {
        out = byte_swap_integral(out);
    }
    sp = sp.subspan(sizeof(T));
}
/**
 * @brief Writes an integral value into a byte span with compile-time endianness conversion.
 *
 * Converts @p value from host native endianness to @p Endian when necessary, copies `sizeof(T)`
 * bytes into the beginning of @p sp via `std::memcpy`, and advances @p sp by `sizeof(T)` bytes.
 *
 * @tparam Endian Target wire byte order (`std::endian::big` or `std::endian::little`).
 * @tparam T      The integral type to write (must satisfy `WireInteger`).
 * @param[in]     value The integral value to encode.
 * @param[in,out] sp    Destination byte span; advanced past the written bytes upon completion.
 *
 * @pre `sp.size() >= sizeof(T)`. This low-level primitive performs no bounds checking;
 *      callers must ensure sufficient buffer capacity beforehand.
 */
/**
 * @brief 将一个整数写入字节视图，并在编译期按需执行字节序转换。
 *
 * 若 @p Endian 与本机字节序不一致且 `sizeof(T) > 1`，先将 @p value 转换为目标字节序，
 * 再通过 `std::memcpy` 写入 @p sp 起始位置，随后将 @p sp 向后推进 `sizeof(T)` 字节。
 *
 * @tparam Endian 目标输出流字节序（`std::endian::big` 或 `std::endian::little`）。
 * @tparam T      待写入的整数类型（需满足 `WireInteger` 约束）。
 * @param[in]     value 待编码的整数值。
 * @param[in,out] sp    可写字节流视图；写入完成后自动向后偏移 `sizeof(T)` 字节。
 *
 * @pre `sp.size() >= sizeof(T)`。此底层原语不执行边界检查，调用方必须在调用前确保缓冲区剩余容量充足。
 */
template <std::endian Endian, WireInteger T>
inline void write_integral_to_memory(T value, std::span<std::byte>& sp) noexcept
{
    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    if constexpr (sizeof(T) > 1 && Endian != std::endian::native)
    {
        value = byte_swap_integral(value);
    }

    std::memcpy(sp.data(), &value, sizeof(T));
    sp = sp.subspan(sizeof(T));
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Binary codec for built-in scalar types with compile-time endianness conversion.
 *
 * Supports serialization and deserialization of integers (`WireInteger`), enumerations,
 * and IEEE 754 floating-point types (`float`, `double`). Automatically handles byte-order
 * conversion between host native endianness and the specified wire endianness.
 *
 * @tparam T      The built-in scalar type to encode or decode (must satisfy `BuiltinScalar`).
 * @tparam Endian Target wire byte order (`std::endian::big` or `std::endian::little`).
 *                Defaults to `std::endian::big` (network byte order).
 */

/**
 * @brief 内置标量类型的二进制编解码器，支持编译期指定字节序转换。
 *
 * 支持整数（`WireInteger`）、枚举（`enum`）以及 IEEE 754 浮点数（`float`、`double`）的
 * 序列化与反序列化，自动处理本机字节序与目标网络/协议字节序之间的转换。
 *
 * @tparam T      待编解码的内置标量类型（需满足 `BuiltinScalar` 约束）。
 * @tparam Endian 目标字节序（`std::endian::big` 或 `std::endian::little`），
 *                默认为大端序 `std::endian::big`（网络字节序）。
 */
template <BuiltinScalar T, std::endian Endian = std::endian::big>
struct BuiltinTypeCodec
{
    /// @brief Fixed wire size of the scalar type in bytes.
    static constexpr std::size_t size = sizeof(T);

    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    /**
     * @brief Deserializes a scalar value from a read-only byte span.
     *
     * Validates available buffer capacity according to @p Policy, reads `size` bytes,
     * performs endianness conversion if necessary, and advances @p sp past the consumed bytes.
     *
     * @tparam Policy Validation policy controlling bounds checks (defaults to `CheckedPolicy`).
     * @param[in,out] sp    Source byte span; advanced by `size` bytes upon success.
     * @param[out]    value Output variable to store the decoded scalar value.
     * @return `true` if deserialization succeeds; `false` if bounds checking fails.
     */
    /**
     * @brief 从只读字节视图（`std::span`）中反序列化一个标量值。
     *
     * 根据 @p Policy 检查缓冲区剩余空间，读取 `size` 字节并按 @p Endian 转换字节序，
     * 成功后会将 @p sp 向后推进 `size` 字节。
     *
     * @tparam Policy 边界校验策略（默认为 `CheckedPolicy`）。
     * @param[in,out] sp    输入字节流视图；读取成功后自动向后偏移 `size` 字节。
     * @param[out]    value 用于接收解码结果的标量引用。
     * @return 反序列化成功返回 `true`；若缓冲区空间不足（边界检查失败）则返回 `false`。
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool deserialize(std::span<const std::byte>& sp, T& value) noexcept
    {
        if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr (WireInteger<T>)
        {
            read_integral_from_memory<Endian>(sp, value);
            return true;
        }
        else if constexpr (std::is_enum_v<T>)
        {
            using U = std::underlying_type_t<T>;

            U raw {};
            read_integral_from_memory<Endian>(sp, raw);
            value = static_cast<T>(raw);
            return true;
        }
        else if constexpr (std::same_as<T, float> || std::same_as<T, double>)
        {
            using U = FloatBitsTraits<T>::type;
            static_assert(sizeof(T) == sizeof(U));

            U bits {};
            read_integral_from_memory<Endian>(sp, bits);
            value = std::bit_cast<T>(bits);
            return true;
        }
        else
        {
            // 只有当真正实例化到这个不可达分支时，才会触发编译失败
            static_assert(always_false<T>, "Unsupported type for serialize!");
            return true;
        }
    }

    /**
     * @brief Serializes a scalar value into a writable byte span.
     *
     * Validates available buffer capacity according to @p Policy, converts @p value
     * to the target @p Endian byte order, writes `size` bytes, and advances @p sp.
     *
     * @tparam Policy Validation policy controlling bounds checks (defaults to `CheckedPolicy`).
     * @param[in]     value The scalar value to serialize.
     * @param[in,out] sp    Destination byte span; advanced by `size` bytes upon success.
     * @return `true` if serialization succeeds; `false` if bounds checking fails.
     */
    /**
     * @brief 将一个标量值序列化写入可写字节视图（`std::span`）。
     *
     * 根据 @p Policy 检查目标缓冲区剩余容量，将 @p value 转换为 @p Endian 字节序后
     * 写入 `size` 字节，成功后会将 @p sp 向后推进 `size` 字节。
     *
     * @tparam Policy 边界校验策略（默认为 `CheckedPolicy`）。
     * @param[in]     value 待序列化的标量值。
     * @param[in,out] sp    输出字节流视图；写入成功后自动向后偏移 `size` 字节。
     * @return 序列化成功返回 `true`；若缓冲区空间不足（边界检查失败）则返回 `false`。
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool serialize(const T& value, std::span<std::byte>& sp) noexcept
    {
        if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        {
            return false;
        }

        if constexpr (WireInteger<T>)
        {
            write_integral_to_memory<Endian>(value, sp);
            return true;
        }
        else if constexpr (std::is_enum_v<T>)
        {
            using U = std::underlying_type_t<T>;
            write_integral_to_memory<Endian>(static_cast<U>(value), sp);
            return true;
        }
        else if constexpr (std::same_as<T, float> || std::same_as<T, double>)
        {
            using U = FloatBitsTraits<T>::type;
            static_assert(sizeof(T) == sizeof(U));

            write_integral_to_memory<Endian>(std::bit_cast<U>(value), sp);
            return true;
        }
        else
        {
            // 只有当真正实例化到这个不可达分支时，才会触发编译失败
            static_assert(always_false<T>, "Unsupported type for serialize!");
            return true;
        }
    }
};

/**
 * @brief Binary codec adapter for nested or user-defined struct types.
 *
 * Bridges a struct type @p T with its declarative serialization schema @p ElementSchema,
 * providing a uniform codec interface (`size`, `deserialize`, and `serialize`) compatible
 * with array and container field descriptors.
 *
 * @tparam T             The target struct or composite type to encode or decode.
 * @tparam ElementSchema The schema type defining the wire layout (`size`) and
 *                       `deserialize`/`serialize` operations for @p T.
 */
/**
 * @brief 嵌套结构体或自定义复合类型的二进制编解码适配器。
 *
 * 将目标结构体类型 @p T 与其声明式序列化协议描述 @p ElementSchema 绑定，
 * 提供统一的编解码接口（`size`、`deserialize` 和 `serialize`），
 * 以便与数组、容器或联合体（Union）等字段描述符无缝组合。
 *
 * @tparam T             待编解码的目标结构体或复合类型。
 * @tparam ElementSchema 描述 @p T 二进制布局（`size`）及编解码逻辑的 Schema 类型。
 */
template <typename T, typename ElementSchema>
struct StructTypeCodec
{
    static_assert(!ElementSchema::has_variable_array, "Nested schemas must have a fixed wire size");


    /// @brief Total serialized size of the nested struct in bytes (compile-time constant).
    static constexpr std::size_t size = ElementSchema::size;
    /**
     * @brief Deserializes a struct instance from a read-only byte span.
     *
     * Performs an upfront buffer bounds check for `size` bytes according to @p Policy,
     * then delegates field-by-field decoding to `ElementSchema::deserialize`.
     *
     * @tparam Policy Validation policy controlling bounds checks (defaults to `CheckedPolicy`).
     * @param[in,out] sp    Source byte span; advanced past the decoded struct upon success.
     * @param[out]    value Output struct instance to populate.
     * @return `true` if bounds checking and schema deserialization both succeed; `false` otherwise.
     */
    /**
     * @brief 从只读字节视图（`std::span`）中反序列化一个结构体实例。
     *
     * 首先根据 @p Policy 对整个结构体的 `size` 字节进行前置边界检查，
     * 随后委托 `ElementSchema::deserialize` 完成各字段的解码与游标推进。
     *
     * @tparam Policy 边界校验策略（默认为 `CheckedPolicy`）。
     * @param[in,out] sp    输入字节流视图；解码成功后自动向后偏移 `size` 字节。
     * @param[out]    value 用于接收解码结果的结构体实例引用。
     * @return 边界检查与 Schema 反序列化均成功时返回 `true`；否则返回 `false`。
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool deserialize(std::span<const std::byte>& sp, T& value) noexcept
    {
        return ElementSchema::template deserialize<Policy>(sp, value);
    }

    /**
     * @brief Serializes a struct instance into a writable byte span.
     *
     * Performs an upfront buffer capacity check for `size` bytes according to @p Policy,
     * then delegates field-by-field encoding to `ElementSchema::serialize`.
     *
     * @tparam Policy Validation policy controlling bounds checks (defaults to `CheckedPolicy`).
     * @param[in]     value The struct instance to serialize.
     * @param[in,out] sp    Destination byte span; advanced past the encoded struct upon success.
     * @return `true` if bounds checking and schema serialization both succeed; `false` otherwise.
     */
    /**
     * @brief 将一个结构体实例序列化写入可写字节视图（`std::span`）。
     *
     * 首先根据 @p Policy 对目标缓冲区的 `size` 字节容量进行前置检查，
     * 随后委托 `ElementSchema::serialize` 完成各字段的编码与游标推进。
     *
     * @tparam Policy 边界校验策略（默认为 `CheckedPolicy`）。
     * @param[in]     value 待序列化的结构体实例。
     * @param[in,out] sp    输出字节流视图；编码成功后自动向后偏移 `size` 字节。
     * @return 边界检查与 Schema 序列化均成功时返回 `true`；否则返回 `false`。
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool serialize(const T& value, std::span<std::byte>& sp) noexcept
    {
        return ElementSchema::template serialize<Policy>(value, sp);
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
