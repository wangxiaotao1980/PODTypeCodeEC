/***************************************************************************************************************************************************************
 * @file    PodCodeEC.hpp 2026-11-19 11:58:08
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once

#include "ForFieldPadding.hpp"
#include "PodCodeECBase.hpp"

#include <span>
#include <stdexcept>
#include <tuple>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Compile-time protocol message layout descriptor and serialization/deserialization engine.
 *
 * Composes a sequence of field descriptors @p Fields... into a complete wire message specification, providing:
 * - **Compile-time layout computation**: Automatically filters out `FieldPadding`, mapping logical field
 *   indices to physical indices and exact compile-time byte offsets via `offset<Index>()`.
 * - **Static structural validation**: Enforces at compile time that at most one variable-length array
 *   field is present and that it appears strictly as the final physical field.
 * - **Zero-copy random access**: Directly inspects individual fields without deserializing the entire
 *   packet via `get<Index>`, `get_element<Index, ElemIdx>`, and `view<Index>`.
 * - **Stream serialization & in-place conversion**: Expands `deserialize`, `serialize`, and `convert_in_place`
 *   sequentially across all fields using C++17 fold expressions.
 *
 * @tparam Fields Parameter pack of field descriptors composing the protocol message
 *                (e.g., `FieldInteger`, `FieldPadding`, `VariableArrayFieldImpl`).
 * @see FieldInteger, FieldFloat, FieldEnum, FieldPadding, FieldNested, FieldUnion,
 *      FixedArrayFieldImpl, FixedBytesField, VariableArrayFieldImpl
 */
template <typename... Fields>
struct Schema
{
    /// @brief Fixed wire header size in bytes (includes all fixed-size fields and `FieldPadding`; variable arrays contribute `0`).
    static constexpr std::size_t size = (Fields::size + ... + std::size_t { 0 });
    /// @brief Number of variable-length array fields in the schema (constrained at compile time to `0` or `1`).
    static constexpr std::size_t variable_field_count = (std::size_t { 0 } + ... + (is_variable_array_field_v<Fields> ? 1u : 0u));
    /// @brief Whether this schema contains a trailing variable-length array field.
    static constexpr bool        has_variable_array   = (variable_field_count != 0);
    /// @brief Number of active logical fields (excludes `FieldPadding` descriptors).
    static constexpr std::size_t field_count          = (std::size_t { 0 } + ... + (is_field_padding_v<Fields> ? 0u : 1u));
    /// @brief Total number of physical field descriptors (includes `FieldPadding`).
    static constexpr std::size_t physical_field_count = sizeof...(Fields);


    static_assert(variable_field_count <= 1, "Schema: only one variable array is allowed");
    static_assert(!has_variable_array || is_variable_array_field_v<std::tuple_element_t<sizeof...(Fields) - 1, std::tuple<Fields...>>>,
                  "Schema: variable array must be the last physical field");

private:
    /// @brief Maps a logical field index (skipping `FieldPadding`) to its physical index in @p Fields....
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
        std::size_t                                             pos = 0;
        for (std::size_t i = 0; i < physical; ++i)
        {
            pos += sizes[i];
        }
        return pos;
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
    template <std::size_t Index, WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static inline auto get(const std::byte* raw_ptr)
    {
        static_assert(Index < field_count, "Schema::get: field index out of range");
        static_assert(!is_variable_array_field_v<field_type<Index>>,
                      "Schema::get: variable array requires get<Index>(std::span)");
        return field_type<Index>::template get<Policy>(raw_ptr + offset<Index>());
    }

    /**
     * @brief Bounds-checked random access from a byte span: decodes the @p Index-th logical field
     *        (supports both fixed-size and variable-length array fields).
     *
     * @tparam Index Logical field index.
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw Read-only byte span covering the entire message.
     * @return The decoded field value in host byte order (returns `std::vector` for variable-length arrays).
     * @throws std::out_of_range If `Policy::check_bounds` is `true` and @p raw is too small to hold the field.
     */
    template <std::size_t Index, WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static auto get(const std::span<const std::byte> raw)
    {
        static_assert(Index < field_count, "Schema::get: field index out of range");
        using Field = field_type<Index>;
        constexpr auto pos = offset<Index>();

        if constexpr (is_variable_array_field_v<Field>)
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (pos > raw.size()) [[unlikely]]
                {
                    throw std::out_of_range("Schema::get() variable array offset out of range");
                }
            }

            return Field::template get<Policy>(raw.subspan(pos));
        }
        else
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (pos > raw.size() || Field::size > raw.size() - pos) [[unlikely]]
                {
                    throw std::out_of_range("Schema::get() field range is out of range");
                }
            }
            return Field::template get<Policy>(raw.data() + pos);
        }
    }

    /**
     * @brief Raw-pointer fast path: directly decodes the @p ElementIndex-th element of the @p Index-th fixed-size array field.
     *
     * @tparam Index Logical field index (must refer to a fixed-size array field).
     * @tparam ElementIndex Compile-time array element index.
     * @param[in] raw_ptr Read-only pointer to the first byte of the complete message buffer.
     * @return The decoded array element in host byte order.
     */
    template <std::size_t Index, std::size_t ElementIndex, WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static inline auto get_element(const std::byte* raw_ptr)
    {
        static_assert(Index < field_count, "Schema::get_element: field index out of range");
        using Field = field_type<Index>;
        static_assert(!is_variable_array_field_v<Field>,
                      "Schema::get_element: variable array requires span overload");
        return Field::template get_element<ElementIndex, Policy>(raw_ptr + offset<Index>());
    }

    /**
     * @brief Bounds-checked random access to a single array element from a byte span
     *        (supports both fixed-size and variable-length array fields).
     *
     * @tparam Index Logical field index.
     * @tparam ElementIndex Compile-time array element index.
     * @tparam Policy Validation policy satisfying `WirePolicy` (defaults to `CheckedPolicy`).
     * @param[in] raw Read-only byte span covering the entire message.
     * @return The decoded array element in host byte order.
     * @throws std::out_of_range If `Policy::check_bounds` is `true` and @p raw is too small or @p ElementIndex is out of bounds.
     */
    template <std::size_t Index, std::size_t ElementIndex, WirePolicy Policy = CheckedPolicy>
    [[nodiscard]] static inline auto get_element(std::span<const std::byte> raw)
    {
        static_assert(Index < field_count, "Schema::get_element: field index out of range");
        using Field = field_type<Index>;
        constexpr auto pos = offset<Index>();

        if constexpr (is_variable_array_field_v<Field>)
        {
            if constexpr (Policy::check_bounds == true)
            {
                if (pos > raw.size()) [[unlikely]]
                {
                    throw std::out_of_range("Schema::get_element() variable array offset out of range");
                }
            }
            return Field::template get_element<ElementIndex, Policy>(raw.subspan(pos));
        }
        else
        {
            static_assert(ElementIndex < Field::count, "Schema::get_element: array element index out of range");
            constexpr auto elem_pos = pos + ElementIndex * Field::Codec::size;
            if constexpr (Policy::check_bounds == true)
            {
                if (elem_pos > raw.size() || Field::Codec::size > raw.size() - elem_pos) [[unlikely]]
                {
                    throw std::out_of_range("Schema::get_element() element range is out of range");
                }
            }

            return Field::template get_element<ElementIndex, Policy>(raw.data() + pos);
        }
    }

    /**
     * @brief Returns a zero-copy fixed-extent std::span over the @p Index-th FixedBytesField.
     *
     * @tparam Index Logical field index (must correspond to a FixedBytesField).
     * @param[in] raw_ptr Read-only pointer to the first byte of the complete message buffer.
     * @return A std::span<const std::byte, Field::size> referencing the field's raw bytes in place.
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
     * @brief Computes the total serialized byte size required for @p msg (fixed header plus optional trailing variable array).
     *
     * @tparam Policy Validation policy satisfying WirePolicy (defaults to CheckedPolicy).
     * @tparam Msg Message struct type.
     * @param[in] msg Const reference to the message instance whose wire length is computed.
     * @return Exact total number of bytes required to serialize @p msg.
     * @throws std::length_error If Policy::check_bounds is true and adding the trailing array size overflows std::size_t.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    [[nodiscard]] constexpr static std::size_t serialized_size(const Msg& msg)
    {
        std::size_t total = size;
        ([&]
         {
             if constexpr (is_variable_array_field_v<Fields>)
             {
                 const auto extra = Fields::serialized_size(msg);
                 if constexpr (Policy::check_bounds == true)
                 {
                     if (extra > std::numeric_limits<std::size_t>::max() - total) [[unlikely]]
                     {
                         throw std::length_error("Schema::serialized_size: overflow");
                     }
                 }
                 total += extra;
             }
         }(), ...);
        return total;
    }

    /**
     * @brief Deserializes a complete message @p msg sequentially from the byte stream [p, end).
     *
     * @tparam Policy Validation policy satisfying WirePolicy (defaults to CheckedPolicy).
     * @tparam Msg Target message struct type.
     * @param[in,out] p Current read cursor; advances to the end of the decoded message on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @param[out] msg Reference to the destination message struct receiving the decoded fields.
     * @return true if the buffer is valid and every field deserializes successfully; false otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool deserialize(const std::byte*& p, const std::byte* end, Msg& msg) noexcept(
        (noexcept(Fields::template deserialize<Policy>(p, end, msg)) && ...))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        return (Fields::template deserialize<Policy>(p, end, msg) && ...);
    }

    /**
     * @brief Serializes @p msg sequentially into the byte stream [p, end).
     *
     * @tparam Policy Validation policy satisfying WirePolicy (defaults to CheckedPolicy).
     * @tparam Msg Source message struct type.
     * @param[in] msg Const reference to the source message struct to serialize.
     * @param[in,out] p Current write cursor; advances by serialized_size(msg) bytes on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return true if the buffer has sufficient space and every field serializes successfully; false otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool serialize(const Msg& msg, std::byte*& p, const std::byte* end) noexcept(
        (noexcept(Fields::template serialize<Policy>(msg, p, end)) && ...))
    {
        
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }


        return (Fields::template serialize<Policy>(msg, p, end) && ...);
    }

    /**
     * @brief Performs an in-place endianness conversion sequentially across all fields in [p, end).
     *
     * @tparam Policy Validation policy satisfying WirePolicy (defaults to CheckedPolicy).
     * @param[in,out] p Current buffer cursor; advances to the end of the converted message on success.
     * @param[in] end Past-the-end sentinel pointer marking the end of the buffer.
     * @return true if the buffer is valid and every field converts successfully; false otherwise.
     */
    template <WirePolicy Policy = CheckedPolicy>
    static bool convert_in_place(std::byte*& p, const std::byte* end) noexcept((noexcept(Fields::template convert_in_place<Policy>(p, end)) && ...))
    {
        if (!wire_check_bounds<Policy>(p, end, size)) [[unlikely]]
        {
            return false;
        }

        return (Fields::template convert_in_place<Policy>(p, end) && ...);
    }
};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
