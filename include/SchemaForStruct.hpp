/***************************************************************************************************************************************************************
 * @file    SchemaForStruct.hpp 2026-12-20 14:58:37
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "CodeECBasic.hpp"
#include "ForFieldBuiltInType.hpp"
#include "ForFieldStructType.hpp"
#include "ForField8BitsPack.hpp"
#include "ForFieldPadding.hpp"
#include "ForFieldUnionType.hpp"

#include <cstddef>
#include <span>
#include <optional>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <typename... Fields>
struct Schema
{
    /// @brief Fixed wire header size in bytes (includes all fixed-size fields and `FieldPadding`; variable arrays contribute `0`).
    static constexpr std::size_t size                 = (Fields::size + ... + std::size_t { 0 });
    /// @brief Number of variable-length array fields in the schema (constrained at compile time to `0` or `1`).
    static constexpr std::size_t variable_field_count = (std::size_t { 0 } + ... + (Fields::field_kind == FieldKind::FlexibleArray ? 1u : 0u));
    /// @brief Whether this schema contains a trailing variable-length array field.
    static constexpr bool        has_variable_array   = (variable_field_count != 0);
    /// @brief Number of active logical fields (excludes `FieldPadding` descriptors).
    static constexpr std::size_t field_count          = (std::size_t { 0 } + ... + (Fields::field_kind == FieldKind::Padding ? 0u : 1u));
    /// @brief Total number of physical field descriptors (includes `FieldPadding`).
    static constexpr std::size_t physical_field_count = sizeof...(Fields);

    static_assert(variable_field_count <= 1, "Schema: only one variable array is allowed");
    static_assert(!has_variable_array || (std::tuple_element_t<sizeof...(Fields) - 1, std::tuple<Fields...>>::field_kind == FieldKind::FlexibleArray),
                  "Schema: variable array must be the last physical field"
                 );

private:
    /// @brief Maps a logical field index (skipping `FieldPadding`) to its physical index in @p Fields....
    template <std::size_t Index>
    [[nodiscard]] static consteval std::size_t physical_index() noexcept
    {
        static_assert(Index < field_count, "Schema: logical field index out of range");

        constexpr std::array<bool, physical_field_count> padding { Fields::field_kind == FieldKind::Padding... };
        std::size_t                                      logical = 0;
        for (std::size_t i = 0; i < physical_field_count; ++i)
        {
            if (!padding[i] && logical++ == Index)
            {
                return i;
            }
        }
        return physical_field_count; // Unreachable for valid Index
    }

public:
    /// @brief Retrieves the field descriptor type corresponding to logical index @p Index.
    template <std::size_t Index>
    using field_type = std::tuple_element_t<physical_index<Index>(), std::tuple<Fields...>>;

    /**
     * @brief Computes the starting byte offset of the @p Index-th logical field relative to the start of the message.
     *
     * @tparam Index Logical field index (`Index < field_count`).
     * @return Compile-time byte offset from the beginning of the serialized message.
     */
    template <std::size_t Index>
    [[nodiscard]] static consteval std::size_t offset() noexcept
    {
        constexpr std::array<std::size_t, physical_field_count> sizes { Fields::size... };
        constexpr std::size_t                                   physical = physical_index<Index>();
        std::size_t                                             pos      = 0;
        for (std::size_t i = 0; i < physical; ++i)
        {
            pos += sizes[i];
        }
        return pos;
    }

    /**
     * @brief Computes the total serialized byte size required for @p msg (fixed header plus optional trailing variable array).
     *
     * @tparam Msg Message struct type.
     * @param[in] msg Const reference to the message instance whose wire length is computed.
     * @return Exact total number of bytes required to serialize @p msg.
     * @throws std::length_error If Policy::check_bounds is true and adding the trailing array size overflows std::size_t.
     */
    template <typename Msg>
    [[nodiscard]] constexpr static std::size_t serialized_size(const Msg& msg) noexcept
    {
        std::size_t total = size;
        ([&]
         {
             if constexpr (Fields::field_kind == FieldKind::FlexibleArray)
             {
                 const auto extra = Fields::serialized_size(msg);
                 total += extra;
             }
         }(), ...);
        return total;
    }

    /**
     * @brief Raw-pointer fast path: directly decodes the @p Index-th fixed-size logical field without bounds checks.
     *
     * @tparam Index Logical field index (must not refer to a variable-length array field).
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw_ptr Read-only pointer to the first byte of the complete message buffer
     *                    (caller must ensure sufficient readable bytes are available).
     * @return The decoded field value in host byte order.
     */
    template <std::size_t Index>
    [[nodiscard]] static inline auto get(std::span<const std::byte> sp)
    {
        static_assert(Index < field_count, "Schema::get: field index out of range");
        return field_type<Index>::get(sp.subspan(offset<Index>()));
    }

    template <std::size_t Index>
    [[nodiscard]] static inline auto try_get(std::span<const std::byte> sp) 
        -> decltype(field_type<Index>::try_get(std::declval<std::span<const std::byte>>()))
    {
        if (!wire_check_bounds<CheckedPolicy>(sp, size))
        {
            return std::nullopt;
        }

        static_assert(Index < field_count, "Schema::get: field index out of range");
        return field_type<Index>::try_get(sp.subspan(offset<Index>()));
    }

    /**
     * @brief Raw-pointer fast path: directly decodes the @p ElementIndex-th element of the @p Index-th fixed-size array field.
     *
     * @tparam Index Logical field index (must refer to a fixed-size array field).
     * @tparam ElementIndex Compile-time array element index.
     * @param[in] raw_ptr Read-only pointer to the first byte of the complete message buffer.
     * @return The decoded array element in host byte order.
     */
    template <std::size_t Index, std::size_t ElementIndex>
    static inline auto get_element(std::span<const std::byte> sp)
    {
        static_assert(Index < field_count, "Schema::get_element: field index out of range");
        return field_type<Index>::template get_element<ElementIndex>(sp.subspan(offset<Index>()));
    }

    template <std::size_t Index, std::size_t ElementIndex>
    static inline auto try_get_element(std::span<const std::byte> sp) 
        -> decltype(field_type<Index>::template try_get_element<ElementIndex>(std::declval<std::span<const std::byte>>()))
    {
        if (!wire_check_bounds<CheckedPolicy>(sp, size))
        {
            return std::nullopt;
        }

        static_assert(Index < field_count, "Schema::get_element: field index out of range");
        return field_type<Index>::template try_get_element<ElementIndex>(sp.subspan(offset<Index>()));
    }

    template <std::size_t Index>
    [[nodiscard]] static inline std::span<const std::byte> view(std::span<const std::byte> sp) noexcept
    {
        static_assert(Index < field_count, "Schema::view: field index out of range");
        using Field = field_type<Index>;

        if constexpr (Field::field_kind == FieldKind::Union)
        {
            return Field::view(sp.subspan(offset<Index>()));
        }
        else if constexpr (Field::field_kind == FieldKind::FixedArray)
        {
            static_assert((sizeof(typename Field::ScalarType) < 2) || (Field::endianness == std::endian::native), "Schema::view only supports party");
            return Field::view(sp.subspan(offset<Index>()));
        }
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool deserialize(std::span<const std::byte>& sp, Msg& msg) noexcept((noexcept(Fields::template deserialize<Policy>(sp, msg)) && ...))
    {
        return (Fields::template deserialize<Policy>(sp, msg) && ...);
    }

    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool serialize(const Msg& msg, std::span<std::byte>& sp) noexcept((noexcept(Fields::template serialize<Policy>(msg, sp)) && ...))
    {
        return (Fields::template serialize<Policy>(msg, sp) && ...);
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
