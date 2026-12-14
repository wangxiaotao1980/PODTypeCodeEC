/***************************************************************************************************************************************************************
 * @file    PODTypeCodeEC.hpp 2022-07-24 12:43:59
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once

#include <array>       // std::array
#include <bit>         // std::endian
#include <concepts>    // std::integral<>,std::same_as<>
#include <cstring>     // std::memcpy
#include <limits>
#include <type_traits> // std::make_unsigned_t<>, std::is_constant_evaluated()
#include <functional>
#include <span>
#include <stdexcept>
#include <tuple>
#include <vector>
#include <cstdint>
#include <memory>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <typename T>
concept WireInteger = std::integral<T> && !std::same_as<T, bool> && (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8);

/**
 * @brief 成员指针类型萃取器主模板（未定义，仅匹配有效成员指针的偏特化）。
 * @tparam T 待萃取的类型。
 */
template <typename T>
struct MemberTraits;

/**
 * @brief 成员变量指针类型萃取偏特化。
 *
 * 从指向类成员的指针类型 `Member Class::*` 中提取所属的类类型与成员变量类型。
 * 常用于构建声明式结构体字段反射描述符或序列化器。
 *
 * @tparam Class 成员变量所属的类或结构体类型。
 * @tparam Member 成员变量的类型（已排除成员函数类型）。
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
    using class_type = Class;  ///< 成员所属的类类型
    using member_type = Member; ///< 成员变量的数据类型
};

/// @brief 获取成员指针所属类类型的便捷别名。
template <typename T>
using member_class_t = MemberTraits<std::remove_cvref_t<T>>::class_type;

/// @brief 获取成员指针对应成员类型的便捷别名。
template <typename T>
using member_value_t = MemberTraits<std::remove_cvref_t<T>>::member_type;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//

/**
 * @brief 浮点数与等位宽无符号整数的映射萃取器主模板。
 *
 * 仅对符合 IEEE 754（IEC 559）标准的定长浮点类型（`float`、`double`）提供特化，
 * 排除平台位宽不一致的 `long double`。常用于配合 `std::bit_cast` 进行浮点数字节序转换与二进制序列化。
 *
 * @tparam T 待萃取的浮点类型。
 */
template <typename T>
struct FloatBitsTraits;

/**
 * @brief 单精度浮点数（`float` -> `std::uint32_t`）的位宽映射特化。
 */
template <>
struct FloatBitsTraits<float>
{
    static_assert(std::numeric_limits<float>::is_iec559, "float must follow IEEE 754");
    static_assert(sizeof(float) == sizeof(std::uint32_t));

    using type = std::uint32_t; ///< 对应的 32 位无符号整数类型
};

/**
 * @brief 双精度浮点数（`double` -> `std::uint64_t`）的位宽映射特化。
 */
template <>
struct FloatBitsTraits<double>
{
    static_assert(std::numeric_limits<double>::is_iec559, "double must follow IEEE 754");
    static_assert(sizeof(double) == sizeof(std::uint64_t));

    using type = std::uint64_t; ///< 对应的 64 位无符号整数类型
};

/// @brief 获取浮点数对应无符号整数类型的便捷别名（自动去除 cv 限定符）。
template <typename T>
using float_bits_t = FloatBitsTraits<std::remove_cv_t<T>>::type;

/// @brief 约束类型为受支持的定长网络浮点类型（`float` 或 `double`）。
template <typename T>
concept WireFloat = requires
{
    typename FloatBitsTraits<std::remove_cv_t<T>>::type;
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 定长数组类型萃取器主模板（未定义，仅匹配有效定长数组类型）。
 *
 * 统一提取 C 风格原生定长数组 `T[N]` 与 `std::array<T, N>` 的元素类型及元素数量，
 * 便于序列化框架以统一方式处理定长数组字段。
 *
 * @tparam T 待萃取的类型。
 */
template <typename T>
struct ArrayTraits;

/**
 * @brief `std::array<T, N>` 的类型萃取偏特化。
 * @tparam T 数组元素类型。
 * @tparam N 编译期数组元素个数。
 */
template <typename T, std::size_t N>
struct ArrayTraits<std::array<T, N>>
{
    using value_type = T; ///< 数组元素类型
    static constexpr std::size_t count = N; ///< 编译期元素个数
};

/**
 * @brief `const std::array<T, N>` 的类型萃取偏特化（保留元素常量性）。
 * @tparam T 数组元素类型。
 * @tparam N 编译期数组元素个数。
 */
template <typename T, std::size_t N>
struct ArrayTraits<const std::array<T, N>>
{
    using value_type = const T;             ///< 带 const 修饰的元素类型
    static constexpr std::size_t count = N; ///< 编译期元素个数
};

/**
 * @brief C 风格定长原生数组 `T[N]` 的类型萃取偏特化。
 * @tparam T 数组元素类型（若原数组为 `const U[N]`，则 `T` 自动推导为 `const U`）。
 * @tparam N 编译期数组元素个数。
 */
template <typename T, std::size_t N>
struct ArrayTraits<T[N]>
{
    using value_type = T; ///< 数组元素类型
    static constexpr std::size_t count = N; ///< 编译期元素个数
};

/// @brief 约束类型为受支持的定长数组（`std::array<T, N>` 或 `T[N]`，自动忽略顶层引用/cv）。
template <typename T>
concept WireArray = requires
{
    typename ArrayTraits<std::remove_cvref_t<T>>::value_type;
    {
        ArrayTraits<std::remove_cvref_t<T>>::count
    } -> std::convertible_to<std::size_t>;
};

// 获取定长数组成员的元素类
template <auto MemberPtr>
using array_element_type_t = ArrayTraits<typename MemberTraits<decltype(MemberPtr)>::member_type>::value_type;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief 判断类型 `T` 是否为编译期定长数组（主模板，默认继承 `std::false_type`）。
 *
 * 支持识别 `std::array<T, N>` 与 C 风格定长原生数组 `T[N]`，
 * 排除指针（`T*`）、动态容器（`std::vector`）以及无界不完整数组（`T[]`）。
 *
 * @tparam T 待检测的类型。
 */
template <typename T>
struct IsFixedArray : std::false_type
{
};

/**
 * @brief `std::array<T, N>` 的定长数组特征特化。
 */
template <typename T, std::size_t N>
struct IsFixedArray<std::array<T, N>> : std::true_type
{
};

/**
 * @brief C 风格定长原生数组 `T[N]` 的定长数组特征特化。
 */
template <typename T, std::size_t N>
struct IsFixedArray<T[N]> : std::true_type
{
};

/**
 * @brief 编译期判断类型 `T`（忽略顶层 const/volatile 修饰）是否为定长数组的便捷变量模板。
 * @tparam T 待检测的类型。
 */
template <typename T>
inline constexpr bool is_fixed_array_v = IsFixedArray<std::remove_cv_t<T>>::value;

/**
 * @brief 约束类型为定长数组（支持 `std::array<T, N>` 与 `T[N]`）。
 */
template <typename T>
concept FixedArray = is_fixed_array_v<T>;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief 编译期判断字段描述符 `T` 是否为变长数组字段（主模板，默认继承 `std::false_type`）。
 *
 * 通过检测 `T::is_variable_array` 是否为合法的编译期布尔常量，区分普通定长字段与尾部柔性变长数组字段。
 * 外层 Schema 可据此执行静态结构校验（例如强制要求变长数组只能作为最后一个字段，且禁止嵌套在定长结构体中）。
 *
 * @tparam T 待检测的字段描述符类型。
 */
template <typename T>
struct is_variable_array_field : std::false_type
{
};

/**
 * @brief 变长数组字段特征偏特化（仅当 `T::is_variable_array` 为合法编译期常量表达式时匹配）。
 * @tparam T 声明了 `is_variable_array` 静态成员的字段描述符类型。
 */
template <typename T>
    requires requires { typename std::bool_constant<static_cast<bool>(T::is_variable_array)>; }
struct is_variable_array_field<T>
    : std::bool_constant<static_cast<bool>(T::is_variable_array)>
{
};

/**
 * @brief 编译期判断字段描述符 `T`（自动忽略顶层 const/volatile）是否为变长数组字段的便捷变量模板。
 * @tparam T 待检测的字段描述符类型。
 */
template <typename T>
inline constexpr bool is_variable_array_field_v = is_variable_array_field<std::remove_cv_t<T>>::value;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
#if !defined(NDEBUG) && !defined(_DEBUG)
#define _DEBUG
#endif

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
 * constexpr uint16_t a = byte_swap_integral(uint16_t{0x0001});     // 0x0100
 * constexpr uint64_t b = byte_swap_integral(uint64_t{0x12345678}); // 0x7856341200000000ULL
 * @endcode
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
 * @brief 在原地（In-place）将指针指向的整数转换为指定的目标字节序。
 *
 * 比较目标字节序 `TargetEndian` 与当前编译平台的本地字节序 `std::endian::native`：
 * - 当两者**不一致**且类型位宽大于 1 字节时，调用 `byte_swap_integral` 原地翻转 `*ptr` 的字节序；
 * - 当两者**一致**或类型为 1 字节时，通过 `if constexpr` 在编译期裁剪为空操作（零运行期开销）。
 *
 * @tparam TargetEndian 目标字节序（仅支持 `std::endian::little` 或 `std::endian::big`）。
 * @tparam T 满足 `WireInteger` 约束的整数或字符类型（位宽为 1、2、4 或 8 字节，且排除 `bool`）。
 * @param[in,out] ptr 指向待转换整数对象的非空指针，函数执行后将直接修改其指向的值。
 *
 * @pre `ptr` 必须为有效且非空的指针（`ptr != nullptr`），且满足类型 `T` 的自然内存对齐要求。
 * @warning 严禁将未对齐的原始网络字节缓冲区地址直接强转为 `T*` 传入，否则在严格对齐架构上可能引发硬件总线错误（SIGBUS）或违反 Strict Aliasing 规则。
 * @see byte_swap_integral, WireInteger
 *
 * @code{.cpp}
 * uint32_t length = 0x12345678;
 * convert_endian_inplace<std::endian::big>(&length); // 小端主机上原地变为 0x78563412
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
 * @brief 安全检查内存缓冲区区间 `[p, end)` 内是否包含至少 `n` 个可用字节。
 *
 * 用于二进制网络协议解析时的前置边界校验，防御恶意伪造超大长度字段引发的缓冲区越界读取：
 * - **空指针与指针反转防护**：当 `p == nullptr`、`end == nullptr` 或 `p > end` 时安全返回 `false`。
 * - **有符号溢出防护**：先校验 `n` 是否超过 `std::ptrdiff_t` 最大值，防止恶意超大 `n`（如 `SIZE_MAX`）在转换为有符号差值后变成负数从而绕过长度检查。
 * - **无指针算术越界**：使用 `end - p` 计算剩余容量，避免 `p + n` 指针加法越界引发的未定义行为（UB）。
 *
 * @param p 当前读取/写入位置的起始指针。
 * @param end 缓冲区末尾的哨兵指针（即最后一个有效字节的下一个地址，Past-the-end）。
 * @param n 期望读取或写入的字节数。
 * @return bool 若缓冲区区间 `[p, end)` 有效且剩余字节数不少于 `n`，返回 `true`；否则返回 `false`。
 *
 * @pre 若 `p` 和 `end` 均非空，两者必须指向同一连续内存缓冲区（或其末尾后一位置）。
 * @note 建议配合 `[[nodiscard]]` 强制检查返回值；若上层接口允许，也可优先考虑使用 `std::span<const std::byte>`。
 *
 * @code{.cpp}
 * std::array<std::byte, 8> buffer{};
 * const std::byte* p   = buffer.data();
 * const std::byte* end = buffer.data() + buffer.size();
 *
 * if (wire_has_bytes(p, end, sizeof(uint32_t))) {
 *     // 安全读取 4 字节...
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

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief 从字节流游标 `p` 处按指定字节序读取一个整数，并将游标向前推进 `sizeof(T)` 字节。
 *
 * 采用现代 C++ 零开销安全反序列化实践：
 * - **内存对齐与别名安全**：内部通过 `std::memcpy` 拷贝字节，彻底规避非对齐内存访问引发的硬件异常（SIGBUS）以及违反 Strict Aliasing 规则的未定义行为（UB）；在主流编译器优化下会被内联为单条加载指令。
 * - **编译期字节序转换**：仅当 `sizeof(T) > 1` 且源字节序 `Endian` 与当前主机字节序 `std::endian::native` 不一致时，才调用 `byte_swap_integral` 进行翻转。
 *
 * @tparam Endian 字节流中数据的源字节序（仅支持 `std::endian::little` 或 `std::endian::big`）。
 * @tparam T 满足 `WireInteger` 约束的整数或字符类型（位宽为 1、2、4 或 8 字节，且排除 `bool`）。
 * @param[in,out] p 指向当前读取位置的字节指针引用；函数返回时将自动向后偏移 `sizeof(T)` 字节。
 * @param[out] out 用于接收解码后主机字节序结果的变量引用。
 *
 * @pre 调用前**必须**确保 `p != nullptr`，且从 `p` 开始至少有 `sizeof(T)` 个可读字节（建议先调用 `wire_has_bytes` 校验）。
 * @see wire_has_bytes, byte_swap_integral, WireInteger
 *
 * @code{.cpp}
 * const std::byte* p   = buffer.data();
 * const std::byte* end = buffer.data() + buffer.size();
 *
 * uint32_t msg_len = 0;
 * if (wire_has_bytes(p, end, sizeof(msg_len))) {
 *     read_integral<std::endian::big>(p, msg_len); // 读取大端整数，同时 p 自动 +4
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
 * @brief 将主机字节序整数按指定目标字节序写入字节流游标 `p`，并将游标向前推进 `sizeof(T)` 字节。
 *
 * 采用现代 C++ 零开销安全序列化实践：
 * - **内存对齐与别名安全**：内部通过 `std::memcpy` 写入字节，彻底规避非对齐缓冲区指针强转引发的硬件异常（SIGBUS）及 Strict Aliasing 未定义行为；编译器优化下会被内联为单条存储指令。
 * - **编译期字节序裁剪**：仅当 `sizeof(T) > 1` 且目标字节序 `Endian` 与当前主机字节序 `std::endian::native` 不一致时，才调用 `byte_swap_integral` 进行翻转。
 *
 * @tparam Endian 写入字节流的目标字节序（仅支持 `std::endian::little` 或 `std::endian::big`）。
 * @tparam T 满足 `WireInteger` 约束的整数或字符类型（位宽为 1、2、4 或 8 字节，且排除 `bool`）。
 * @param[in,out] p 指向当前写入位置的字节指针引用；函数返回时将自动向后偏移 `sizeof(T)` 字节。
 * @param[in] value 待序列化的主机字节序整数值。
 *
 * @pre 调用前**必须**确保 `p != nullptr`，且从 `p` 开始至少有 `sizeof(T)` 个可写字节（建议先调用 `wire_has_bytes` 校验）。
 * @see read_integral, wire_has_bytes, byte_swap_integral, WireInteger
 *
 * @code{.cpp}
 * std::array<std::byte, 8> buffer{};
 * std::byte* p         = buffer.data();
 * const std::byte* end = buffer.data() + buffer.size();
 *
 * constexpr uint32_t magic = 0x12345678;
 * if (wire_has_bytes(p, end, sizeof(magic))) {
 *     write_integral<std::endian::big>(p, magic); // 按大端序写入，同时 p 自动 +4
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
// 生产环境网络解析建议始终开启边界校验；若确定外层已做整包校验，可通过定义 WIRE_DISABLE_RUNTIME_BOUNDS_CHECK 关闭
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
#define WIRE_HAS_BYTES(p, end, size)                          \
    do                                                        \
    {                                                         \
        if (!wire_has_bytes((p), (end), (size))) [[unlikely]] \
        {                                                     \
            return false;                                     \
        }                                                     \
    } while (false)
#else
#define WIRE_HAS_BYTES(p, end, size) ((void)0)
#endif
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 嵌套结构体类型编解码适配器。
 *
 * 将自定义结构体 `T` 及其协议描述 Schema（`ElementSchema`）包装为标准的 TypeCodec 接口，
 * 使嵌套子结构体能够作为普通字段组合进更外层的协议消息中。
 *
 * @tparam T 目标结构体类型。
 * @tparam ElementSchema 描述 `T` 序列化的 Schema 类型，需提供静态常量 `size` 以及
 *         `deserialize`、`serialize`、`convert_in_place` 静态方法。
 *
 * @note 若使用 `convert_in_place` 对内存中的结构体直接原地转换，必须确保 `T` 为紧密排列（无对齐填充，即 `sizeof(T) == ElementSchema::size`）。
 */
template <typename T, typename ElementSchema>
struct StructTypeCodec
{
    /// @brief 该嵌套结构体在字节流中占用的总字节数（编译期常量）。
    static constexpr std::size_t size = ElementSchema::size;

    /**
     * @brief 从字节流 `[p, end)` 中反序列化嵌套结构体 `T`。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] value 接收解码结果的目标结构体引用。
     * @return bool 缓冲区字节充足且解码成功返回 `true`，否则返回 `false`。
     */
    static bool deserialize(const std::byte*& p, const std::byte* end, T& value) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        return ElementSchema::deserialize(p, end, value);
    }

    /**
     * @brief 将嵌套结构体 `T` 序列化写入字节流 `[p, end)`。
     * @param[in] value 待序列化的源结构体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足且编码成功返回 `true`，否则返回 `false`。
     */
    static bool serialize(const T& value, std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        return ElementSchema::serialize(value, p, end);
    }

    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的嵌套结构体字段执行字节序转换。
     * @param[in,out] p 指向缓冲区中该结构体起始位置的游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足且转换成功返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        return ElementSchema::convert_in_place(p, end);
    }
};

/// @brief 约束受支持的内置标量类型（非 bool 定长整数、定长枚举、IEEE 754 浮点数）。
template <typename T>
concept WireBuiltinScalar =
WireInteger<T> ||
(std::is_enum_v<T> && WireInteger<std::underlying_type_t<T>>) ||
((std::same_as<T, float> || std::same_as<T, double>) && std::numeric_limits<T>::is_iec559);

/**
 * @brief 内置标量类型编解码器（支持整数、字符、枚举、单/双精度浮点数）。
 *
 * 提供统一的编译期静态编解码与原地字节序转换接口，供协议 Schema 组合调用：
 * - **整数与字符**：直接转发至 `read_integral` / `write_integral`。
 * - **枚举类型**：自动提取 `std::underlying_type_t<T>` 进行安全编解码。
 * - **浮点数（`float` / `double`）**：校验 IEEE 754 标准后，通过 `std::bit_cast` 转为等宽无符号整数进行无损字节序转换。
 * - **内存与对齐安全**：所有读写及原地转换均通过 `std::memcpy` 操作底层字节，彻底规避非对齐访存异常与 Strict Aliasing 规则违例。
 *   来自网络报文的 std::byte* 游标（可能位于奇数偏移地址，例如 1 字节包头之后紧跟 4 字节 uint32_t）。直接将 std::byte* 强转为 uint32_t* 或 uint64_t* 解引用，
 *   同时触发了非对齐内存访问（在部分 ARM/RISC 架构上直接触发 SIGBUS 崩溃）和违反 C++ Strict Aliasing 规则（开启 -O2/-O3 时编译器可能误优化）。
 *
 * @tparam T 满足 `WireBuiltinScalar` 约束的标量类型。
 * @tparam Endian 字节流中的目标/源字节序，默认为网络大端序（`std::endian::big`）。
 */
template <typename T, std::endian Endian = std::endian::big>
struct BuiltinTypeCodec
{
    /// @brief 该类型在字节流中占用的固定字节数。
    static constexpr std::size_t size = sizeof(T);

    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    /**
     * @brief 从字节流 `[p, end)` 中反序列化标量值 `value`。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] value 接收解码结果的目标变量引用。
     * @return bool 缓冲区字节充足并成功解码返回 `true`，否则返回 `false`。
     */
    static bool deserialize(const std::byte*& p, const std::byte* end, T& value) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

        if constexpr (WireInteger<T>)
        {
            read_integral<Endian>(p, value);
            return true;
        }
        else if constexpr (std::is_enum_v<T>) //枚举
        {
            using U = std::underlying_type_t<T>;

            U raw {};
            read_integral<Endian>(p, raw);
            value = static_cast<T>(raw);
            return true;
        }
        else if constexpr (std::same_as<T, float> || std::same_as<T, double>) //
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
     * @brief 将标量值 `value` 按指定字节序序列化写入字节流 `[p, end)`。
     * @param[in] value 待序列化的主机字节序标量值。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足并成功写入返回 `true`，否则返回 `false`。
     */
    static bool serialize(const T& value, std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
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
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的标量字段执行字节序转换。
     * @param[in,out] p 指向缓冲区中该字段起始位置的游标（允许非对齐地址），成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足并完成转换返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

        if constexpr (sizeof(T) > 1 && Endian != std::endian::native)
        {
            using BitsType = std::conditional_t< std::is_enum_v<T>, std::underlying_type<T>,
                std::conditional_t< std::is_floating_point_v<T>, FloatBitsTraits<T>, std::type_identity<T>>>::type;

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

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 整数字段序列化描述符（基于成员变量指针的编译期反射）。
 *
 * 将结构体中的某个整数成员变量指针 `MemberPtr` 与指定网络字节序 `Endian` 绑定，
 * 提供单字段零拷贝读取（`get`）、流式反序列化（`deserialize`）、序列化（`serialize`）
 * 以及原地字节序转换（`convert_in_place`）功能。
 *
 * @tparam MemberPtr 指向目标结构体整数成员的指针（例如 `&Packet::length`）。
 * @tparam Endian 字节流中的目标/源字节序，默认为网络大端序（`std::endian::big`）。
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
    using ClassType = MemberTraits<decltype(MemberPtr)>::class_type;
    using IntegerType = MemberTraits<decltype(MemberPtr)>::member_type;
    /// @brief 该字段在字节流中占用的固定字节数。
    static constexpr std::size_t size = sizeof(IntegerType);

    static_assert(WireInteger<IntegerType>, "Member pointed by MemberPtr must satisfy WireInteger");
    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    /**
     * @brief 从指定原始内存地址直接解码读取该字段值（不推进指针）。
     *
     * 适用于仅需检视报文特定偏移字段（如包头类型或长度）而无需完整解包的场景。
     * 内部采用 `std::memcpy`，支持非对齐地址访问。
     *
     * @param[in] raw_ptr 指向字段起始字节的只读指针（调用前需确保至少有 `size` 字节可读）。
     * @return IntegerType 转换为主机字节序后的字段值。
     */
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
     * @brief 从字节流 `[p, end)` 中反序列化该字段并写入 `msg.*MemberPtr`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 接收解码结果的目标结构体引用。
     * @return bool 缓冲区字节充足并解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        read_integral<Endian>(p, msg.*MemberPtr);
        return true;
    }

    /**
     * @brief 将 `msg.*MemberPtr` 按指定字节序序列化写入字节流 `[p, end)`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in] msg 待序列化的源结构体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足并写入成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        write_integral<Endian>(p, msg.*MemberPtr);
        return true;
    }

    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的该字段执行字节序转换。
     * @param[in,out] p 指向缓冲区中该字段起始位置的游标（允许非对齐地址），成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足并完成转换返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        /** 这段代码 convert_endian_inplace<Endian>(reinterpret_cast<IntegerType*>(p));
         * 直接将字节流指针强转为 IntegerType* 解引用，在非对齐内存地址上会触发硬件异常（SIGBUS）或违反严格别名规则。
         * 应改用 std::memcpy 读出翻转后再写回（或直接复用 get(p) + write_integral）。
         */
         // WIRE_HAS_BYTES(p, end, size);
         // convert_endian_inplace<Endian>(reinterpret_cast<IntegerType*>(p));
         // p += size;
         // return true; 

        WIRE_HAS_BYTES(p, end, size);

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

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 浮点数字段序列化描述符（基于成员变量指针的编译期反射）。
 *
 * 将结构体中的 IEEE 754 浮点成员变量指针 `MemberPtr`（支持 `float` 和 `double`）
 * 与指定网络字节序 `WireEndian` 绑定，通过 `std::bit_cast` 映射为等位宽无符号整数进行无损字节序转换。
 *
 * @tparam MemberPtr 指向目标结构体 `float` 或 `double` 成员的指针（例如 `&Quote::last_price`）。
 * @tparam WireEndian 字节流中的目标/源字节序，默认为网络大端序（`std::endian::big`）。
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
    using ClassType = MemberTraits<decltype(MemberPtr)>::class_type;
    using FloatType = MemberTraits<decltype(MemberPtr)>::member_type;
    using IntegerType = FloatBitsTraits<FloatType>::type;
    /// @brief 该浮点字段在字节流中占用的固定字节数（4 或 8 字节）。
    static constexpr std::size_t size = sizeof(FloatType);

    static_assert(std::floating_point<FloatType>, "FieldFloat requires floating point type");
    static_assert(std::same_as<FloatType, float> || std::same_as<FloatType, double>, "FieldFloat only supports float and double");
    static_assert(std::numeric_limits<FloatType>::is_iec559, "FieldFloat requires IEEE 754 floating point");
    static_assert(sizeof(FloatType) == sizeof(IntegerType));
    static_assert(WireEndian == std::endian::little || WireEndian == std::endian::big);


    /**
     * @brief 从指定原始内存地址直接解码读取该浮点数值（不推进指针）。
     * @param[in] raw_ptr 指向字段起始字节的只读指针（允许非对齐地址，调用前需确保至少有 `size` 字节可读）。
     * @return FloatType 转换为主机字节序后的浮点数值。
     */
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
     * @brief 从字节流 `[p, end)` 中反序列化该浮点字段并写入 `msg.*MemberPtr`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 接收解码结果的目标结构体引用。
     * @return bool 缓冲区字节充足并解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>  requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

        IntegerType bits {};
        read_integral<WireEndian>(p, bits);
        msg.*MemberPtr = std::bit_cast<FloatType>(bits);

        return true;
    }

    /**
     * @brief 将 `msg.*MemberPtr` 按指定字节序序列化写入字节流 `[p, end)`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in] msg 待序列化的源结构体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足并写入成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

        const FloatType   value = msg.*MemberPtr;
        const IntegerType bits = std::bit_cast<IntegerType>(value);

        write_integral<WireEndian>(p, bits);

        return true;
    }

    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的该浮点字段执行字节序转换。
     * @param[in,out] p 指向缓冲区中该字段起始位置的游标（允许非对齐地址），成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足并完成转换返回 `true`，否则返回 `false`。
     */
    static inline bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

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

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 枚举字段序列化描述符（基于成员变量指针的编译期反射）。
 *
 * 将结构体中的枚举成员变量指针 `MemberPtr` 与指定网络字节序 `Endian` 绑定，
 * 内部自动萃取其底层整数类型（`std::underlying_type_t`）完成编解码与字节序转换。
 *
 * @tparam MemberPtr 指向目标结构体枚举成员的指针（例如 `&Order::side`）。
 * @tparam Endian 字节流中的目标/源字节序，默认为网络大端序（`std::endian::big`）。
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
    using ClassType = typename MemberTraits<decltype(MemberPtr)>::class_type;
    using EnumType = typename MemberTraits<decltype(MemberPtr)>::member_type;
    using IntegerType = std::underlying_type_t<EnumType>;

    /// @brief 该枚举字段在字节流中占用的固定字节数。
    static constexpr std::size_t size = sizeof(std::underlying_type_t<EnumType>);

    static_assert(std::is_enum_v<EnumType>, "FieldEnum only supports enum types");
    static_assert(WireInteger<IntegerType>, "Enum underlying type must satisfy WireInteger");
    static_assert(Endian == std::endian::little || Endian == std::endian::big);

    /**
     * @brief 从指定原始内存地址直接解码读取该枚举值（不推进指针）。
     * @param[in] raw_ptr 指向字段起始字节的只读指针（允许非对齐地址，调用前需确保至少有 `size` 字节可读）。
     * @return EnumType 转换为主机字节序后的枚举值。
     */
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
     * @brief 从字节流 `[p, end)` 中反序列化该枚举字段并写入 `msg.*MemberPtr`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 接收解码结果的目标结构体引用。
     * @return bool 缓冲区字节充足并解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

        IntegerType value {};
        read_integral<Endian>(p, value);
        msg.*MemberPtr = static_cast<EnumType>(value);

        return true;
    }

    /**
     * @brief 将 `msg.*MemberPtr` 按指定字节序序列化写入字节流 `[p, end)`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in] msg 待序列化的源结构体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足并写入成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        write_integral<Endian>(p, static_cast<IntegerType>(msg.*MemberPtr));
        return true;
    }

    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的该枚举字段执行字节序转换。
     * @param[in,out] p 指向缓冲区中该字段起始位置的游标（允许非对齐地址），成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足并完成转换返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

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

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 协议字节填充/保留字段描述符（占用 `N` 字节，不绑定任何结构体成员）。
 *
 * 用于处理网络协议中的对齐填充字节（Padding）或未使用的保留字段（Reserved）：
 * - **序列化（`serialize`）**：向缓冲区写入 `N` 个 `0x00` 字节并推进游标。
 * - **反序列化（`deserialize`）**：跳过并忽略接收到的 `N` 字节数据，推进游标。
 * - **原地转换（`convert_in_place`）**：跳过 `N` 字节并推进游标。
 *
 * @tparam N 占用的字节数量（必须大于 `0`）。
 *
 * @code{.cpp}
 * // 2 字节命令码 + 2 字节保留填充 + 4 字节负载长度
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
    /// @brief 填充字段占用的固定字节数。
    static constexpr std::size_t size = N;

    static_assert(N != 0, "0 size FieldPadding no sense.");

    /**
     * @brief 反序列化时跳过 `N` 字节保留填充数据。
     * @param[in,out] p 当前读取游标，成功后向后推进 `N` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区至少包含 `N` 字节返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg&) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        p += N;
        return true;
    }

    /**
     * @brief 序列化时向缓冲区写入 `N` 个零字节（`0x00`）。
     * @param[in,out] p 当前写入游标，成功后向后推进 `N` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区至少包含 `N` 字节可写空间返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
    static bool serialize(const Msg&, std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        std::memset(p, 0, N);
        p += N;
        return true;
    }

    /**
     * @brief 原地转换时跳过 `N` 字节保留填充数据。
     * @param[in,out] p 当前缓冲区游标，成功后向后推进 `N` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区至少包含 `N` 字节返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const  std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        p += N;
        return true;
    }

};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief 编译期判断类型 `T` 是否为协议填充字段 `FieldPadding<N>`（主模板）。
 */
template <typename T>
struct IsFieldPadding : std::false_type
{
};

/**
 * @brief `FieldPadding<N>` 的特化版本。
 */
template <std::size_t N>
struct IsFieldPadding<FieldPadding<N>> : std::true_type
{
};

/**
 * @brief 编译期判断类型 `T`（自动忽略顶层 const/volatile）是否为 `FieldPadding` 的便捷变量模板。
 */
template <typename T>
inline constexpr bool is_field_padding_v = IsFieldPadding<std::remove_cv_t<T>>::value;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief 位段在字节内的排列顺序。
 */
enum class BitOrder
{
    lsb_first, ///< 从最低有效位（bit 0）向最高有效位（bit 7）依次排布
    msb_first   ///< 从最高有效位（bit 7）向最低有效位（bit 0）依次排布（网络协议常用）
};

/**
 * @brief 保留填充位描述符（占用 `Width` 位，不绑定消息字段）。
 *
 * 序列化时自动填充 `0`；反序列化时跳过并忽略对应位的值。
 *
 * @tparam Width 占用的比特宽度，取值范围 `[1, 8]`。
 */
template <std::size_t Width>
struct BitPadding
{
    static constexpr std::size_t width = Width;

    static_assert(Width > 0 && Width <= 8, "BitPadding: width must be in [1, 8]");

    template <typename Msg>
    static bool encode(const Msg&, std::uint8_t& bits) noexcept
    {
        bits = 0;
        return true;
    }

    template <typename Msg>
    static void decode(Msg&, std::uint8_t) noexcept
    {
    }
};

/**
 * @brief 有效位段字段描述符（通过自定义 Getter / Setter 映射消息成员）。
 *
 * 规避 C++ 原生位域的内存布局未定义行为，支持无捕获 Lambda、普通函数及成员指针。
 *
 * @tparam Width 该字段占用的比特宽度，取值范围 `[1, 8]`。
 * @tparam Getter 读取函数/Lambda，签名需兼容 `uint8_t(const Msg&)`。
 * @tparam Setter 写入函数/Lambda，签名需兼容 `void(Msg&, uint8_t)`。
 */
template <std::size_t Width, auto Getter, auto Setter>
struct BitsPart
{
    static constexpr std::size_t width = Width;

    template <typename Msg>
    using value_type = std::remove_cvref_t<decltype(Getter(std::declval<const Msg&>()))>;

    static_assert(Width > 0u && Width <= 8u, "BitPart: width must be in [1, 8]");

    /**
     * @brief 从消息对象提取位段值并校验范围。
     * @param[in] msg 源消息对象。
     * @param[out] bits 输出的无符号 8 位值。
     * @return bool Debug 模式下若值超出 `Width` 位可表示范围则返回 `false`；否则返回 `true`。
     */
    template <typename Msg>
    static bool encode(const Msg& msg, std::uint8_t& bits) noexcept(noexcept(std::invoke(Getter, msg)))
    {
        using T = value_type<Msg>;

        static_assert(std::is_same_v<T, uint8_t>, "BitsPart getter must return an uint8_t");
        static_assert(sizeof(T) * 8 >= Width, "BitsPart width exceeds getter return type");

        const T value = std::invoke(Getter, msg); // 同时兼容无捕获 Lambda、自由函数、成员函数指针以及成员变量指针。
        bits = value;

#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK

        // 如果某个 3 位字段在 Release 模式下业务代码不小心传入了 0xFF（即 0b11111111），左移后不仅自身字段溢出，还会把高位的所有其他位段全部“污染”成 1！
        // 在写入 value 前强制按位与掩码计算保证正确性
        constexpr std::uint8_t mask = (Width == 8) ? UINT8_MAX : (UINT8_MAX >> (8 - Width));
        if ((bits & ~mask) != 0)
        {
            return false;
        }
#endif
        return true;
    }
    /**
     * @brief 将解码后的 `Width` 位无符号整数写入消息对象。
     * @param[out] msg 目标消息对象。
     * @param[in] bits 已对齐到低位并掩码截断后的字段值。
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
 * @brief 单字节（8-bit）位段组合字段描述符。
 *
 * 将多个 `BitsPart` 和 `BitPadding` 按 `Order` 指定的位序紧密打包进 1 个字节中
 * （总有效位数 `used_bits <= 8`，不足 8 位时剩余低位/高位自动补 0）。
 *
 * @tparam Order 位排布顺序（`BitOrder::msb_first` 或 `BitOrder::lsb_first`）。
 * @tparam Parts 组成该字节的位段描述符列表（1 至 8 个，总宽度不超过 8 位）。
 */
template <BitOrder Order, typename... Parts>
struct Field8BitsPack
{
    static constexpr std::size_t bit_count = 8; // 一个字节8位
    static constexpr std::size_t size = 1;
    static constexpr std::size_t used_bits = (Parts::width + ... + std::size_t { 0 });


    static_assert(sizeof...(Parts) > 0, "Field8BitsPack needs at least one BitPart");
    static_assert(sizeof...(Parts) <= bit_count, "Field8BitsPack needs at most 8 BitParts");
    static_assert(used_bits <= bit_count, "FieldBitPack parts exceed the wire integer width");

    /**
     * @brief 直接读取完整的 1 字节原始位段存储单元（不推进指针）。
     * @param[in] raw_ptr 指向目标字节的只读指针。
     * @return uint8_t 原始 8 位无符号整数。
     */
    [[nodiscard]] static uint8_t get(const std::byte* raw_ptr) noexcept
    {
        uint8_t value {};
        std::memcpy(&value, raw_ptr, size);
        return value;
    }

    /**
     * @brief 从字节流 `[p, end)` 读取 1 字节并按位拆分解码到 `msg` 各字段中。
     * @param[in,out] p 当前读取游标，成功后向后推进 1 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 目标消息对象引用。
     * @return bool 缓冲区字节充足并解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg)
    {
        WIRE_HAS_BYTES(p, end, size);

        uint8_t value {};
        std::memcpy(&value, p, sizeof(uint8_t));
        p += 1u;

        std::size_t consumed = 0;
        ([&]
         {
             constexpr std::size_t width = Parts::width;
             const std::size_t     shift = (Order == BitOrder::msb_first) ? (bit_count - consumed - width) : consumed;
             constexpr uint8_t     mask = (width == bit_count) ? ~uint8_t { 0 } : static_cast<uint8_t>(~uint8_t { 0 } >> (bit_count - width));
             Parts::decode(msg, static_cast<std::uint8_t>((value >> shift) & mask));
             consumed += width;
         }(), ...);

        return true;
    }

    /**
     * @brief 从 `msg` 提取各字段按位打包成 1 字节并写入 `[p, end)`。
     * @param[in] msg 源消息对象常量引用。
     * @param[in,out] p 当前写入游标，成功后向后推进 1 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足且各字段值均在位宽范围内返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end)
    {
        WIRE_HAS_BYTES(p, end, size);

        uint8_t     value {};
        std::size_t consumed = 0;
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        bool        valid = true;
        ([&]
         {
             if (!valid)
             {
                 return;
             }
             std::uint8_t bits {};
             if (!Parts::encode(msg, bits))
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
#else
        ([&]
         {
             std::uint8_t bits {};
             Parts::encode(msg, bits);
             constexpr std::size_t width = Parts::width;
             const std::size_t     shift = (Order == BitOrder::msb_first) ? (bit_count - consumed - width) : consumed;
             value |= static_cast<uint8_t>(bits << shift);
             consumed += width;
         }(), ...);
#endif

        std::memcpy(p, &value, sizeof(uint8_t));
        p += 1u;
        return true;
    }

    /**
     * @brief 单字节位段原地字节序转换（1 字节无端序差异，仅校验并推进游标）。
     * @param[in,out] p 当前缓冲区游标，成功后推进 1 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区有至少 1 字节返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end)
    {
        WIRE_HAS_BYTES(p, end, size);
        p += size;
        return true;
    }
};
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 嵌套结构体字段序列化描述符（基于成员变量指针的编译期反射）。
 *
 * 将外层结构体中的某个子结构体成员 `MemberPtr` 与其对应的协议描述 `SubSchema` 绑定，
 * 支持任意层级的结构体嵌套编解码与原地字节序转换。
 *
 * @tparam MemberPtr 指向外层结构体中子结构体成员的指针（例如 `&OrderPacket::header`）。
 * @tparam SubSchema 描述该子结构体内存与字节流布局的 Schema 类型。
 *
 * @note 嵌套子结构体必须是定长的；若 `SubSchema::has_variable_array` 为 `true`，将在编译期被 `static_assert` 拦截。
 */
template <auto MemberPtr, typename SubSchema>
struct FieldNested
{
    using ClassType = MemberTraits<decltype(MemberPtr)>::class_type;
    using NestedType = MemberTraits<decltype(MemberPtr)>::member_type;

    /// @brief 该嵌套子结构体在字节流中占用的总字节数。
    static constexpr std::size_t size = SubSchema::size;

    static_assert([]
                  {
                      if constexpr (requires { SubSchema::has_variable_array; })
                      {
                          return !SubSchema::has_variable_array;
                      }
                      else
                      {
                          return true;
                      }
                  }(), "FieldNested: a variable-length nested schema cannot determine its boundary"
                      );

    /**
     * @brief 从原始字节流地址直接反序列化并返回完整的子结构体对象（不推进外部指针）。
     * @param[in] raw_ptr 指向子结构体起始字节的只读指针（调用前需确保至少有 `size` 字节可读）。
     * @return NestedType 解码后的主机字节序子结构体对象。
     */
    [[nodiscard]] static NestedType get(const std::byte* raw_ptr) noexcept(std::is_nothrow_default_constructible_v<NestedType> &&
                                                                           noexcept(SubSchema::deserialize(raw_ptr, raw_ptr + size, std::declval<NestedType&>())))
    {
        NestedType  result {};
        const std::byte* p = raw_ptr;
        const std::byte* end = p + size;
        SubSchema::deserialize(p, end, result);
        return result;
    }

    /**
     * @brief 从字节流 `[p, end)` 中反序列化嵌套子结构体并写入 `msg.*MemberPtr`。
     * @tparam Msg 外层消息结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 接收解码结果的外层结构体引用。
     * @return bool 缓冲区字节充足且子 Schema 解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept(
        noexcept(SubSchema::deserialize(p, end, msg.*MemberPtr)))
    {
        WIRE_HAS_BYTES(p, end, size);
        return SubSchema::deserialize(p, end, msg.*MemberPtr);
    }

    /**
     * @brief 将 `msg.*MemberPtr` 按 `SubSchema` 序列化写入字节流 `[p, end)`。
     * @tparam Msg 外层消息结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in] msg 待序列化的源外层结构体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足且子 Schema 编码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept(
        noexcept(SubSchema::serialize(msg.*MemberPtr, p, end)))
    {
        WIRE_HAS_BYTES(p, end, size);
        return SubSchema::serialize(msg.*MemberPtr, p, end);
    }

    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的嵌套子结构体字段执行字节序转换。
     * @param[in,out] p 指向缓冲区中该子结构体起始位置的游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足且子 Schema 转换成功返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(
        noexcept(SubSchema::convert_in_place(p, end)))
    {
        WIRE_HAS_BYTES(p, end, size);
        return SubSchema::convert_in_place(p, end);
    }
};
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief 定长数组字段序列化描述符（基于成员变量指针的编译期反射）。
 *
 * 将结构体中的定长数组成员变量（支持 C 风格 `T[N]` 与 `std::array<T, N>`）与元素编解码器 `ElementCodec` 绑定，
 * 提供完整数组提取（`get`）、编译期索引单元素零拷贝读取（`get_element`）、流式编解码以及原地字节序转换。
 *
 * @tparam MemberPtr 指向目标结构体中定长数组成员的指针（例如 `&Packet::samples`）。
 * @tparam ElementCodec 单个数组元素的编解码器类型（如 `BuiltinTypeCodec` 或 `StructTypeCodec`）。
 */
template <auto MemberPtr, typename ElementCodec>
struct FixedArrayFieldImpl
{
    using ClassType = MemberTraits<decltype(MemberPtr)>::class_type;
    using ArrayType = MemberTraits<decltype(MemberPtr)>::member_type;
    using ElementType = ArrayTraits<ArrayType>::value_type;
    using Codec = ElementCodec;

    /// @brief 数组中包含的元素总个数。
    static constexpr std::size_t count = ArrayTraits<ArrayType>::count;
    /// @brief 整个定长数组在字节流中占用的总字节数
    static constexpr std::size_t size = count * Codec::size;

    static_assert(is_fixed_array_v<ArrayType>, "FixedArrayField requires a fixed array"); // 检查是否为 std::array 或原始数组

    /**
     * @brief 从指定原始内存地址完整解码整个定长数组并返回 `std::array`（不推进外部指针）。
     * @param[in] raw_ptr 指向数组起始字节的只读指针（调用前需确保至少有 `size` 字节可读）。
     * @return std::array<ElementType, count> 解码后的主机字节序数组副本。
     */
    [[nodiscard]] static std::array<ElementType, count> get(const std::byte* raw_ptr) noexcept(
        std::is_nothrow_default_constructible_v<ElementType> &&
        noexcept(Codec::deserialize(raw_ptr, raw_ptr + size, std::declval<ElementType&>())))
    {
        std::array<ElementType, count> result {};
        const std::byte* p = raw_ptr;
        const std::byte* end = p + size;
        for (auto& element : result)
        {
            (void)Codec::deserialize(p, end, element);
        }
        return result;
    }

    /**
     * @brief 从指定原始内存地址按编译期下标 `ElementIndex` 直接读取单个元素（不推进外部指针）。
     * @tparam ElementIndex 编译期元素索引（必须满足 `ElementIndex < count`）。
     * @param[in] raw_ptr 指向数组起始字节的只读指针。
     * @return ElementType 解码后的第 `ElementIndex` 个元素值。
     */
    template <std::size_t ElementIndex>
    [[nodiscard]] static ElementType get_element(const std::byte* raw_ptr) noexcept(
        std::is_nothrow_default_constructible_v<ElementType> &&
        noexcept(Codec::deserialize(raw_ptr, raw_ptr + Codec::size, std::declval<ElementType&>())))
    {
        static_assert(ElementIndex < count, "array element index out of range");

        const std::byte* p = raw_ptr + ElementIndex * Codec::size;
        const std::byte* end = p + Codec::size;
        ElementType      value {};
        (void)Codec::deserialize(p, end, value);
        return value;
    }

    /**
     * @brief 从字节流 `[p, end)` 中反序列化整个定长数组并写入 `msg.*MemberPtr`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 接收解码结果的目标结构体引用。
     * @return bool 缓冲区字节充足且所有元素均解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept(noexcept(Codec::deserialize(p, end, std::declval<ElementType&>())))
    {
        WIRE_HAS_BYTES(p, end, size);

        auto& array = msg.*MemberPtr;
        for (auto& element : array)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::deserialize(p, end, element)) [[unlikely]]
            {
                return false;
            }
#else
            Codec::deserialize(p, end, element);
#endif
        }
        return true;
    }


    /**
     * @brief 将 `msg.*MemberPtr` 中的定长数组序列化写入字节流 `[p, end)`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in] msg 待序列化的源结构体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足且所有元素均编码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
        requires std::derived_from<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::serialize(std::declval<const ElementType&>(), p, end)))
    {
        WIRE_HAS_BYTES(p, end, size);

        const auto& array = msg.*MemberPtr;
        for (const auto& element : array)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::serialize(element, p, end)) [[unlikely]]
            {
                return false;
            }
#else
            Codec::serialize(element, p, end);
#endif
        }
        return true;
    }


    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的定长数组所有元素执行字节序转换。
     * @param[in,out] p 指向缓冲区中该数组起始位置的游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足且所有元素均转换成功返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(noexcept(Codec::convert_in_place(p, end)))
    {
        WIRE_HAS_BYTES(p, end, size);

        for (std::size_t i = 0; i < count; ++i)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::convert_in_place(p, end)) [[unlikely]]
            {
                return false;
            }
#else
            Codec::convert_in_place(p, end);
#endif
        }
        return true;
    }
};

/**
 * @brief 嵌套结构体定长数组字段的便捷别名。
 * @tparam MemberPtr 指向结构体定长数组成员的指针。
 * @tparam ElementSchema 单个元素结构体的 Schema 类型。
 */
template <auto MemberPtr, typename ElementSchema>
using FixedArrayFieldForStruct = FixedArrayFieldImpl<MemberPtr, StructTypeCodec<array_element_type_t<MemberPtr>, ElementSchema>>;

/**
 * @brief 内置标量（整数、枚举、浮点数）定长数组字段的便捷别名。
 * @tparam MemberPtr 指向标量定长数组成员的指针。
 * @tparam Endian 字节流中的目标/源字节序，默认为网络大端序（`std::endian::big`）。
 */
template <auto MemberPtr, std::endian Endian = std::endian::big>
using FixedArrayFieldForBuiltin = FixedArrayFieldImpl<MemberPtr, BuiltinTypeCodec<array_element_type_t<MemberPtr>, Endian>>;
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 单字节定长数组字段序列化描述符（块拷贝极速路径）。
 *
 * 专用于处理协议中的定长原始字节块或定长字符数组（如 `char[N]`、`uint8_t[N]`、`std::array<std::byte, N>`）：
 * - **零循环整块拷贝**：通过单次 `std::memcpy` 完成整段内存读写，避免逐元素循环开销。
 * - **免字节序翻转**：单字节元素不存在端序差异，`convert_in_place` 仅校验边界并推进游标。
 *
 * @tparam MemberPtr 指向目标结构体中单字节定长数组成员的指针（例如 `&Order::symbol`）。
 */
template <auto MemberPtr>
struct FixedBytesField
{
    using ClassType = typename MemberTraits<decltype(MemberPtr)>::class_type;
    using ArrayType = MemberTraits<decltype(MemberPtr)>::member_type;
    using ElementType = ArrayTraits<ArrayType>::value_type;
    /// @brief 数组中包含的单字节元素个数。
    static constexpr std::size_t count = ArrayTraits<ArrayType>::count;
    /// @brief 该字段在字节流中占用的总字节数（等于 `count`）。
    static constexpr std::size_t size = count;
    /// @brief 编译期元信息标识，供外层反射工具区分原始字节/文本块与数值数组。
    static constexpr bool        is_byte_field = true;

    static_assert(is_fixed_array_v<ArrayType>, "FixedBytesField requires a fixed array (T[N] or std::array<T, N>)");
    static_assert(sizeof(ElementType) == 1u &&
                  std::is_trivially_copyable_v<ElementType> &&
                  !std::is_same_v<std::remove_cv_t<ElementType>, bool>,
                  "FixedBytesField: element type must be a 1-byte non-bool trivially copyable type");

    /**
     * @brief 从指定原始内存地址直接拷贝并返回 `std::array<ElementType, count>`（不推进外部指针）。
     * @param[in] raw_ptr 指向字节块起始位置的只读指针（调用前需确保至少有 `size` 字节可读）。
     * @return std::array<ElementType, count> 拷贝后的字节数组副本。
     */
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
     * @brief 从字节流 `[p, end)` 整块拷贝 `size` 字节到 `msg.*MemberPtr`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 接收解码结果的目标结构体引用。
     * @return bool 缓冲区字节充足并拷贝成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    [[nodiscard]] static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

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
     * @brief 将 `msg.*MemberPtr` 中的 `size` 字节整块写入字节流 `[p, end)`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in] msg 待序列化的源结构体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足并写入成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    [[nodiscard]] static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);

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
     * @brief 原地转换跳过单字节数组（单字节无字节序差异，仅校验边界并推进游标）。
     * @param[in,out] p 当前缓冲区游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区至少包含 `size` 字节返回 `true`，否则返回 `false`。
     */
    [[nodiscard]] static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        p += size;
        return true;
    }
};
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 
/**
 * @brief 标签联合体（Tagged Union）单个分支的序列化描述符。
 *
 * 将协议中的分支判别标签 `Tag`、C++ `union` 中的对应成员指针 `UnionMemberPtr`
 * 以及描述该分支字段布局的 `Schema` 绑定在一起，供外层变体字段（如 `FieldUnion`）调度使用。
 *
 * @tparam Tag 匹配该分支的编译期判别标签值（例如枚举值或整数常量）。
 * @tparam UnionMemberPtr 指向目标 `union` 中对应分支成员的指针（例如 `&PayloadUnion::login_req`）。
 * @tparam Schema 描述该分支结构体内存与字节流布局的 Schema 类型。
 *
 * @note 为保证 C++ `union` 成员切换的安全性，`ElementType` 必须满足平凡默认构造与平凡析构。
 */
template <auto Tag, auto UnionMemberPtr, typename Schema>
struct CaseStruct
{
    using UnionType = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using ElementType = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    /// @brief 触发该分支的编译期判别标签值。
    static constexpr auto        tag = Tag;
    /// @brief 该分支在字节流中占用的字节数。
    static constexpr std::size_t size = Schema::size;

    static_assert(std::is_union_v<UnionType>, "CaseStruct: UnionMemberPtr must point to a union member");
    static_assert(std::is_trivially_default_constructible_v<ElementType>&& std::is_trivially_destructible_v<ElementType>,
                  "UnionCase requires trivially default-constructible and destructible members"
                  );

    /**
      * @brief 从字节流 `[p, end)` 中反序列化该分支数据到 `u.*UnionMemberPtr`。
      * @tparam Union 目标联合体类型（必须匹配 `UnionType`）。
      * @param[out] u 接收解码结果的目标联合体引用。
      * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
      * @param[in] end 缓冲区末尾哨兵指针。
      * @return bool 解码成功返回 `true`，否则返回 `false`。
      */
    template <typename Union> requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Union& u) noexcept(noexcept(Schema::deserialize(p, end, u.*UnionMemberPtr)))
    {
        WIRE_HAS_BYTES(p, end, size);
        // 活跃成员初始化提示（C++20 std::construct_at）：
        // 在反序列化 union 时，如果 u 之前激活的是另一个成员，
        // 严格意义上在 C++ 对象模型中写入 u.*UnionMemberPtr 前最好通过 std::construct_at(&(u.*UnionMemberPtr))
        // （或 u.*UnionMemberPtr = ElementType {}）显式激活该成员，这样在 constexpr 或开启严格生命周期分析（如 ASan / UBSan）下也 100 % 合规。
        std::construct_at(std::addressof(u.*UnionMemberPtr));
        return Schema::deserialize(p, end, u.*UnionMemberPtr);
    }

    /**
     * @brief 将联合体中的当前分支 `u.*UnionMemberPtr` 按 `Schema` 序列化写入 `[p, end)`。
     * @tparam Union 源联合体类型（必须匹配 `UnionType`）。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[in] u 包含有效当前分支数据的源联合体常量引用。
     * @return bool 编码成功返回 `true`，否则返回 `false`。
     */
    template <typename Union> requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    static bool serialize(const Union& u, std::byte*& p, const std::byte* end) noexcept(noexcept(Schema::serialize(u.*UnionMemberPtr, p, end)))
    {
        WIRE_HAS_BYTES(p, end, size);
        return Schema::serialize(u.*UnionMemberPtr, p, end);
    }

    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的该标量分支数据执行字节序转换。
     * @param[in,out] p 当前缓冲区游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足并完成转换返回 `true`，否则返回 `false`。
     */
    [[nodiscard]] static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(noexcept(Schema::convert_in_place(p, end)))
    {
        WIRE_HAS_BYTES(p, end, size);
        return Schema::convert_in_place(p, end);
    }

};

/**
 * @brief 标签联合体（Tagged Union）内置标量分支的序列化描述符。
 *
 * 将协议中的分支判别标签 `Tag`、C++ `union` 中的标量成员指针 `UnionMemberPtr`（支持整数、字符、枚举、IEEE 754 浮点数）
 * 以及网络字节序 `Endian` 绑定在一起，内部直接复用 `BuiltinTypeCodec` 完成零 UB 编解码。
 *
 * @tparam Tag 触发该分支的编译期判别标签值（例如枚举值或整数常量）。
 * @tparam UnionMemberPtr 指向目标 `union` 中对应标量成员的指针（例如 `&PayloadUnion::int_val`）。
 * @tparam Endian 字节流中的目标/源字节序，默认为网络大端序（`std::endian::big`）。
 */
template <auto Tag, auto UnionMemberPtr, std::endian Endian = std::endian::big>
struct CaseBuiltin
{
    using UnionType = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using ElementType = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    using Codec = BuiltinTypeCodec<ElementType, Endian>;

    /// @brief 触发该分支的编译期判别标签值。
    static constexpr auto tag = Tag;

    /// @brief 该标量分支在字节流中占用的固定字节数。
    static constexpr std::size_t size = Codec::size;

    static_assert(std::is_union_v<UnionType>, "CaseBuiltin: UnionMemberPtr must point to a union member");
    static_assert(std::is_trivially_default_constructible_v<ElementType>&&
                  std::is_trivially_destructible_v<ElementType>,
                  "CaseBuiltin requires trivially default-constructible and destructible members"
                  );

    /**
     * @brief 从字节流 `[p, end)` 中反序列化该标量分支到 `u.*UnionMemberPtr`。
     * @tparam Union 目标联合体类型（必须匹配 `UnionType`）。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] u 接收解码结果的目标联合体引用。
     * @return bool 缓冲区字节充足并解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    [[nodiscard]] static bool deserialize(const std::byte*& p, const std::byte* end, Union& u) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        std::construct_at(std::addressof(u.*UnionMemberPtr));
        return Codec::deserialize(p, end, u.*UnionMemberPtr);
    }

    /**
     * @brief 将联合体中的当前标量分支 `u.*UnionMemberPtr` 序列化写入 `[p, end)`。
     * @tparam Union 源联合体类型（必须匹配 `UnionType`）。
     * @param[in] u 包含有效当前分支数据的源联合体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足并写入成功返回 `true`，否则返回 `false`。
     */
    template <typename Union>
        requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    [[nodiscard]] static bool serialize(const Union& u, std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        return Codec::serialize(u.*UnionMemberPtr, p, end);
    }

    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的该标量分支数据执行字节序转换。
     * @param[in,out] p 当前缓冲区游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足并完成转换返回 `true`，否则返回 `false`。
     */
    [[nodiscard]] static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept
    {
        WIRE_HAS_BYTES(p, end, size);
        return Codec::convert_in_place(p, end);
    }
};

/**
 * @brief 标签联合体（Tagged Union）定长数组分支的序列化描述符。
 *
 * 将协议中的分支判别标签 `Tag`、C++ `union` 中的定长数组成员指针 `UnionMemberPtr`（支持 `T[N]` 与 `std::array<T, N>`）
 * 以及单个数组元素的编解码器 `ElementCodec`（如 `BuiltinTypeCodec` 或 `StructTypeCodec`）绑定在一起。
 *
 * @tparam Tag 触发该分支的编译期判别标签值。
 * @tparam UnionMemberPtr 指向目标 `union` 中定长数组成员的指针（例如 `&PayloadUnion::prices`）。
 * @tparam ElementCodec 单个数组元素的编解码器类型，需提供 `size`、`deserialize`、`serialize`、`convert_in_place`。
 */
template <auto Tag, auto UnionMemberPtr, typename ElementCodec>
struct CaseArrayImpl
{
    using UnionType = MemberTraits<decltype(UnionMemberPtr)>::class_type;
    using ArrayType = MemberTraits<decltype(UnionMemberPtr)>::member_type;
    using ElementType = ArrayTraits<ArrayType>::value_type;              // 获取数组元素类型
    using Codec = ElementCodec;

    /// @brief 触发该分支的编译期判别标签值。
    static constexpr auto        tag = Tag;
    /// @brief 数组中包含的元素总个数。
    static constexpr std::size_t count = ArrayTraits<ArrayType>::count;
    /// @brief 整个定长数组分支在字节流中占用的总字节数。
    static constexpr std::size_t size = count * Codec::size;

    static_assert(std::is_union_v<UnionType>, "CaseArrayImpl: UnionMemberPtr must point to a union member");
    static_assert(is_fixed_array_v<ArrayType>, "CaseArrayImpl requires a fixed array (T[N] or std::array<T, N>)");
    static_assert(std::is_trivially_default_constructible_v<ArrayType>&&
                  std::is_trivially_destructible_v<ArrayType>,
                  "CaseArrayImpl requires trivially default-constructible and destructible array members"
                  );

    /**
     * @brief 从原始字节流地址直接解码读取数组中第 `ElementIndex` 个元素（不推进指针）。
     * @tparam ElementIndex 编译期指定的数组元素下标（必须满足 `ElementIndex < count`）。
     * @param[in] raw_ptr 指向该数组在字节流中起始位置的只读指针。
     * @return ElementType 转换为主机字节序后的第 `ElementIndex` 个元素值。
     */
    template <std::size_t ElementIndex>
    [[nodiscard]] static ElementType get_element(const std::byte* raw_ptr) noexcept(std::is_nothrow_default_constructible_v<ElementType> &&
                                                                                    noexcept(Codec::deserialize(raw_ptr, raw_ptr + Codec::size, std::declval<ElementType&>())))
    {
        static_assert(ElementIndex < count, "array element index out of range");

        const std::byte* p = raw_ptr + ElementIndex * Codec::size;
        const std::byte* end = p + Codec::size;
        ElementType      value {};
        (void)Codec::deserialize(p, end, value);
        return value;
    }

    /**
     * @brief 从字节流 `[p, end)` 中反序列化整个定长数组到 `u.*UnionMemberPtr`。
     * @tparam Union 目标联合体类型（必须匹配 `UnionType`）。
     * @param[in,out] p 当前读取游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] u 接收解码结果的目标联合体引用。
     * @return bool 缓冲区字节充足且所有元素均解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Union> requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Union& u) noexcept(noexcept(Codec::deserialize(p, end, std::declval<ElementType&>())))
    {
        WIRE_HAS_BYTES(p, end, size);

        std::construct_at(std::addressof(u.*UnionMemberPtr));
        auto& arr = u.*UnionMemberPtr;

        for (std::size_t i = 0; i < count; ++i)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::deserialize(p, end, arr[i])) [[unlikely]]
            {
                return false;
            }
#else
            Codec::deserialize(p, end, arr[i]);
#endif
        }

        return true;
    }

    /**
     * @brief 将联合体中的定长数组分支 `u.*UnionMemberPtr` 序列化写入 `[p, end)`。
     * @tparam Union 源联合体类型（必须匹配 `UnionType`）。
     * @param[in] u 包含有效定长数组分支数据的源联合体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足且所有元素均编码成功返回 `true`，否则返回 `false`。
     */
    template <typename Union> requires std::same_as<std::remove_cvref_t<Union>, UnionType>
    static bool serialize(const Union& u, std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::serialize(std::declval<const ElementType&>(), p, end)))
    {
        WIRE_HAS_BYTES(p, end, size);

        const auto& arr = u.*UnionMemberPtr;
        for (std::size_t i = 0; i < count; ++i)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::serialize(arr[i], p, end)) [[unlikely]]
            {
                return false;
            }
#else
            Codec::serialize(arr[i], p, end);
#endif
        }
        return true;
    }

    /**
     * @brief 在原地（In-place）对字节流 `[p, end)` 中的定长数组分支执行字节序转换。
     * @param[in,out] p 当前缓冲区游标，成功后向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区字节充足且所有元素均转换成功返回 `true`，否则返回 `false`。
     */
    [[nodiscard]] static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::convert_in_place(p, end)))
    {
        WIRE_HAS_BYTES(p, end, size);

        for (std::size_t i = 0; i < count; ++i)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::convert_in_place(p, end)) [[unlikely]]
            {
                return false;
            }
#else
            Codec::convert_in_place(p, end);
#endif
        }
        return true;
    }
};

/**
 * @brief 标签联合体（Tagged Union）“嵌套结构体定长数组”分支的便捷别名。
 *
 * 简化 `CaseArrayImpl` 的模板参数书写，自动推导数组元素结构体类型并装配 `StructTypeCodec`。
 *
 * @tparam Tag 触发该分支的编译期判别标签值。
 * @tparam UnionMemberPtr 指向目标 `union` 中结构体定长数组成员的指针（例如 `&Payload::ticks`）。
 * @tparam Schema 描述单个数组元素结构体布局的 Schema 类型。
 *
 * @code{.cpp}
 * union Payload {
 *     TickItem ticks[4];
 * };
 * using TicksCase = CaseStructArray<MsgType::Ticks, &Payload::ticks, TickItemSchema>;
 * @endcode
 */

template <auto Tag, auto UnionMemberPtr, typename Schema>
using CaseStructArray = CaseArrayImpl<Tag, UnionMemberPtr, StructTypeCodec<array_element_type_t<UnionMemberPtr>, Schema>>;
/**
 * @brief 标签联合体（Tagged Union）“内置标量定长数组”分支的便捷别名。
 *
 * 简化 `CaseArrayImpl` 的模板参数书写，自动推导数组标量元素类型（整数、枚举、浮点数）并装配 `BuiltinTypeCodec`。
 *
 * @tparam Tag 触发该分支的编译期判别标签值。
 * @tparam UnionMemberPtr 指向目标 `union` 中标量定长数组成员的指针（例如 `&Payload::scores`）。
 * @tparam Endian 字节流中的目标/源字节序，默认为网络大端序（`std::endian::big`）。
 *
 * @code{.cpp}
 * union Payload {
 *     std::array<uint32_t, 8> ids;
 * };
 * using IdsCase = CaseBuiltinArray<MsgType::Ids, &Payload::ids, std::endian::big>;
 * @endcode
 */
template <auto Tag, auto UnionMemberPtr, std::endian Endian = std::endian::big>
using CaseBuiltinArray = CaseArrayImpl<Tag, UnionMemberPtr, BuiltinTypeCodec<array_element_type_t<UnionMemberPtr>, Endian>>;

/**
 * @brief 定长槽位标签联合体（Fixed-Slot Tagged Union）字段序列化描述符。
 *
 * 适用于二进制协议中以所有分支最大尺寸（`size = max(Cases::size...)`）定长传输的变体字段：
 * - **序列化（`serialize`）**：根据 `Selector(msg)` 获取当前分支标签，匹配并编码对应 `Case` 后，
 *   自动将短分支末尾至 `size` 的剩余填充字节清零（`0x00`），游标固定推进 `size` 字节。
 * - **反序列化（`deserialize`）**：根据前置已解码的 `Selector(msg)` 匹配对应 `Case` 解码，
 *   随后直接将游标对齐推进到 `p + size`（自动跳过短分支的尾部填充字节）。
 * - **原地转换（`convert_in_place`）**：因脱离消息上下文无法得知当前激活分支类型，仅校验并跳过 `size` 字节。
 *
 * @tparam UnionPtr 指向外层结构体中 `union` 成员的指针（例如 `&Packet::payload`）。
 * @tparam Selector 判别标签提取器（无捕获 Lambda、函数指针或成员函数指针），签名兼容 `TagType(const Msg&)`。
 * @tparam Cases 联合体各分支描述符列表（`CaseStruct`、`CaseBuiltin`、`CaseArrayImpl` 等）。
 */
template <auto UnionPtr, auto Selector, typename... Cases>
struct FieldUnion
{
    using ClassType = MemberTraits<decltype(UnionPtr)>::class_type;
    using UnionType = MemberTraits<decltype(UnionPtr)>::member_type;

    /// @brief 联合体在字节流中占用的固定最大槽位字节数（所有分支 `size` 的最大值）。
    static constexpr std::size_t size = []
        {
            std::size_t result = 0;
            ((result = result < Cases::size ? Cases::size : result), ...);
            return result;
        }();

    static_assert(std::is_union_v<UnionType>, "FieldUnion needs a union member");
    static_assert(sizeof...(Cases) > 0, "FieldUnion needs at least one case");
    static_assert((std::same_as<typename Cases::UnionType, UnionType> && ...), "All Cases in FieldUnion must target the same union type");

    /**
     * @brief 从原始字节流地址读取完整的定长联合体原始字节（不推进指针）。
     * @note 因脱离外层消息的判别标签，无法确定活跃分支类型，故返回原始 `std::array<std::byte, size>`。
     * @param[in] raw_ptr 指向联合体起始字节的只读指针。
     * @return std::array<std::byte, size> 原始字节数组副本。
     */
    [[nodiscard]] static std::array<std::byte, size> get(const std::byte* raw_ptr) noexcept
    {
        std::array<std::byte, size> bytes {};
        std::memcpy(bytes.data(), raw_ptr, size);
        return bytes;
    }

    /**
     * @brief 根据 `Selector(msg)` 从字节流 `[p, end)` 中匹配分支并反序列化到 `msg.*UnionPtr`。
     * @tparam Msg 外层消息结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前读取游标，成功后固定向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 目标消息对象引用（要求其中的判别标签字段已在之前步骤完成反序列化）。
     * @return bool 缓冲区充足、匹配到有效标签且分支解码成功返回 `true`；否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg)
    {
        WIRE_HAS_BYTES(p, end, size);

        const auto       tag = std::invoke(Selector, msg);
        const std::byte* field_end = p + size;
        const std::byte* branch_p = p;
        bool             found = false;
        bool             success = false;
        ([&]
         {
             if (found || tag != Cases::tag)
             {
                 return;
             }
             found = true;
             success = Cases::deserialize(branch_p, field_end, msg.*UnionPtr);
         }(), ...);
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (!found || !success) [[unlikely]]
        {
            return false;
        }
#endif
        p = field_end; // 固定消耗槽位总大小，跳过短分支尾部填充
        return true;
    }

    /**
     * @brief 根据 `Selector(msg)` 序列化对应联合体分支，并将剩余槽位填充字节清零。
     * @tparam Msg 外层消息结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前写入游标，成功后固定向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[in] msg 源消息对象常量引用。
     * @return bool 缓冲区充足、匹配到有效标签且分支编码成功返回 `true`；否则返回 `false`。
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end)
    {
        WIRE_HAS_BYTES(p, end, size);

        const auto       tag = std::invoke(Selector, msg);
        std::byte* const field_end = p + size;
        std::byte* branch_p = p;
        bool             found = false;
        bool             success = false;

        ([&]
         {
             if (found || tag != Cases::tag)
             {
                 return;
             }
             found = true;
             success = Cases::serialize(msg.*UnionPtr, branch_p, field_end);
         }(), ...);
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (!found || !success) [[unlikely]]
        {
            return false;
        }
#endif

        std::memset(branch_p, 0, static_cast<std::size_t>(field_end - branch_p));
        p = field_end;
        return true;
    }

    /**
     * @brief 原地转换跳过联合体槽位（因脱离外层消息上下文无法获知活跃分支类型）。
     * @param[in,out] p 当前缓冲区游标，成功后固定向前推进 `size` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区至少包含 `size` 字节返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end)
    {
        WIRE_HAS_BYTES(p, end, size);
        p += size;
        return true;
    }
};
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 变长柔性数组字段序列化描述符（基于结构体尾部 `T[]` / `T[0]` 成员）。
 *
 * 用于处理位于网络报文最末尾、元素数量由前置长度字段（通过 `CountGetter` 获取）动态决定的变长数组：
 * - `size` 静态常量固定为 `0`（不计入消息固定头部长度，实际动态字节数由 `serialized_size(msg)` 计算）。
 * - `is_variable_array = true` 供外层 Schema 识别，阻止将其嵌入定长子结构体中间。
 *
 * @tparam MemberPtr 指向结构体尾部 `T[]` 或 `T[0]` 成员的指针。
 * @tparam CountGetter 无符号元素计数读取器（Lambda、函数指针或成员函数指针），签名兼容 `UnsignedInt(const Msg&)`。
 * @tparam ElementCodec 单个数组元素的编解码器类型（如 `BuiltinTypeCodec` 或 `StructTypeCodec`）。
 *
 * @warning 调用 `deserialize` 前，调用方**必须**确保为 `msg` 分配了足以容纳 `sizeof(Msg) + element_count(msg) * sizeof(ElementType)` 的连续底层内存！
 */
template <auto MemberPtr, auto CountGetter, typename ElementCodec>
struct VariableArrayFieldImpl
{
    using ClassType = MemberTraits<decltype(MemberPtr)>::class_type;
    using MemberArray = MemberTraits<decltype(MemberPtr)>::member_type;
    using ElementType = std::remove_extent_t<MemberArray>;
    using ArrayType = std::vector<ElementType>;
    using Codec = ElementCodec;

    /// @brief 固定头部占用字节数恒为 0（动态负载长度见 `serialized_size`）。
    static constexpr std::size_t size = 0;

    /// @brief 变长数组编译期标识，供外层 Schema 校验嵌套合法性。
    static constexpr bool is_variable_array = true;

    template <typename Msg>
    using value_type = std::remove_cvref_t<decltype(std::invoke(CountGetter, std::declval<const Msg&>()))>;

    static_assert(std::is_array_v<MemberArray>&& std::extent_v<MemberArray> == 0,
                  "VariableArrayField requires a trailing T[] or T[0] member");
    static_assert(!std::is_const_v<ElementType>, "VariableArrayField requires writable elements");
    static_assert(Codec::size > 0, "VariableArrayField: zero-sized elements are invalid");


    /**
     * @brief 从消息对象提取变长数组的实际元素个数。
     * @param[in] msg 消息对象常量引用。
     * @return std::size_t 数组元素个数。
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
     * @brief 计算该变长数组字段在字节流中占用的动态总字节数。
     * @param[in] msg 消息对象常量引用。
     * @return std::size_t 动态总字节数（`element_count(msg) * Codec::size`）。
     */
    template <typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    [[nodiscard]] static std::size_t serialized_size(const Msg& msg) noexcept
    {
        return element_count(msg) * Codec::size;
    }

    /**
     * @brief 从变长字节视图 `raw` 中解码所有元素并返回拥有的 `std::vector<ElementType>`。
     * @param[in] raw 仅包含该变长数组有效负载的字节视图（长度必须为 `Codec::size` 的整数倍）。
     * @return ArrayType 解码后的元素数组。
     * @throws std::out_of_range 当视图长度不是 `Codec::size` 整数倍或元素解码失败时抛出。
     */
    [[nodiscard]] static ArrayType get(const std::span<const std::byte> raw)
    {

#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (raw.size() % Codec::size != 0) [[unlikely]]
        {
            throw std::out_of_range("VariableArrayField's length is not a multiple of element size.");
        }
#endif

        const std::size_t count = raw.size() / Codec::size;
        ArrayType         result;
        result.reserve(count);

        const std::byte* p = raw.data();
        const std::byte* end = raw.data() + raw.size();
        for (std::size_t i = 0; i < count; ++i)
        {
            ElementType value {};
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::deserialize(p, end, value)) [[unlikely]]
            {
                throw std::out_of_range("VariableArrayField deserialize error.");
            }
#else
            Codec::deserialize(p, end, value);
#endif
            result.push_back(std::move(value));
        }
        return result;
    }

    /**
     * @brief 从变长字节视图 `raw` 中按编译期下标 `ElementIndex` 随机读取单个元素。
     * @tparam ElementIndex 编译期指定的元素下标。
     * @param[in] raw 包含该变长数组有效负载的字节视图。
     * @return ElementType 解码后的第 `ElementIndex` 个元素值。
     * @throws std::out_of_range 当视图长度不对齐或下标越界时抛出。
     */
    template <std::size_t ElementIndex>
    [[nodiscard]] static ElementType get_element(std::span<const std::byte> raw)
    {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (raw.size() % Codec::size != 0 || ElementIndex >= raw.size() / Codec::size) [[unlikely]]
        {
            throw std::out_of_range("VariableArrayField element index out of range.");
        }
#endif

        const std::byte* p = raw.data() + ElementIndex * Codec::size;
        const std::byte* end = p + Codec::size;
        ElementType      result {};
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (!Codec::deserialize(p, end, result) || p != end) [[unlikely]]
        {
            throw std::out_of_range("VariableArrayField deserialize element error.");
        }
#else
        Codec::deserialize(p, end, result);
#endif
        return result;
    }

    /**
     * @brief 从字节流 `[p, end)` 中反序列化尾部变长数组到 `msg.*MemberPtr`。
     *
     * 要求 `end - p` 必须严格等于 `element_count(msg) * Codec::size`（防截断或尾部多余脏字节）。
     *
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in,out] p 当前读取游标，成功后向前推进至 `end`。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 目标消息对象引用（要求前置计数字段已完成反序列化，且底层内存已预留足够尾部空间）。
     * @return bool 字节长度精确匹配且所有元素解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept(
        noexcept(Codec::deserialize(p, end, std::declval<ElementType&>())))
    {
        const std::size_t count = element_count(msg);
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (count > std::numeric_limits<std::size_t>::max() / Codec::size) [[unlikely]]
        {
            return false;
        }


        const std::size_t bytes = count * Codec::size;
        if (!wire_has_bytes(p, end, bytes) || static_cast<std::size_t>(end - p) != bytes) [[unlikely]]
        {
            return false;
        }
#endif

        auto& array = msg.*MemberPtr;
        for (std::size_t i = 0; i < count; ++i)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::deserialize(p, end, array[i])) [[unlikely]]
            {
                return false;
            }
#else
            Codec::deserialize(p, end, array[i]);
#endif
        }
        return true;
    }

    /**
     * @brief 将 `msg.*MemberPtr` 中的 `element_count(msg)` 个元素序列化写入 `[p, end)`。
     * @tparam Msg 报文结构体类型（必须为 `ClassType` 或其派生类）。
     * @param[in] msg 源消息对象常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `serialized_size(msg)` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区剩余空间充足且所有元素写入成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
        requires std::derived_from<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::serialize(std::declval<const ElementType&>(), p, end)))
    {
        const std::size_t count = element_count(msg);
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (count > std::numeric_limits<std::size_t>::max() / Codec::size) [[unlikely]]
        {
            return false;
        }

        const std::size_t bytes = count * Codec::size;
        if (!wire_has_bytes(p, end, bytes)) [[unlikely]]
        {
            return false;
        }
#endif

        const auto& array = msg.*MemberPtr;
        for (std::size_t i = 0; i < count; ++i)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::serialize(array[i], p, end)) [[unlikely]]
            {
                return false;
            }
#else
            Codec::serialize(array[i], p, end);
#endif
        }
        return true;
    }


    /**
     * @brief 在原地（In-place）对缓冲区剩余区间 `[p, end)` 中的所有变长数组元素执行字节序转换。
     * @param[in,out] p 当前缓冲区游标，成功后向前推进至 `end`。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 区间有效、字节数为 `Codec::size` 整数倍且全部转换成功返回 `true`，否则返回 `false`。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(
        noexcept(Codec::convert_in_place(p, end)))
    {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (p == nullptr || end == nullptr || p > end) [[unlikely]]
        {
            return false;
        }
#endif
        const auto remaining = static_cast<std::size_t>(end - p);
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
        if (remaining % Codec::size != 0) [[unlikely]]
        {
            return false;
        }
#endif
        const std::size_t count = remaining / Codec::size;
        for (std::size_t i = 0; i < count; ++i)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (!Codec::convert_in_place(p, end)) [[unlikely]]
            {
                return false;
            }
#else
            Codec::convert_in_place(p, end);
#endif
        }
        return true;
    }

};

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 获取变长数组成员的元素类型
 */

template <auto MemberPtr>
using variable_array_element_type_t = std::remove_extent_t<typename MemberTraits<decltype(MemberPtr)>::member_type>;

/**
 * @brief 嵌套结构体变长柔性数组字段的便捷别名。
 */
template <auto MemberPtr, auto CountGetter, typename ElementSchema>
using VariableArrayFieldForStruct = VariableArrayFieldImpl<MemberPtr, CountGetter, StructTypeCodec<variable_array_element_type_t<MemberPtr>, ElementSchema>>;

/**
 * @brief 内置标量（整数、枚举、浮点数）变长柔性数组字段的便捷别名。
 */
template <auto MemberPtr, auto CountGetter, std::endian Endian = std::endian::big>
using VariableArrayFieldForBuiltin = VariableArrayFieldImpl<MemberPtr, CountGetter, BuiltinTypeCodec<variable_array_element_type_t<MemberPtr>, Endian>>;


//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief 编译期协议报文结构描述与编解码引擎。
 *
 * 将多个字段描述符 `Fields...` 按顺序组合为完整的协议消息定义，提供：
 * - **编译期布局计算**：自动过滤 `FieldPadding`，计算逻辑字段索引对应的物理索引与精确字节偏移 `offset<Index>()`。
 * - **结构合法性静态校验**：限制最多包含一个变长数组字段，且该字段必须位于物理字段列表最末尾。
 * - **零拷贝随机访问**：无需反序列化整包，直接通过 `get<Index>`、`get_element<Index, ElemIdx>` 或 `view<Index>` 读取指定字段。
 * - **流式编解码与原地转换**：通过 C++17 折叠表达式按序展开所有字段的 `deserialize`、`serialize` 与 `convert_in_place`。
 *
 * @tparam Fields 组成协议报文的字段描述符序列（如 `FieldInteger`、`FieldPadding`、`VariableArrayFieldImpl` 等）。
 */
template <typename... Fields>
struct Schema
{
    /// @brief 协议固定头部总字节数（包含所有定长字段与 `FieldPadding`，变长数组计为 0）。
    static constexpr std::size_t size = (Fields::size + ... + std::size_t { 0 });
    /// @brief 包含的变长数组字段数量（编译期限制为 0 或 1）。
    static constexpr std::size_t variable_field_count = (std::size_t { 0 } + ... + (is_variable_array_field_v<Fields> ? 1u : 0u));
    /// @brief 该 Schema 是否包含尾部变长数组字段。
    static constexpr bool        has_variable_array = (variable_field_count != 0);
    /// @brief 有效逻辑字段数量（自动忽略 `FieldPadding` 填充字段）。
    static constexpr std::size_t field_count = (std::size_t { 0 } + ... + (is_field_padding_v<Fields> ? 0u : 1u));
    /// @brief 物理字段总数量（包含 `FieldPadding`）。
    static constexpr std::size_t physical_field_count = sizeof...(Fields);


    static_assert(variable_field_count <= 1, "Schema: only one variable array is allowed");
    static_assert(!has_variable_array || is_variable_array_field_v<std::tuple_element_t<sizeof...(Fields) - 1, std::tuple<Fields...>>>,
                  "Schema: variable array must be the last physical field");

private:
    /// @brief 将逻辑字段索引（跳过 `FieldPadding`）映射为 `Fields...` 中的物理下标。
    template <std::size_t Index>
    [[nodiscard]] static consteval std::size_t physical_index() noexcept
    {
        static_assert(Index < field_count, "Schema: logical field index out of range");

        constexpr std::array<bool, physical_field_count> padding { is_field_padding_v<Fields>... };
        std::size_t                                      logical = 0;
        for (std::size_t i = 0; i < physical_field_count; ++i)
        {
            if (!padding[i] && logical++ == Index)
            {
                return i;
            }
        }
        return physical_field_count; // Index 合法时不可达
    }
public:
    /// @brief 获取第 `Index` 个逻辑字段对应的字段描述符类型。
    template <std::size_t Index>
    using field_type = std::tuple_element_t<physical_index<Index>(), std::tuple<Fields...>>;

    /**
     * @brief 计算第 `Index` 个逻辑字段在字节流中的起始字节偏移量（编译期常量）。
     * @tparam Index 逻辑字段索引（`Index < field_count`）。
     * @return constexpr std::size_t 相对于报文起始处的字节偏移量。
     */
    template <std::size_t Index>
    [[nodiscard]] static consteval std::size_t offset() noexcept
    {
        constexpr std::array<std::size_t, physical_field_count> sizes { Fields::size... };
        constexpr std::size_t                                   physical = physical_index<Index>();
        std::size_t                                             pos = 0;
        for (std::size_t i = 0; i < physical; ++i)
        {
            pos += sizes[i];
        }
        return pos;
    }

    /**
     * @brief 裸指针快速路径：直接解码第 `Index` 个定长逻辑字段（不做边界校验）。
     * @tparam Index 逻辑字段索引（不能为变长数组字段）。
     * @param[in] raw_ptr 指向完整报文起始字节的只读指针（调用方需保证缓冲区足够长）。
     * @return 解码后的主机字节序字段值。
     */
    template <std::size_t Index>
    [[nodiscard]] static inline auto get(const std::byte* raw_ptr)
    {
        static_assert(Index < field_count, "Schema::get: field index out of range");
        static_assert(!is_variable_array_field_v<field_type<Index>>,
                      "Schema::get: variable array requires get<Index>(std::span)");
        return field_type<Index>::get(raw_ptr + offset<Index>());
    }

    /**
      * @brief 带边界校验的字节视图随机读取：解码第 `Index` 个逻辑字段（同时支持定长与变长数组字段）。
      * @tparam Index 逻辑字段索引。
      * @param[in] raw 覆盖整条报文的只读字节视图。
      * @return 解码后的主机字节序字段值（对于变长数组返回 `std::vector`）。
      * @throws std::out_of_range 当视图长度不足以容纳该字段时抛出。
      */
    template <std::size_t Index>
    [[nodiscard]] static auto get(const std::span<const std::byte> raw)
    {
        static_assert(Index < field_count, "Schema::get: field index out of range");
        using Field = field_type<Index>;
        constexpr auto pos = offset<Index>();

        if constexpr (is_variable_array_field_v<Field>)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (pos > raw.size()) [[unlikely]]
            {
                throw std::out_of_range("Schema::get() variable array offset out of range");
            }
#endif
            return Field::get(raw.subspan(pos));
        }
        else
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (pos > raw.size() || Field::size > raw.size() - pos) [[unlikely]]
            {
                throw std::out_of_range("Schema::get() field range is out of range");
            }
#endif
            return Field::get(raw.data() + pos);
        }
    }

    /**
     * @brief 裸指针快速路径：直接解码第 `Index` 个定长数组字段中的第 `ElementIndex` 个元素。
     * @tparam Index 逻辑字段索引（必须为定长数组字段）。
     * @tparam ElementIndex 编译期数组元素下标。
     * @param[in] raw_ptr 指向完整报文起始字节的只读指针。
     * @return 解码后的单个数组元素值。
     */
    template <std::size_t Index, std::size_t ElementIndex>
    [[nodiscard]] static inline auto get_element(const std::byte* raw_ptr)
    {
        static_assert(Index < field_count, "Schema::get_element: field index out of range");
        using Field = field_type<Index>;
        static_assert(!is_variable_array_field_v<Field>,
                      "Schema::get_element: variable array requires span overload");
        return Field::template get_element<ElementIndex>(raw_ptr + offset<Index>());
    }

    /**
     * @brief 带边界校验的字节视图数组元素读取（同时支持定长数组与变长数组字段）。
     * @tparam Index 逻辑字段索引。
     * @tparam ElementIndex 编译期数组元素下标。
     * @param[in] raw 覆盖整条报文的只读字节视图。
     * @return 解码后的单个数组元素值。
     * @throws std::out_of_range 当视图长度不足或下标越界时抛出。
     */
    template <std::size_t Index, std::size_t ElementIndex>
    [[nodiscard]] static inline auto get_element(std::span<const std::byte> raw)
    {
        static_assert(Index < field_count, "Schema::get_element: field index out of range");
        using Field = field_type<Index>;
        constexpr auto pos = offset<Index>();

        if constexpr (is_variable_array_field_v<Field>)
        {
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (pos > raw.size()) [[unlikely]]
            {
                throw std::out_of_range("Schema::get_element() variable array offset out of range");
            }
#endif
            return Field::template get_element<ElementIndex>(raw.subspan(pos));
        }
        else
        {
            static_assert(ElementIndex < Field::count, "Schema::get_element: array element index out of range");
            constexpr auto elem_pos = pos + ElementIndex * Field::Codec::size;
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
            if (elem_pos > raw.size() || Field::Codec::size > raw.size() - elem_pos) [[unlikely]]
            {
                throw std::out_of_range("Schema::get_element() element range is out of range");
            }
#endif
            return Field::template get_element<ElementIndex>(raw.data() + pos);
        }
    }

    /**
     * @brief 返回第 `Index` 个 `FixedBytesField` 字段的零拷贝定长字节视图（不拷贝内存）。
     * @tparam Index 逻辑字段索引（必须对应 `FixedBytesField`）。
     * @param[in] raw_ptr 指向完整报文起始字节的只读指针。
     * @return std::span<const std::byte, Field::size> 指向字段字节区间的定长视图。
     */
    template <std::size_t Index>
    [[nodiscard]] static inline auto view(const std::byte* raw_ptr) noexcept
    {
        static_assert(Index < field_count, "Schema::view: field index out of range");
        using Field = field_type<Index>;
        static_assert(requires { Field::is_byte_field; }&& Field::is_byte_field,
                      "Schema::view only supports FixedBytesField");
        return std::span<const std::byte, Field::size>(raw_ptr + offset<Index>(), Field::size);
    }

    /**
     * @brief 计算序列化指定消息 `msg` 所需的总字节数（固定头部 + 可选尾部变长数组）。
     * @tparam Msg 消息结构体类型。
     * @param[in] msg 待计算长度的消息对象常量引用。
     * @return std::size_t 序列化所需的精确总字节数。
     * @throws std::length_error 当总字节数发生 `std::size_t` 整数溢出时抛出。
     */
    template <typename Msg>
    [[nodiscard]] constexpr static std::size_t serialized_size(const Msg& msg)
    {
        std::size_t total = size;
        ([&]
         {
             if constexpr (is_variable_array_field_v<Fields>)
             {
                 const auto extra = Fields::serialized_size(msg);
#ifndef WIRE_DISABLE_RUNTIME_BOUNDS_CHECK
                 if (extra > std::numeric_limits<std::size_t>::max() - total) [[unlikely]]
                 {
                     throw std::length_error("Schema::serialized_size: overflow");
                 }
#endif
                 total += extra;
             }
         }(), ...);
        return total;
    }

    /**
     * @brief 按字段顺序从字节流 `[p, end)` 反序列化完整消息 `msg`。
     * @param[in,out] p 当前读取游标，成功后向前推进至整条报文末尾。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @param[out] msg 接收解码结果的目标消息结构体引用。
     * @return bool 缓冲区有效且所有字段均解码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept(
        (noexcept(Fields::deserialize(p, end, msg)) && ...))
    {
        WIRE_HAS_BYTES(p, end, size);
        return (Fields::deserialize(p, end, msg) && ...);
    }

    /**
     * @brief 按字段顺序将消息 `msg` 序列化写入字节流 `[p, end)`。
     * @param[in] msg 待序列化的源消息结构体常量引用。
     * @param[in,out] p 当前写入游标，成功后向前推进 `serialized_size(msg)` 字节。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区空间充足且所有字段均编码成功返回 `true`，否则返回 `false`。
     */
    template <typename Msg>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept(
        (noexcept(Fields::serialize(msg, p, end)) && ...))
    {
        WIRE_HAS_BYTES(p, end, size);
        return (Fields::serialize(msg, p, end) && ...);
    }

    /**
     * @brief 按字段顺序在原地（In-place）对字节流 [p, end) 执行字节序转换。
     * @param[in,out] p 当前缓冲区游标，成功后向前推进至整条报文末尾。
     * @param[in] end 缓冲区末尾哨兵指针。
     * @return bool 缓冲区有效且所有字段均转换成功返回 true，否则返回 false。
     */
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept(
        (noexcept(Fields::convert_in_place(p, end)) && ...))
    {
        WIRE_HAS_BYTES(p, end, size);
        return (Fields::convert_in_place(p, end) && ...);
    }
};
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
