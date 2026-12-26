# PODCodeEC

**A header-only C++20 binary codec library for explicitly defined wire formats.**

English | [简体中文](README_ZH_CN.md)

## Overview

PODCodeEC maps C++ data structures to binary protocol layouts using compile-time schemas. It is intended for applications that need precise control over field order, byte order, field widths, padding and the contents of a binary message.

A schema describes the **wire layout**, not the in-memory representation of the C++ object. The library encodes into caller-owned byte buffers and decodes into caller-owned objects using `std::span`.

Typical applications include network communication, industrial protocols, embedded systems, custom binary files and high-throughput messaging. Unlike self-describing formats, PODCodeEC assumes both parties know the schema.

## Features

- **Header-only and template-based:** no required third-party runtime dependency or runtime registration.
- **Compile-time layout:** fixed wire sizes, logical field indices and byte offsets.
- **Per-field byte order:** big-endian by default, with little-endian available on individual fields.
- **Scalar and array codecs:** 1-, 2-, 4- and 8-byte integers, enums, IEEE 754 floats, fixed C arrays and `std::array`.
- **Nested data:** fixed-size struct schemas and arrays of structs.
- **Bit packing:** specify MSB-first or LSB-first bit segments without relying on C++ bit-field storage layout.
- **Tagged unions:** select a union case using a tag and encode it into a fixed-size wire slot.
- **Explicit padding:** insert reserved bytes and reserved bit segments.
- **Flexible tails:** an optional trailing variable-length array (compiler extension; caller-owned storage).
- **Compile-time validation policies:** separate bounds and value-checking flags.
- **Selective access:** obtain a field or array element without decoding an entire message; eligible fields also expose raw byte views.
- **Allocation-conscious design:** ordinary codecs operate on caller-provided storage. Vector-returning flexible-tail accessors allocate.

## Requirements and integration

- C++20 features: concepts, templates, `std::span`, `std::endian`, `std::bit_cast`.
- Conventional big- or little-endian hosts with 8-bit bytes; IEEE 754 32-bit `float` and 64-bit `double`.
- GCC 14.2.0 in GNU C++20 mode was used for the functional tests described below. The source contains MSVC and GCC/Clang byte-swap branches; full cross-compiler compatibility has not been established.
- The base header declares a specialization for zero-length arrays, which are compiler extensions. Strict ISO C++20 mode with `-pedantic-errors` is not currently supported on GCC. Flexible arrays should be treated as an extension-dependent feature.

Place the seven headers together in an include directory using their original names. The unified entry point is:

```cpp
#include "SchemaForStruct.hpp"
```

No separate library binary is needed. For example, using GCC:

```sh
g++ -std=gnu++20 -O2 -I./include main.cpp -o demo
./demo
```

An example CMake integration for a GCC build (adapt directory paths and configure the consuming target for compiler extensions as needed):

```cmake
add_library(PODCodeEC INTERFACE)
target_include_directories(PODCodeEC INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(PODCodeEC INTERFACE cxx_std_20)

add_executable(demo main.cpp)
target_link_libraries(demo PRIVATE PODCodeEC)
set_target_properties(demo PROPERTIES CXX_EXTENSIONS ON)
```

## Quick start

The following example defines a 12-byte message with mixed byte order, an enum, padding and a fixed array.

```cpp
#include "SchemaForStruct.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

enum class Kind : std::uint8_t { sample = 1 };

struct Message {
    std::uint16_t version;
    Kind kind;
    std::uint32_t sequence;
    std::array<std::uint16_t, 2> samples;
};

using MessageSchema = Schema<
    FieldBuiltInType<&Message::version>,
    FieldBuiltInType<&Message::kind>,
    FieldPadding<1>,
    FieldBuiltInType<&Message::sequence, std::endian::little>,
    FieldBuiltInType<&Message::samples>
>;

static_assert(MessageSchema::size == 12);
static_assert(MessageSchema::field_count == 4);
static_assert(MessageSchema::physical_field_count == 5);
static_assert(MessageSchema::offset<2>() == 4);

int main() {
    const Message msg{0x1234, Kind::sample, 0x01020304,
                      {0xABCD, 0x5678}};

    std::array<std::byte, MessageSchema::size> buffer{};
    std::span<std::byte> out{buffer};

    if (!MessageSchema::serialize(msg, out) || !out.empty()) {
        return 1;
    }

    const auto sequence = MessageSchema::try_get<2>(buffer);
    const auto sample = MessageSchema::try_get_element<3, 0>(buffer);
    if (!sequence || *sequence != msg.sequence ||
        !sample || *sample != 0xABCD) {
        return 2;
    }

    std::span<const std::byte> in{buffer};
    Message decoded{};
    if (!MessageSchema::deserialize(in, decoded) || !in.empty()) {
        return 3;
    }

    return decoded.version == msg.version &&
           decoded.kind == msg.kind &&
           decoded.sequence == msg.sequence &&
           decoded.samples == msg.samples ? 0 : 4;
}
```

Encoded wire bytes:

```text
12 34 | 01 | 00 | 04 03 02 01 | AB CD 56 78
```

| Logical index | Offset | Field | Wire encoding | Size |
| ---: | ---: | --- | --- | ---: |
| 0 | 0 | version | Big-endian | 2 |
| 1 | 2 | kind | 1-byte enum | 1 |
| — | 3 | reserved | Zero padding | 1 |
| 2 | 4 | sequence | Little-endian | 4 |
| 3 | 8 | samples | Two big-endian integers | 4 |

The layout is determined by the schema, not by `sizeof(Message)`, member alignment or implicit compiler padding. There is no need to pack the entire struct.

## Architecture

```text
Schema<Fields...>
    ├── FieldBuiltInType   ── BuiltinTypeCodec
    ├── FieldStructType    ── StructTypeCodec ── fixed element schema
    ├── Field8BitsPack     ── BitsPart / BitPadding
    ├── FieldUnion         ── CaseBuiltin / CaseStruct
    └── FieldPadding

            serialize / deserialize
                       ↕
                std::span<std::byte>
```

### Field descriptors

| Descriptor | Purpose |
| --- | --- |
| `FieldBuiltInType<MemberPtr, Endian, CountGetter>` | Built-in scalar, fixed array or flexible tail; defaults to big-endian |
| `FieldStructType<MemberPtr, ElementSchema, CountGetter>` | Nested struct, fixed array or flexible array of fixed-size structs |
| `Field8BitsPack<Order, Parts...>` | Pack one or more bit segments into one byte |
| `BitsPart<Width, Getter, Setter>` | Describe a logical bit segment; getter returns `std::uint8_t` |
| `BitPadding<Width>` | Reserved bits; write zeros, ignore on decode |
| `FieldPadding<N>` | Reserved bytes; write zeros, skip on decode |
| `FieldUnion<UnionPtr, Selector, Cases...>` | Select a union alternative by its tag; use a fixed-size wire slot |
| `CaseBuiltin<Tag, UnionMemberPtr, Endian>` | Built-in scalar or fixed-array union case |
| `CaseStruct<Tag, UnionMemberPtr, ElementSchema>` | Struct or struct-array union case; use fixed-size, trivial members |

`BuiltinTypeCodec<T, Endian>` handles scalars and their byte-order conversion. `StructTypeCodec<T, ElementSchema>` delegates to a fixed-size nested schema; nested schemas containing direct flexible fields are rejected at compile time.

The supported scalar set excludes `bool` and includes supported integral types, enums with supported underlying integer types, `float` and `double`. Prefer fixed-width integer aliases and explicitly sized enums for portable protocols.

Strings, standard vectors, arbitrary pointers, `std::variant` and `std::optional` do not currently have built-in descriptors. Returning a vector from a flexible-tail accessor does not imply support for vector-backed message members.

## Schema API

| API | Description |
| --- | --- |
| `S::size` | Fixed wire size, including byte padding; a flexible tail contributes zero |
| `S::serialized_size(msg)` | Fixed header plus the runtime tail size; not overflow-safe in this revision |
| `S::field_count` | Logical field count, excluding byte padding |
| `S::physical_field_count` | Count of all physical descriptors |
| `S::has_variable_array` | Whether a direct flexible field exists |
| `S::variable_field_count` | Number of direct flexible fields (zero or one) |
| `S::field_type<I>` | Descriptor at logical index I |
| `S::offset<I>()` | Compile-time byte offset of logical field I |
| `S::serialize<Policy>(msg, out)` | Encode into a mutable byte span, returning bool |
| `S::deserialize<Policy>(in, msg)` | Decode from a read-only byte span, returning bool |
| `S::get<I>(bytes)` | Unchecked selective field access |
| `S::try_get<I>(bytes)` | Checked access returning an optional, requiring the entire fixed header |
| `S::get_element<I, J>(bytes)` | Unchecked selective array-element access |
| `S::try_get_element<I, J>(bytes)` | Checked selective array-element access |
| `S::view<I>(bytes)` | Non-owning raw byte view of an eligible field |

**Cursor semantics.** Encoding and decoding take spans by reference and advance them as fields are processed. Success means the schema processed its fields; there may be trailing bytes. For exact-frame processing, check both the bool result and whether the span is empty. On failure, the object, buffer and cursor may be partially modified; operations are not transactional.

Direct `get`, `get_element` and `view` calls require the caller to guarantee all offsets and lengths. Padding is excluded from logical indices, while a complete bit pack counts as one logical field. View lifetimes depend on the original byte buffer.

## Further examples

The following snippets build on the includes in the quick-start example; they can be used with the same unified header.

### Nested structs and fixed arrays

```cpp
struct Point {
    float x;
    float y;
};

using PointSchema = Schema<
    FieldBuiltInType<&Point::x>,
    FieldBuiltInType<&Point::y>
>;

struct Cloud {
    Point origin;
    std::array<Point, 2> samples;
};

using CloudSchema = Schema<
    FieldStructType<&Cloud::origin, PointSchema>,
    FieldStructType<&Cloud::samples, PointSchema>
>;

static_assert(PointSchema::size == 8);
static_assert(CloudSchema::size == 24);
static_assert(CloudSchema::offset<1>() == 8);
```

The size of `PointSchema` is its wire size (8 bytes). The outer schema composes it into a 24-byte message. Nested element schemas must have a fixed wire size; the current `StructTypeCodec` enforces this for ordinary nested fields.

### One-byte bit packing

```cpp
struct Bits {
    std::uint8_t priority : 3;
    std::uint8_t channel  : 4;
    std::uint8_t ready    : 1;
};

using Priority = BitsPart<3,
    [](const Bits& b) noexcept { return std::uint8_t(b.priority); },
    [](Bits& b, std::uint8_t v) noexcept { b.priority = v; }
>;
using Channel = BitsPart<4,
    [](const Bits& b) noexcept { return std::uint8_t(b.channel); },
    [](Bits& b, std::uint8_t v) noexcept { b.channel = v; }
>;
using Ready = BitsPart<1,
    [](const Bits& b) noexcept { return std::uint8_t(b.ready); },
    [](Bits& b, std::uint8_t v) noexcept { b.ready = v; }
>;

using MSB = Schema<
    Field8BitsPack<BitOrder::msb_first, Priority, Channel, Ready>
>;
using LSB = Schema<
    Field8BitsPack<BitOrder::lsb_first, Priority, Channel, Ready>
>;

bool bit_example() {
    const Bits bits{5, 9, 1};
    std::array<std::byte, 1> raw{};
    std::span<std::byte> out{raw};

    if (!MSB::serialize(bits, out) || raw[0] != std::byte{0xB3}) {
        return false;
    }

    out = raw;
    return LSB::serialize(bits, out) && raw[0] == std::byte{0xCD};
}
```

For the same field values, the resulting byte is:

```text
MSB first: [priority:101][channel:1001][ready:1] = 0xB3
LSB first: [ready:1][channel:1001][priority:101] = 0xCD
```

The displayed bits run from bit 7 to bit 0. The order controls the placement of complete bit segments, not the reversal of the bits within each value. The total segment width must not exceed eight bits. Use `BitPadding<N>` for explicit reserved bits. Unused bits are initialized to zero during encoding; reserved bits are not validated on decode. Getters must return `std::uint8_t`; setters should be non-throwing. In unchecked mode all getter values must fit their declared widths.

### Tagged unions

```cpp
enum class PayloadKind : std::uint8_t { small = 1, large = 2 };

union Payload {
    std::uint16_t small;
    std::uint32_t large;
};

struct Packet {
    PayloadKind kind;
    Payload payload;
};

using PacketSchema = Schema<
    FieldBuiltInType<&Packet::kind>,
    FieldUnion<
        &Packet::payload,
        [](const Packet& p) noexcept { return p.kind; },
        CaseBuiltin<PayloadKind::small, &Payload::small>,
        CaseBuiltin<PayloadKind::large, &Payload::large>
    >
>;

static_assert(PacketSchema::size == 5);

bool union_example() {
    const Packet msg{PayloadKind::small, Payload{.small = 0x1234}};
    std::array<std::byte, PacketSchema::size> buffer{};
    std::span<std::byte> out{buffer};

    if (!PacketSchema::serialize(msg, out) || !out.empty()) {
        return false;
    }

    std::span<const std::byte> in{buffer};
    Packet decoded{};
    return PacketSchema::deserialize(in, decoded) && in.empty() &&
           decoded.kind == PayloadKind::small &&
           decoded.payload.small == 0x1234;
}
```

```text
small case: 01 | 12 34 00 00
large case: 02 | xx xx xx xx
                 4-byte union slot
```

The slot is sized to the largest case, not `sizeof(Payload)`. Successful encoding pads the unused portion with zeros. The tag must precede the union field when decoding; the selector obtains the tag from the message. Before encoding, ensure that the active union member matches the tag. Use unique tags and fixed-size, trivial union members. `CaseStruct` can also describe a nested struct or an array of structs; do not use a flexible element schema in a union case.

In this revision, unknown tags are rejected under CheckedPolicy but may be accepted under FastPolicy/UncheckedPolicy. The optional-returning union accessors also contain compile-time defects; use checked full decoding for tagged unions.

### Raw byte views

```cpp
struct Bytes {
    std::array<std::uint8_t, 4> payload;
};

using BytesSchema = Schema<FieldBuiltInType<&Bytes::payload>>;

std::span<const std::byte> payload_view(
    std::span<const std::byte> frame) noexcept
{
    if (frame.size() < BytesSchema::size) {
        return {};
    }
    return BytesSchema::view<0>(frame);
}
```

The view is non-owning, does not allocate, and performs no endian conversion. Only fixed built-in arrays with one-byte elements or matching native byte order, and union slots, are supported by the current view API. Use the buffer only while its storage remains valid.

### Trailing flexible arrays (experimental)

```cpp
struct Tail {
    std::uint16_t count;
    std::uint16_t values[];
};

using TailSchema = Schema<
    FieldBuiltInType<&Tail::count>,
    FieldBuiltInType<&Tail::values, std::endian::big, &Tail::count>
>;

static_assert(TailSchema::size == 2);
static_assert(TailSchema::has_variable_array);

bool inspect_tail() {
    const std::array<std::byte, 6> frame{
        std::byte{0}, std::byte{2},
        std::byte{0}, std::byte{7},
        std::byte{0}, std::byte{9}
    };

    const auto count = TailSchema::try_get<0>(frame);
    const auto values = TailSchema::try_get<1>(frame);

    return count && values && values->size() == *count &&
           values->size() == 2 &&
           (*values)[0] == 7 && (*values)[1] == 9;
}
```

This example inspects a complete frame without instantiating or writing a flexible-array object. It uses the GNU flexible-array extension. A schema may contain at most one direct flexible field, and it must be the last physical descriptor. The unsigned CountGetter must be available before that field is decoded.

The selective tail getter derives the element count from the remaining frame length rather than calling CountGetter. Supply one exact frame, validate alignment and declared length, and enforce an application-level maximum before decoding or allocating the vector.

Full encode/decode requires separately verified object-storage capacity, valid element lifetimes and overflow-safe length calculations. The library does not receive the allocated element capacity. A valid wire span alone cannot make flexible-array writes safe. Prefer this read-only example until the capacity-management API is strengthened.

## Validation policies

| Policy | Bounds | Value flag | Intended use |
| --- | --- | --- | --- |
| `CheckedPolicy` (default) | on | on | External input with application validation |
| `FastPolicy` | off | on | Trusted ranges with field value checking |
| `UncheckedPolicy` | off | off | Previously validated internal data |

A custom type can satisfy the WirePolicy concept:

```cpp
struct CustomPolicy {
    static constexpr bool check_bounds = true;
    static constexpr bool check_values = false;
};

static_assert(WirePolicy<CustomPolicy>);
```

Use checked processing as the default; the value-checking flag currently applies primarily to bit-width validation on encoding. The library does not automatically validate general enum domains, magic values, numeric limits, reserved bytes or business-level constraints.

**Current caveat:** some composite codecs condition error propagation on `check_bounds`; therefore FastPolicy can ignore nested validation failures. Until fixed, do not rely on FastPolicy as a semantic validator. Even CheckedPolicy requires external checks for flexible-object capacity and protocol semantics.

## Performance characteristics

The library is designed to reduce runtime overhead through:

- Compile-time field layout and policy selection.
- Compiler byte-swapping intrinsics and compile-time byte-order branches.
- `memcpy`-based scalar access rather than unaligned typed loads from wire buffers.
- Bulk copies for compatible built-in arrays; per-element codecs for byte-order conversion.
- Direct access to fields at fixed offsets.
- Caller-managed output and destination objects.

The regular codecs need no internal heap allocations; flexible-tail getters returning vectors do. Zero-copy only describes the eligible byte-view interfaces, not all encoding and decoding.

No throughput or latency numbers are claimed here. A benchmark suite should compare scalar messages, opposite/native byte order arrays, bit packs, nested structs and tagged unions under all policies using equivalent validated inputs.

## Current limitations and development status

| Area | Status |
| --- | --- |
| Unified include | `SchemaForStruct.hpp` includes all field descriptors |
| Fixed nested layout | `StructTypeCodec` rejects schemas with direct flexible arrays |
| Bit-pack checked access | Truncated reads now correctly return `std::nullopt` |
| Flexible-object capacity | Object capacity is not checked; caller must validate it separately |
| Composite errors | Some paths discard child failures when bounds checking is disabled |
| Union cases | Fixed-size case constraints and lifetime constraints are not uniform; tag uniqueness is not enforced |
| Union optional access | `FieldUnion::try_get` and `CaseStruct::try_get_element` can fail to instantiate due to returning `false` |
| Dynamic size | Multiplication and addition in `serialized_size` are not overflow-safe |
| Unchecked access | Invalid spans or offsets violate preconditions; unsupported views are not fully constrained |
| Header portability | `ForFieldStructType.hpp` still needs an explicit `<functional>` include when used alone |
| Compiler extensions | Zero-length array support is incomplete on GCC; empty schemas are currently ill-formed |

Recommended next steps: introduce explicit flexible-object capacity, propagate every child failure independently of bounds policy, reject variable-length union cases, enforce unique tags and trivial case types, add overflow-safe sizing, tighten view constraints and add sanitizer/fuzz/benchmark coverage.

### Verification

Focused GCC 14.2.0 GNU C++20 tests verified the following:

- Mixed-endian scalar, enum, fixed-array and padding byte layout, round trip and logical offsets.
- Checked rejection of truncated fixed payloads.
- Nested struct and array encoding and decoding.
- MSB/LSB one-byte packs, including `0xB3` and `0xCD`, and nullopt on a truncated bit-pack access.
- Fixed-slot tagged-union encoding/decoding and eligible array byte views.
- Flexible-tail read-only access and compile-time rejection of nested flexible schemas through StructTypeCodec.
- The remaining FastPolicy failure-propagation and unknown-tag defects, union optional instantiation errors, and independent-header include issue were reproduced.

These checks are not exhaustive or performance measurements. MSVC, Clang, full flexible-tail allocation/lifetime handling and all sanitizer paths remain unverified.

## Header layout

```text
SchemaForStruct.hpp       # Unified entry point, schema and field access
CodeECBasic.hpp           # Type traits, concepts, policies, primitive codecs
ForFieldBuiltInType.hpp   # Scalars and built-in arrays
ForFieldStructType.hpp    # Nested structs and struct arrays
ForField8BitsPack.hpp     # One-byte bit packing
ForFieldPadding.hpp       # Explicit byte padding
ForFieldUnionType.hpp     # Tagged unions and cases
```

## Author and license

Author: **Wang Xiaotao** (`wangxiaotao1980@gmail.com`).

The supplied headers do not establish a license. Refer to the repository's actual LICENSE, if provided, before redistribution or reuse.
