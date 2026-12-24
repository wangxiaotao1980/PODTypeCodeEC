/***************************************************************************************************************************************************************
 * @file    ForFieldStructType.hpp 2026-12-18 15:18:44
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "CodeECBasic.hpp"

#include <span>

#include <optional>
#include <vector>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <auto MemberPtr, typename ElementSchema, auto CountGetter = nullptr>
    requires MemberObjectPointer<MemberPtr>
struct FieldStructType
{
    using ClassType  = MemberTraits<decltype(MemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(MemberPtr)>::member_type;
    using ScalarType = MemberType;
    using Codec      = StructTypeCodec<ScalarType, ElementSchema>;

    static constexpr FieldKind   field_kind = FieldKind::Scalar;
    /// @brief Fixed wire size of the integral field in bytes.
    static constexpr std::size_t size       = Codec::size; // 注意这里使用Codec::size 而不是 sizeof(ScalarType)

    static inline ScalarType get(std::span<const std::byte> sp) noexcept
    {
        ScalarType result {};
        Codec::template deserialize<UncheckedPolicy>(sp, result);
        return result;
    }

    static inline std::optional<ScalarType> try_get(std::span<const std::byte> sp) noexcept
    {
        if (!wire_check_bounds<CheckedPolicy>(sp, size)) [[unlikely]]
        {
            return std::nullopt;
        }

        ScalarType result {};

        if (!Codec::template deserialize<CheckedPolicy>(sp, result))[[unlikely]]
        {
            return std::nullopt;
        }
        return result;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(std::span<const std::byte>& sp, Msg& msg) noexcept
    {
        if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        {
            return false;
        }

        return Codec::template deserialize<Policy>(sp, msg.*MemberPtr);
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::span<std::byte>& sp) noexcept
    {
        if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        {
            return false;
        }

        return Codec::template serialize<Policy>(msg.*MemberPtr, sp);
    }
};

template <auto MemberPtr, typename ElementSchema, auto CountGetter>
    requires MemberObjectPointer<MemberPtr> && WireArray<typename MemberTraits<decltype(MemberPtr)>::member_type>
struct FieldStructType<MemberPtr, ElementSchema, CountGetter>
{
    using ClassType  = MemberTraits<decltype(MemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(MemberPtr)>::member_type;
    using ScalarType = ArrayTraits<MemberType>::value_type;
    using Codec      = StructTypeCodec<ScalarType, ElementSchema>;

    static constexpr FieldKind   field_kind = FieldKind::FixedArray;
    static constexpr std::size_t count      = ArrayTraits<MemberType>::count;
    static constexpr std::size_t size       = ElementSchema::size * count;  // 注意这里使用ElementSchema::size 而不是 sizeof(ScalarType)

    static inline std::array<ScalarType, count> get(std::span<const std::byte> sp) noexcept
    {
        std::array<ScalarType, count> result {};
        for (auto& element : result)
        {
            Codec::template deserialize<UncheckedPolicy>(sp, element);
        }
        return result;
    }

    static inline std::optional<std::array<ScalarType, count>> try_get(std::span<const std::byte> sp) noexcept
    {
        //if (!wire_check_bounds<CheckedPolicy>(sp, size)) [[unlikely]]
        //{
        //    return std::nullopt;
        //}

        std::array<ScalarType, count> result {};
        for (auto& element : result)
        {
            if (!Codec::template deserialize<UncheckedPolicy>(sp, element))[[unlikely]]
            {
                return std::nullopt;
            }
        }
        return result;
    }

    template <std::size_t ElementIndex>
    static inline ScalarType get_element(std::span<const std::byte> sp) noexcept
    {
        static_assert(ElementIndex < count, "array element index out of range");

        sp = sp.subspan(ElementIndex * Codec::size);
        ScalarType value {};
        Codec::template deserialize<UncheckedPolicy>(sp, value);
        return value;
    }

    template <std::size_t ElementIndex>
    static inline std::optional<ScalarType> try_get_element(std::span<const std::byte> sp) noexcept
    {
        static_assert(ElementIndex < count, "array element index out of range");
        if (!wire_check_bounds<CheckedPolicy>(sp, (ElementIndex + 1) * Codec::size)) [[unlikely]]
        {
            return std::nullopt;
        }

        sp = sp.subspan(ElementIndex * Codec::size);

        ScalarType value {};
        if (!Codec::template deserialize<UncheckedPolicy>(sp, value))[[unlikely]]
        {
            return std::nullopt;
        }
        return value;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(std::span<const std::byte>& sp, Msg& msg) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}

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

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool serialize(const Msg& msg, std::span<std::byte>& sp) noexcept
    {
        //if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        //{
        //    return false;
        //}

        const auto& array = msg.*MemberPtr;
        for (const auto& element : array)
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
};
/**
 * @brief Partial specialization of @c FieldStructType for flexible (variable-length) struct arrays.
 *
 * Handles trailing C-style flexible array members (@c T[] or @c T[0]) whose runtime element
 * count is retrieved via @p CountGetter. Each element is encoded and decoded sequentially
 * according to @p ElementSchema.
 *
 * @tparam MemberPtr     Pointer-to-member identifying the trailing flexible struct array field.
 * @tparam ElementSchema Schema descriptor type defining the wire layout of each array element.
 * @tparam CountGetter   Callable or member pointer returning the runtime element count from a @c ClassType instance.
 */
/**
 * @brief 针对结构体柔性数组（变长数组）成员的 @c FieldStructType 偏特化版本。
 *
 * 用于处理位于结构体末尾的 C 风格柔性数组成员（@c T[] 或 @c T[0]），其运行期元素个数通过
 * @p CountGetter 获取，每个元素均按照 @p ElementSchema 依次进行编解码。
 *
 * @tparam MemberPtr     指向末尾结构体柔性数组成员的成员变量指针。
 * @tparam ElementSchema 描述单个结构体元素字节流布局的 Schema 类型。
 * @tparam CountGetter   用于从 @c ClassType 实例中获取元素个数的可调用对象或成员指针。
 */
template <auto MemberPtr, typename ElementSchema, auto CountGetter>
    requires MemberObjectPointer<MemberPtr> && FlexibleArray<typename MemberTraits<decltype(MemberPtr)>::member_type>
struct FieldStructType<MemberPtr, ElementSchema, CountGetter>
{
    using ClassType  = MemberTraits<decltype(MemberPtr)>::class_type;
    using MemberType = MemberTraits<decltype(MemberPtr)>::member_type; // T[]
    using ScalarType = FlexibleArrayTraits<std::remove_cv_t<MemberType>>::value_type;
    using Codec      = StructTypeCodec<ScalarType, ElementSchema>;

    static constexpr FieldKind   field_kind = FieldKind::FlexibleArray;
    static constexpr std::size_t size       = 0u;

    template <typename Msg>
    using value_type = std::remove_cvref_t<decltype(std::invoke(CountGetter, std::declval<const Msg&>()))>;

    static_assert(std::is_array_v<MemberType> && std::extent_v<MemberType> == 0, "VariableArrayField requires a trailing T[] or T[0] member");
    static_assert(!std::is_const_v<ScalarType>, "VariableArrayField requires writable elements");
    static_assert(Codec::size > 0, "VariableArrayField: zero-sized elements are invalid");

    template <typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    [[nodiscard]] static std::size_t element_count(const Msg& msg) noexcept
    {
        using T = value_type<Msg>;
        static_assert(std::unsigned_integral<T>, "CountGetter must return an unsigned integral count");
        const T n = std::invoke(CountGetter, msg);
        return static_cast<std::size_t>(n);
    }

    template <typename Msg>
        requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    [[nodiscard]] static std::size_t serialized_size(const Msg& msg) noexcept
    {
        return element_count(msg) * Codec::size;
    }

    static std::vector<ScalarType> get(std::span<const std::byte> raw)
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

    static std::optional<std::vector<ScalarType>> try_get(std::span<const std::byte> raw)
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
    [[nodiscard]] static ScalarType get_element(std::span<const std::byte> raw) noexcept
    {
        raw = raw.subspan(ElementIndex * Codec::size);
        ScalarType       result {};
        Codec::template deserialize<UncheckedPolicy>(raw, result);
        return result;
    }

    template <std::size_t ElementIndex>
    [[nodiscard]] static std::optional<ScalarType> try_get_element(std::span<const std::byte> raw) noexcept
    {
        if (raw.data() == nullptr || raw.size() % Codec::size != 0 || ElementIndex >= (raw.size() / Codec::size)) [[unlikely]]
        {
            return std::nullopt;
        }

        raw = raw.subspan(ElementIndex * Codec::size);
        ScalarType       result {};
        if (!Codec::template deserialize<CheckedPolicy>(raw, result)) [[unlikely]]
        {
            return std::nullopt;
        }
        return result;
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg> requires std::same_as<std::remove_cvref_t<Msg>, ClassType>
    static bool deserialize(std::span<const std::byte>& sp, Msg& msg) noexcept
    {
        const std::size_t count = element_count(msg);

        if constexpr (Policy::check_bounds == true)
        {
            if (count > std::numeric_limits<std::size_t>::max() / Codec::size) [[unlikely]]
            {
                return false;
            }

            //const std::size_t bytes = count * Codec::size;
            //if (!wire_has_bytes(sp, bytes))[[unlikely]]
            //{
            //    return false;
            //}
        }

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
        return true;
    }

    /**
     * @brief Serializes @c element_count(msg) struct elements from @c msg.*MemberPtr into @p sp.
     *
     * Checks for integer multiplication overflow and sufficient output buffer capacity when
     * @c Policy::check_bounds is enabled before encoding each element sequentially.
     *
     * @tparam Policy Bounds-checking policy (defaults to @c CheckedPolicy).
     * @tparam Msg    Message struct type matching @c ClassType.
     * @param[in]     msg Source message instance containing the flexible array and its count.
     * @param[in,out] sp  Output byte span; advanced by @c serialized_size(msg) bytes upon success.
     * @return @c true if all elements are successfully serialized; @c false otherwise.
     */
    /**
     * @brief 将 @c msg.*MemberPtr 中的 @c element_count(msg) 个结构体元素序列化写入 @p sp。
     *
     * 当 @c Policy::check_bounds 为真时，会先检查字节总数乘法是否溢出以及输出缓冲区剩余容量是否充足，
     * 再逐个元素序列化写入。
     *
     * @tparam Policy 边界检查策略（默认为 @c CheckedPolicy）。
     * @tparam Msg    消息结构体类型（必须与 @c ClassType 一致）。
     * @param[in]     msg 包含柔性数组及其元素计数的源消息结构体实例。
     * @param[in,out] sp  输出可写字节视图；成功后向后推进 @c serialized_size(msg) 字节。
     * @return 全部元素序列化成功时返回 @c true；否则返回 @c false。
     */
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

            //const std::size_t bytes = count * Codec::size;
            //if (!wire_has_bytes(sp, bytes)) [[unlikely]]
            //{
            //    return false;
            //}
        }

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

        return true;
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
