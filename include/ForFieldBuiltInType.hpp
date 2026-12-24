/***************************************************************************************************************************************************************
 * @file    ForFieldBuiltInType.hpp 2026-12-17 20:26:10
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "CodeECBasic.hpp"

#include <bit>
#include <cassert>
#include <span>

#include <functional>
#include <optional>
#include <vector>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
/**
 * @brief Declarative field descriptor for built-in scalar struct members.
 *
 * Binds a pointer-to-member (@p MemberPtr) of a scalar type (integers, enums, `float`, or `double`)
 * to a wire byte order (@p Endian), providing both direct value extraction (`get`, `try_get`)
 * and full-message serialization/deserialization (`serialize`, `deserialize`).
 *
 * @tparam MemberPtr   Pointer-to-data-member identifying the target field on its owning struct
 *                     (must satisfy `MemberObjectPointer`).
 * @tparam Endian      Wire byte order (`std::endian::big` or `std::endian::little`).
 *                     Defaults to `std::endian::big`.
 * @tparam CountGetter Unused in the primary scalar template; reserved for flexible-array specializations
 *                     (defaults to `nullptr`).
 */
/**
 * @brief 内置标量结构体成员的声明式字段描述符。
 *
 * 将结构体中的标量成员变量指针（@p MemberPtr，支持整数、枚举、`float` 或 `double`）
 * 与指定的二进制字节序（@p Endian）绑定，同时提供零拷贝单字段读取接口（`get`、`try_get`）
 * 以及面向完整消息体的序列化/反序列化接口（`serialize`、`deserialize`）。
 *
 * @tparam MemberPtr   指向所属结构体成员变量的数据成员指针（需满足 `MemberObjectPointer` 约束）。
 * @tparam Endian      协议字节序（`std::endian::big` 或 `std::endian::little`），默认为大端序 `std::endian::big`。
 * @tparam CountGetter 标量主模板中未使用，保留给柔性数组（Flexible Array）偏特化使用（默认为 `nullptr`）。
 */
template <auto MemberPtr, std::endian Endian = std::endian::big, auto CountGetter = nullptr>
    requires MemberObjectPointer<MemberPtr>
struct FieldBuiltInType
{
    using ClassType  = MemberTraits<decltype(MemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(MemberPtr)>::member_type;
    using ScalarType = MemberType; // 标量类型本身（如 uint32_t / float）
    using Codec      = BuiltinTypeCodec<ScalarType, Endian>;

    static constexpr std::endian endianness = Endian;
    static constexpr FieldKind   field_kind = FieldKind::Scalar;
    /// @brief Fixed wire size of the integral field in bytes.
    static constexpr std::size_t size       = sizeof(ScalarType);

    static_assert(Endian == std::endian::little || Endian == std::endian::big);
    static_assert(BuiltinScalar<MemberType>, "FieldBuiltInType(Scalar) requires a Builtin Scalar");

    static inline ScalarType get(std::span<const std::byte> sp) noexcept
    {
        ScalarType result {};
        Codec::template deserialize<UncheckedPolicy>(sp, result);
        return result;
    }

    static inline std::optional<ScalarType> try_get(std::span<const std::byte> sp) noexcept
    {
        ScalarType result {};
        if (!Codec::template deserialize<CheckedPolicy>(sp, result)) [[unlikely]]
        {
            return std::nullopt;
        }

        return result;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool deserialize(std::span<const std::byte>& sp, Msg& msg) noexcept
    {
        return Codec::template deserialize<Policy>(sp, msg.*MemberPtr);
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool serialize(const Msg& msg, std::span<std::byte>& sp) noexcept
    {
        return Codec::template serialize<Policy>(msg.*MemberPtr, sp);
    }
};

/**
 * @brief Partial specialization of `FieldBuiltInType` for fixed-size built-in scalar arrays.
 *
 * Supports bounded C-style arrays (`T[N]`) and `std::array<T, N>` (matched via `WireArray`).
 * Employs a fast `std::memcpy` path when element size is 1 byte or when wire endianness
 * matches host native endianness (`std::endian::native == Endian`), falling back to
 * element-by-element byte-swapping otherwise.
 *
 * @tparam MemberPtr   Pointer-to-data-member identifying the fixed-size array field
 *                     (must satisfy `MemberObjectPointer` and have a `WireArray` member type).
 * @tparam Endian      Target wire byte order (`std::endian::big` or `std::endian::little`).
 * @tparam CountGetter Unused in the fixed-array specialization; reserved for flexible-array specializations.
 */
/**
 * @brief `FieldBuiltInType` 针对内置标量定长数组的偏特化版本。
 *
 * 支持定长 C 数组（`T[N]`）与 `std::array<T, N>`（由 `WireArray` 概念约束匹配）。
 * 当单元素字节数小于 2（如 `uint8_t`、`char`）或协议字节序与本机字节序一致
 * （`std::endian::native == Endian`）时，自动启用 `std::memcpy` 批量拷贝快速路径；
 * 否则回退为逐元素字节序翻转编解码。
 *
 * @tparam MemberPtr   指向定长数组成员变量的数据成员指针（需满足 `MemberObjectPointer` 且成员类型满足 `WireArray`）。
 * @tparam Endian      目标协议字节序（`std::endian::big` 或 `std::endian::little`）。
 * @tparam CountGetter 定长数组特化中未使用，保留给柔性数组特化使用。
 */
template <auto MemberPtr, std::endian Endian, auto CountGetter>
    requires MemberObjectPointer<MemberPtr> && WireArray<typename MemberTraits<decltype(MemberPtr)>::member_type>
struct FieldBuiltInType<MemberPtr, Endian, CountGetter>
{
    using ClassType  = MemberTraits<decltype(MemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(MemberPtr)>::member_type;
    using ScalarType = ArrayTraits<MemberType>::value_type;
    using Codec      = BuiltinTypeCodec<ScalarType, Endian>;

    static constexpr std::endian endianness = Endian;
    static constexpr FieldKind   field_kind = FieldKind::FixedArray;
    static constexpr std::size_t count      = ArrayTraits<MemberType>::count;
    static constexpr std::size_t size       = sizeof(ScalarType) * count;

    static_assert(Endian == std::endian::little || Endian == std::endian::big);
    static_assert(!std::is_const_v<ScalarType>, "FieldBuiltInType(FixedArray) requires writable elements");
    static_assert(Codec::size > 0, "FieldBuiltInType(FixedArray): zero-sized elements are invalid");

    static inline std::array<ScalarType, count> get(std::span<const std::byte> sp) noexcept
    {
        std::array<ScalarType, count> result {};
        static_assert(sizeof(MemberType) == size);

        if constexpr ((sizeof(ScalarType) < 2) || std::endian::native == endianness) // 对特殊的类型的优化
        {
            std::memcpy(result.data(), sp.data(), size);
        }
        else
        {
            for (auto& element : result)
            {
                Codec::template deserialize<UncheckedPolicy>(sp, element);
            }
        }

        return result;
    }

    static inline std::optional<std::array<ScalarType, count>> try_get(std::span<const std::byte> sp) noexcept
    {
        std::array<ScalarType, count> result {};
        static_assert(sizeof(MemberType) == size);

        if constexpr ((sizeof(ScalarType) < 2) || std::endian::native == endianness) // 对特殊的类型的优化
        {
            if (!wire_check_bounds<CheckedPolicy>(sp, size)) [[unlikely]]
            {
                return std::nullopt;
            }

            std::memcpy(result.data(), sp.data(), size);
        }
        else
        {
            for (auto& element : result)
            {
                if (!Codec::template deserialize<CheckedPolicy>(sp, element)) [[unlikely]]
                {
                    return std::nullopt;
                }
            }
        }

        return result;
    }

    template <std::size_t ElementIndex>
    static inline ScalarType get_element(std::span<const std::byte> sp) noexcept
    {
        static_assert(ElementIndex < count, "array element index out of range");
        sp = sp.subspan(ElementIndex * sizeof(ScalarType));

        ScalarType result {};

        Codec::template deserialize<UncheckedPolicy>(sp, result);

        return result;
    }

    template <std::size_t ElementIndex>
    static inline std::optional<ScalarType> try_get_element(std::span<const std::byte> sp) noexcept
    {
        static_assert(ElementIndex < count, "array element index out of range");
        if (!wire_check_bounds<CheckedPolicy>(sp, (ElementIndex + 1) * sizeof(ScalarType))) [[unlikely]]
        {
            return std::nullopt;
        }

        sp = sp.subspan(ElementIndex * sizeof(ScalarType));

        ScalarType result {};
        if (!Codec::template deserialize<CheckedPolicy>(sp, result)) [[unlikely]]
        {
            return std::nullopt;
        }

        return result;
    }

    static inline std::span<const std::byte> view(std::span<const std::byte> sp) noexcept
    {
        static_assert((sizeof(ScalarType) < 2) || (std::endian::native == endianness),
                      "if std::endian::native != Endian or sizeof(ScalarType) > 1, you can't use view"
                     );
        return std::span<const std::byte> { sp.data(), count * sizeof(ScalarType) };
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool deserialize(std::span<const std::byte>& sp, Msg& msg)  noexcept
    {
        if constexpr ((sizeof(ScalarType) < 2) || std::endian::native == endianness) // 对特殊的类型的优化
        {
            if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
            {
                return false;
            }

            std::memcpy(std::data(msg.*MemberPtr), sp.data(), size);
            sp = sp.subspan(size);
            return true;
        }
        else
        {
            auto& array = msg.*MemberPtr;
            for (auto& element : array)
            {
                if constexpr (Policy::check_bounds == true)
                {
                    if (!Codec::template deserialize<Policy>(sp, element)) [[unlikely]]
                    {
                        return false;
                    }
                }
                else
                {
                    Codec::template deserialize<Policy>(sp, element);
                }
            }
            return true;
        }
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool serialize(const Msg& msg, std::span<std::byte>& sp)  noexcept
    {

        if constexpr ((sizeof(ScalarType) < 2) || std::endian::native == endianness) // 对特殊的类型的优化
        {
            if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
            {
                return false;
            }

            std::memcpy(sp.data(), std::data(msg.*MemberPtr), size);
            sp = sp.subspan(size);
            return true;
        }
        else
        {
            const auto& array = msg.*MemberPtr;
            for (auto& element : array)
            {
                if constexpr (Policy::check_bounds == true)
                {
                    if (!Codec::template serialize<Policy>(element, sp)) [[unlikely]]
                    {
                        return false;
                    }
                }
                else
                {
                    Codec::template serialize<Policy>(element, sp);
                }
            }

            return true;
        }
    }
};

/**
 * @brief Partial specialization of `FieldBuiltInType` for trailing flexible (variable-length) arrays.
 *
 * Supports C-style flexible array members (`T[]` or `T[0]`, matched via `FlexibleArray`).
 * Because the array length is determined at runtime via @p CountGetter, compile-time `size`
 * is `0` and dynamic byte length is queried via `serialized_size(msg)`. Uses a fast
 * `std::memcpy` path when element size is 1 byte or when wire endianness matches host
 * native endianness.
 *
 * @tparam MemberPtr   Pointer-to-data-member identifying the trailing flexible array field
 *                     (must satisfy `MemberObjectPointer` and have a `FlexibleArray` member type).
 * @tparam Endian      Target wire byte order (`std::endian::big` or `std::endian::little`).
 * @tparam CountGetter Callable or member pointer invoked on `const Msg&` via `std::invoke`
 *                     to retrieve the runtime element count (must return an unsigned integer).
 */
/**
 * @brief `FieldBuiltInType` 针对末尾柔性数组（运行时变长数组）的偏特化版本。
 *
 * 支持标准 C 风格柔性数组（`T[]`）及零长数组扩展（`T[0]`，由 `FlexibleArray` 概念约束匹配）。
 * 由于元素个数在运行时通过 @p CountGetter 动态获取，其编译期静态大小 `size` 为 `0`，
 * 运行时实际占用字节数通过 `serialized_size(msg)` 计算。当单元素字节数小于 2 或协议字节序
 * 与本机一致时，启用 `std::memcpy` 批量拷贝优化路径。
 *
 * @tparam MemberPtr   指向末尾柔性数组成员变量的数据成员指针（需满足 `MemberObjectPointer` 且成员类型满足 `FlexibleArray`）。
 * @tparam Endian      目标协议字节序（`std::endian::big` 或 `std::endian::little`）。
 * @tparam CountGetter 可调用对象或成员指针，通过 `std::invoke(CountGetter, msg)` 获取运行时元素个数（必须返回无符号整数）。
 */
template <auto MemberPtr, std::endian Endian, auto CountGetter>
    requires MemberObjectPointer<MemberPtr> && FlexibleArray<typename MemberTraits<decltype(MemberPtr)>::member_type>
struct FieldBuiltInType<MemberPtr, Endian, CountGetter>
{
    using ClassType  = MemberTraits<decltype(MemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(MemberPtr)>::member_type;
    using ScalarType = FlexibleArrayTraits<std::remove_cv_t<MemberType>>::value_type;
    using Codec      = BuiltinTypeCodec<ScalarType, Endian>;

    static constexpr std::endian endianness = Endian;
    static constexpr FieldKind   field_kind = FieldKind::FlexibleArray;
    static constexpr std::size_t size       = 0u;

    /// @brief Deduces the unsigned integer count type returned by @p CountGetter for message type @p Msg.
    template <typename Msg>
    using value_type = std::remove_cvref_t<decltype(std::invoke(CountGetter, std::declval<const Msg&>()))>;

    static_assert(endianness == std::endian::little || endianness == std::endian::big);
    static_assert(std::is_array_v<MemberType> && std::extent_v<MemberType> == 0, "VariableArrayField requires a trailing T[] or T[0] member");
    static_assert(!std::is_const_v<ScalarType>, "VariableArrayField requires writable elements");
    static_assert(Codec::size > 0, "VariableArrayField: zero-sized elements are invalid");

    /**
     * @brief Computes the dynamic wire size in bytes occupied by this variable-length array field.
     *
     * @tparam Msg Message struct type (must match `ClassType`).
     * @param[in] msg Const reference to the message instance.
     * @return Total serialized byte count (`element_count(msg) * Codec::size`).
     */
    template <typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline std::size_t element_count(const Msg& msg) noexcept(noexcept(std::invoke(CountGetter, msg)))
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
    static inline std::size_t serialized_size(const Msg& msg) noexcept(noexcept(element_count(msg)))
    {
        return element_count(msg) * Codec::size;
    }

    static inline std::vector<ScalarType> get(std::span<const std::byte> raw)
    {
        const std::size_t       count = raw.size() / Codec::size;
        std::vector<ScalarType> result;
        result.reserve(count);

        for (std::size_t i = 0; i < count; ++i)
        {
            ScalarType value {};
            Codec::template deserialize<UncheckedPolicy>(raw, value);
            result.push_back(std::move(value));
        }
        return result;
    }

    static inline std::optional<std::vector<ScalarType>> try_get(std::span<const std::byte> raw)
    {
        if (raw.data() == nullptr || raw.size() % Codec::size != 0) [[unlikely]]
        {
            return std::nullopt;
        }

        const std::size_t       count = raw.size() / Codec::size;
        std::vector<ScalarType> result;
        result.reserve(count);

        for (std::size_t i = 0; i < count; ++i)
        {
            ScalarType value {};

            if (!Codec::template deserialize<CheckedPolicy>(raw, value)) [[unlikely]]
            {
                return std::nullopt;
            }

            result.push_back(std::move(value));
        }
        return result;
    }

    template <std::size_t ElementIndex>
    static inline ScalarType get_element(std::span<const std::byte> raw)
    {
        raw = raw.subspan(ElementIndex * Codec::size);

        ScalarType result {};
        Codec::template deserialize<UncheckedPolicy>(raw, result);
        return result;
    }

    template <std::size_t ElementIndex>
    static inline std::optional<ScalarType> try_get_element(std::span<const std::byte> raw)
    {
        if (raw.data() == nullptr || raw.size() % Codec::size != 0 || ElementIndex >= raw.size() / Codec::size) [[unlikely]]
        {
            return std::nullopt;
        }

        raw = raw.subspan(ElementIndex * Codec::size);
        ScalarType result {};
        if (!Codec::template deserialize<CheckedPolicy>(raw, result)) [[unlikely]]
        {
            return std::nullopt;
        }
        return result;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool deserialize(std::span<const std::byte>& sp, Msg& msg) noexcept
    {
        const std::size_t count = element_count(msg);

        if constexpr (Policy::check_bounds == true)
        {
            if (count > std::numeric_limits<std::size_t>::max() / Codec::size) [[unlikely]]
            {
                return false;
            }
        }

        if constexpr ((sizeof(ScalarType) < 2) || std::endian::native == endianness) // 对特殊的类型的优化
        {
            const std::size_t bytes = count * Codec::size;
            if (!wire_check_bounds<Policy>(sp, bytes)) [[unlikely]]
            {
                return false;
            }

            std::memcpy(&(msg.*MemberPtr), sp.data(), bytes);
            sp = sp.subspan(bytes);
        }
        else
        {
            auto& array = msg.*MemberPtr;
            for (std::size_t i = 0; i < count; ++i)
            {
                if constexpr (Policy::check_bounds == true)
                {
                    if (!Codec::template deserialize<Policy>(sp, array[i])) [[unlikely]]
                    {
                        return false;
                    }
                }
                else
                {
                    Codec::template deserialize<Policy>(sp, array[i]);
                }
            }
        }
        return true;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static inline bool serialize(const Msg& msg, std::span<std::byte>& sp) noexcept
    {
        const std::size_t count = element_count(msg);
        if constexpr (Policy::check_bounds == true)
        {
            if (count > std::numeric_limits<std::size_t>::max() / Codec::size) [[unlikely]]
            {
                return false;
            }
        }

        if constexpr ((sizeof(ScalarType) < 2) || std::endian::native == endianness) // 对特殊的类型的优化
        {
            const std::size_t bytes = count * Codec::size;
            if (!wire_has_bytes(sp, bytes)) [[unlikely]]
            {
                return false;
            }

            std::memcpy(sp.data(), &(msg.*MemberPtr), bytes);
            sp = sp.subspan(bytes);
        }
        else
        {
            const auto& array = msg.*MemberPtr;
            for (std::size_t i = 0; i < count; ++i)
            {
                if constexpr (Policy::check_bounds == true)
                {
                    if (!Codec::template serialize<Policy>(array[i], sp)) [[unlikely]]
                    {
                        return false;
                    }
                }
                else
                {
                    Codec::template serialize<Policy>(array[i], sp);
                }
            }
        }

        return true;
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
