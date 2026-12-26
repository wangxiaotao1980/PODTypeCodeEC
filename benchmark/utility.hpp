/***************************************************************************************************************************************************************
 * @file    utility.hpp 2026-12-24 21:17:37
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#pragma once
#include "SchemaForStruct.hpp"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <typename T>
concept WireEnum = std::is_enum_v<T> && WireInteger<std::underlying_type_t<T>>;

template <typename T>
concept WireScalar = WireInteger<T> || WireEnum<T>;

template <std::endian TargetEndian, WireScalar T>
[[nodiscard]] inline constexpr T convert_endian(T val) noexcept
{
    if constexpr (std::endian::native == TargetEndian)
    {
        return val;
    }
    else
    {
        return byte_swap_integral(val);
    }
}

template <WireScalar T>
[[nodiscard]] inline constexpr T host_to_big(T val) noexcept
{
    return convert_endian<std::endian::big>(val);
}

template <WireScalar T>
[[nodiscard]] inline constexpr T host_to_little(T val) noexcept
{
    return convert_endian<std::endian::little>(val);
}

template <WireScalar T>
[[nodiscard]] inline constexpr T big_to_host(T val) noexcept
{
    return convert_endian<std::endian::big>(val);
}

template <WireScalar T>
[[nodiscard]] inline constexpr T little_to_host(T val) noexcept
{
    return convert_endian<std::endian::little>(val);
}

constexpr std::size_t sample_count = 1024;

inline std::uint64_t next(std::uint64_t& seed) noexcept
{
    seed   += UINT64_C(0x9e3779b97f4a7c15);
    auto z = seed;
    z      = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z      = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}

template <class T>
static T value(std::uint64_t& seed)
{
    if constexpr (std::is_floating_point_v<T>)
    {
        return static_cast<T>(next(seed) % 1'000'001u) / T(16) - T(30'000);
    }
    else
    {
        return static_cast<T>(next(seed));
    }
}

enum class Kind : std::uint8_t
{
    A = 1, B = 2, C = 3
};

struct Header
{
    std::uint16_t version;
    std::uint32_t sequence;
    std::uint64_t timestamp;
    float         temperature;
    double        price;
    Kind          kind;
    bool          operator==(const Header&) const = default;
};

using HeaderSchema = Schema<
    FieldBuiltInType<&Header::version, std::endian::big>,
    FieldPadding<1>,
    FieldBuiltInType<&Header::sequence, std::endian::little>,
    FieldBuiltInType<&Header::timestamp, std::endian::big>,
    FieldBuiltInType<&Header::temperature, std::endian::big>,
    FieldBuiltInType<&Header::price, std::endian::little>,
    FieldBuiltInType<&Header::kind>
>;
static_assert(HeaderSchema::size == 28);

inline Header make_header(std::uint64_t& seed)
{
    return { value<std::uint16_t>(seed),
             value<std::uint32_t>(seed),
             value<std::uint64_t>(seed),
             value<float>(seed),
             value<double>(seed),
             static_cast<Kind>(1 + next(seed) % 3) };
}

inline std::byte* serialize_Header(const Header& t, std::byte* p) noexcept
{
    const std::uint16_t version     = host_to_big(t.version);
    const std::uint32_t sequence    = t.sequence;
    const std::uint64_t timestamp   = host_to_big(t.timestamp);
    const uint32_t      temperature = host_to_big(std::bit_cast<uint32_t>(t.temperature));
    const uint64_t      price       = std::bit_cast<uint64_t>(t.price);
    const uint8_t       kind        = static_cast<uint8_t>(t.kind);

    std::memcpy(p + 0, &version, 2);
    std::memset(p + 2, 0, 1);
    std::memcpy(p + 3, &sequence, 4);
    std::memcpy(p + 7, &timestamp, 8);
    std::memcpy(p + 15, &temperature, 4);
    std::memcpy(p + 19, &price, 8);
    std::memcpy(p + 27, &kind, 1);

    return p + 28;
}

inline const std::byte* deserialize_Header(const std::byte* p, Header& t) noexcept
{
    std::uint16_t version     = 0;
    std::uint32_t sequence    = 0;
    std::uint64_t timestamp   = 0;
    std::uint32_t temperature = 0;
    std::uint64_t price       = 0;
    std::uint8_t  kind        = 0;

    std::memcpy(&version, p + 0, 2);
    std::memcpy(&sequence, p + 1 + 2, 4);
    std::memcpy(&timestamp, p + 1 + 6, 8);
    std::memcpy(&temperature, p + 1 + 14, 4);
    std::memcpy(&price, p + 1 + 18, 8);
    std::memcpy(&kind, p + 1 + 26, 1);

    t.version     = big_to_host(version);
    t.sequence    = little_to_host(sequence);
    t.timestamp   = big_to_host(timestamp);
    t.temperature = std::bit_cast<float>(big_to_host(temperature));
    t.price       = std::bit_cast<double>(little_to_host(price));
    t.kind        = static_cast<Kind>(kind);

    return p + 28;
}

struct Record
{
    std::uint32_t id;
    float         x;
    float         y;
    std::uint16_t flags;
    bool          operator==(const Record&) const = default;
};

using RecordSchema = Schema<
    FieldBuiltInType<&Record::id, std::endian::big>,
    FieldBuiltInType<&Record::x, std::endian::little>,
    FieldBuiltInType<&Record::y, std::endian::big>,
    FieldBuiltInType<&Record::flags, std::endian::big>>;
static_assert(RecordSchema::size == 14);

inline Record make_record(std::uint64_t& seed)
{
    return { value<std::uint32_t>(seed),
             value<float>(seed),
             value<float>(seed),
             value<uint16_t>(seed)
            };
}

inline std::byte* serialize_Record(const Record& t, std::byte* p) noexcept
{
    const std::uint32_t id    = host_to_big(t.id);
    const float         x     = t.x;
    const float         y     = std::bit_cast<float>(host_to_big(std::bit_cast<uint32_t>(t.y)));
    const std::uint16_t flags = host_to_big(t.flags);

    std::memcpy(p + 0, &id, 4);
    std::memcpy(p + 4, &x, 4);
    std::memcpy(p + 8, &y, 4);
    std::memcpy(p + 12, &flags, 2);

    return p + 14;
}

inline const std::byte* deserialize_Record(const std::byte* p, Record& t) noexcept
{
    std::uint32_t id    = 0;
    uint32_t      x     = 0;
    uint32_t      y     = 0;
    std::uint16_t flags = 0;

    std::memcpy(&id, p + 0, 4);
    std::memcpy(&x, p + 4, 4);
    std::memcpy(&y, p + 8, 4);
    std::memcpy(&flags, p + 12, 2);

    t.id    = big_to_host(id);
    t.x     = std::bit_cast<float>(x);
    t.y     = std::bit_cast<float>(big_to_host(y));
    t.flags = big_to_host(flags);

    return p + 14;
}

class Empty
{};

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
