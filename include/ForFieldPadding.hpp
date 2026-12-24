/***************************************************************************************************************************************************************
 * @file    ForFieldPadding.hpp 2026-11-24 14:51:32
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "CodeECBasic.hpp"

#include <cstddef>
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Schema field descriptor representing fixed-size padding bytes on the wire.
 *
 * Used to skip reserved, alignment, or unused bytes during deserialization and to
 * zero-fill the corresponding byte range during serialization without binding to any
 * member variable of the message struct.
 *
 * @tparam N Number of padding bytes. Must be greater than zero.
 */
/**
 * @brief 表示协议中固定长度填充字节（Padding）的字段描述符。
 *
 * 用于在反序列化时跳过保留位、对齐字节或未使用区域，并在序列化时将对应字节区域清零，
 * 不与消息结构体中的任何成员变量绑定。
 *
 * @tparam N 填充字节数，必须大于 0。
 */
template <std::size_t N>
struct FieldPadding
{
    static constexpr FieldKind   field_kind = FieldKind::Padding;

    /// @brief Fixed wire size of the padding field in bytes.
    static constexpr std::size_t size = N;

    static_assert(N != 0, "0 size FieldPadding no sense.");
    /**
     * @brief Advances the input byte span past the padding region.
     *
     * Verifies buffer bounds according to @p Policy and advances @p sp by @c size bytes,
     * ignoring the actual byte contents on the wire.
     *
     * @tparam Policy Bounds-checking policy (defaults to @c CheckedPolicy).
     * @tparam Msg    Target message type (unused).
     * @param[in,out] sp Input byte span; advanced by @c size bytes upon success.
     * @param[in]     msg Unused message instance parameter to satisfy the field interface.
     * @return @c true if sufficient bytes are available and skipped; @c false otherwise.
     */
    /**
     * @brief 在输入字节流中跳过指定长度的填充区域。
     *
     * 根据 @p Policy 检查缓冲区剩余长度是否足够，若满足则将 @p sp 向后推进 @c size 字节，
     * 不关心填充区域内的原始字节值。
     *
     * @tparam Policy 边界检查策略（默认为 @c CheckedPolicy）。
     * @tparam Msg    目标消息结构体类型（未使用）。
     * @param[in,out] sp  输入只读字节视图；成功后向后推进 @c size 字节。
     * @param[in]     msg 未使用的消息对象占位参数，用于统一字段接口签名。
     * @return 缓冲区字节数充足并成功跳过时返回 @c true；否则返回 @c false。
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool deserialize(std::span<const std::byte>& sp, Msg&) noexcept
    {
        if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        {
            return false;
        }

        sp = sp.subspan(size);
        return true;
    }
    /**
     * @brief Writes zero-initialized padding bytes into the output buffer.
     *
     * Verifies buffer bounds according to @p Policy, fills the next @c size bytes
     * with zeros (@c 0x00), and advances @p sp.
     *
     * @tparam Policy Bounds-checking policy (defaults to @c CheckedPolicy).
     * @tparam Msg    Source message type (unused).
     * @param[in]     msg Unused message instance parameter to satisfy the field interface.
     * @param[in,out] sp  Output byte span; advanced by @c size bytes upon success.
     * @return @c true if sufficient space is available and zero-filled; @c false otherwise.
     */
    /**
     * @brief 向输出缓冲区写入全零填充字节。
     *
     * 根据 @p Policy 检查缓冲区剩余空间，将接下来的 @c size 字节清零（@c 0x00），
     * 并将 @p sp 向后推进。
     *
     * @tparam Policy 边界检查策略（默认为 @c CheckedPolicy）。
     * @tparam Msg    源消息结构体类型（未使用）。
     * @param[in]     msg 未使用的消息对象占位参数，用于统一字段接口签名。
     * @param[in,out] sp  输出可写字节视图；成功后向后推进 @c size 字节。
     * @return 缓冲区空间充足并完成清零写入时返回 @c true；否则返回 @c false。
     */
    template <WirePolicy Policy = CheckedPolicy, typename Msg>
    static bool serialize(const Msg&, std::span<std::byte>& sp) noexcept
    {
        if (!wire_check_bounds<Policy>(sp, size)) [[unlikely]]
        {
            return false;
        }

        std::memset(sp.data(), 0, size);
        sp = sp.subspan(size);
        return true;
    }
};
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
