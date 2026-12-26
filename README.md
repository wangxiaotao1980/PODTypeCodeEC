# PODTypeCodeEC

**A lightweight, schema-driven binary codec for C++20.**

English | [简体中文](README_ZH_CN.md)

PODTypeCodeEC maps plain C++ message structures to explicitly defined binary wire layouts. Declare the fields, their order, byte order, reserved bytes, and discriminated union cases once; use the same schema for serialization, deserialization, wire-size calculation, and selective field access.

It is particularly useful for existing binary protocols, network headers, market-data messages, telemetry, and fixed-layout records where the wire format—not a library-defined container format—is the contract.

## Why PODTypeCodeEC?

- **Header-only:** no runtime serialization dependency, code-generation step, or schema compiler.
- **Explicit wire format:** independent of the compiler's implicit struct padding and member offsets. Each field can specify its own endianness.
- **Compile-time composition:** reusable schemas, member pointers, concepts, and compile-time field offsets.
- **Caller-owned buffers:** encode and decode through advancing `std::span` cursors.
- **Selective access:** read individual fields or array elements without constructing an entire message; supported byte views can borrow the original buffer.
- **Performance-oriented implementation:** compile-time byte-order selection, byte-swap intrinsics, and bulk copies for compatible built-in arrays.
- **Configurable checks:** use the default checked path or explicitly choose a policy for prevalidated data.

This library is not an automatic object serializer, a self-describing wire format, or a replacement for application-level message validation. It does not transmit type names, schema information, or object graphs.

## Requirements and integration

- A compiler and standard library supporting C++20 (including concepts, `std::span`, `std::endian`, and `std::bit_cast`).
- Conventional little- or big-endian hosts; IEEE 754 binary32 and binary64 representations for `float` and `double`.
- Flexible-array members require compiler extensions; ordinary fixed-size schemas do not.
- To build the repository's test and benchmark executables: CMake 3.28.3 or newer, Google Test/Google Mock, and Google Benchmark.

Clone the repository and add its `include/` directory to your project's include path:

```sh
git clone https://github.com/wangxiaotao1980/PODTypeCodeEC.git
```

For a simple CMake integration (assuming the repository is located in `third_party/PODTypeCodeEC`):

```cmake
target_compile_features(my_app PRIVATE cxx_std_20)
target_include_directories(my_app PRIVATE third_party/PODTypeCodeEC/include)
```

Include `SchemaForStruct.hpp` to use the complete schema interface. The library's current public types are in the global namespace. Its top-level CMake project builds the test and benchmark executables rather than exporting an installable library target.

## Quick start

A protocol header contains a big-endian 16-bit message type, two reserved bytes, and a little-endian 32-bit sequence number:

```cpp
#include <array>
#include <cassert>
#include <cstdint>
#include <span>
#include "SchemaForStruct.hpp"

struct Header {
    std::uint16_t type;
    std::uint32_t sequence;
};

using HeaderSchema = Schema<
    FieldBuiltInType<&Header::type>,
    FieldPadding<2>,
    FieldBuiltInType<&Header::sequence, std::endian::little>
>;

static_assert(HeaderSchema::size == 8);
static_assert(HeaderSchema::field_count == 2);
static_assert(HeaderSchema::physical_field_count == 3);
static_assert(HeaderSchema::offset<1>() == 4);

int main() {
    Header message{0x1234, 0x01020304};
    std::array<std::byte, HeaderSchema::size> buffer{};

    std::span<std::byte> output{buffer};
    if (!HeaderSchema::serialize(message, output) || !output.empty())
        return 1;

    // Wire bytes: 12 34 00 00 04 03 02 01

    std::span<const std::byte> input{buffer};
    const auto type = HeaderSchema::try_get<0>(input);
    assert(type && *type == 0x1234);
    assert(HeaderSchema::get<1>(input) == 0x01020304);

    Header decoded{};
    if (!HeaderSchema::deserialize(input, decoded) || !input.empty())
        return 2;

    assert(decoded.type == message.type);
    assert(decoded.sequence == message.sequence);
}
```

Compile and run from the repository root:

```sh
c++ -std=c++20 -Iinclude example.cpp -o example
./example
```

### How the wire layout is defined

| Descriptor | Wire offset | Length | Encoding |
| --- | ---: | ---: | --- |
| `type` | 0 | 2 | Big-endian |
| `FieldPadding<2>` | 2 | 2 | Zero on write; ignored on read |
| `sequence` | 4 | 4 | Little-endian |

The schema, not `sizeof(Header)`, determines the wire size. Padding descriptors count toward physical wire offsets but do not occupy logical field indices. You do not need packed C++ structures to define a packed wire format.

## Supported field descriptors

| Descriptor | Supported use |
| --- | --- |
| `FieldBuiltInType<Member, Endian, CountGetter>` | Integer, character, enum, IEEE 754 float/double, fixed C array or `std::array`, trailing flexible array |
| `FieldStructType<Member, ElementSchema, CountGetter>` | Nested structure, fixed array of structures, trailing flexible array of structures |
| `Field8BitsPack<Order, Parts...>` | Multiple bit segments within one byte using getter/setter pairs |
| `BitsPart<Width, Getter, Setter>` | One unsigned bit segment, with a `uint8_t` getter |
| `BitPadding<Width>` | Reserved bits, written as zero and ignored on read |
| `FieldPadding<N>` | Explicit reserved wire bytes |
| `FieldUnion<Member, Selector, Cases...>` | Fixed-width tagged union |
| `CaseBuiltin<Tag, Member, Endian>` | Union alternative containing a built-in scalar or fixed array |
| `CaseStruct<Tag, Member, ElementSchema>` | Union alternative containing a structure or fixed structure array |

Built-in integer types must be 1, 2, 4, or 8 bytes; `bool` is excluded. Enum values use their underlying integer representation. Prefer explicitly sized integer types and explicitly sized enum underlying types for portable protocols. The default byte order for built-in descriptors and codecs is big-endian.

Use `Field8BitsPack` for individual flags. General-purpose `std::string`, `std::vector` members, pointers, polymorphic types, arbitrary multidimensional arrays, and dynamic object graphs are not built-in schema field types.

## Schema and codec API

| API | Purpose |
| --- | --- |
| `Schema::size` | Fixed wire size in bytes, excluding the contents of a trailing flexible array |
| `Schema::serialized_size(msg)` | Fixed size plus dynamic tail size, if present |
| `Schema::field_count` | Number of logical fields, excluding byte padding |
| `Schema::physical_field_count` | Number of descriptors, including byte padding |
| `Schema::variable_field_count`, `has_variable_array` | Compile-time flexible-array metadata |
| `Schema::field_type<I>`, `offset<I>()` | Descriptor type and wire byte offset for a logical field |
| `Schema::serialize<Policy>(msg, output)` | Encode to a mutable byte span; return `bool` |
| `Schema::deserialize<Policy>(input, msg)` | Decode from a read-only byte span; return `bool` |
| `Schema::get<I>(input)`, `try_get<I>(input)` | Read a single logical field; checked form returns `std::optional` where supported |
| `Schema::get_element<I, J>(input)`, `try_get_element<I, J>(input)` | Access an array element at compile-time index J, where supported |
| `Schema::view<I>(input)` | Borrow raw bytes for supported fixed fields (see below) |
| `CaseBuiltin::get_element<J>(slot)`, `CaseStruct::get_element<J>(slot)` | Read a fixed-array union case element after validating the active tag and length |
| `CaseBuiltin::try_get_element<J>(slot)`, `CaseStruct::try_get_element<J>(slot)` | Checked fixed-array union case element access; returns an optional value |

`serialize` and `deserialize` take the span **by reference** and advance it as bytes are processed. Keep a separate copy if you need the original span. Successful processing does not itself guarantee the entire supplied input was consumed. When a frame must contain exactly one message, check the remaining span.

A failed operation is **not transactional**: prior fields, the buffer, the destination object, and the cursor may already have changed. Decode into a temporary object where all-or-nothing application behavior is required.

Single-field methods use spans by value and do not advance the caller's span. `get`, `get_element`, and `view` require the caller to provide enough bytes. Schema-level checked access first checks the complete fixed header, not merely the requested field.

### Low-level codecs

Use `BuiltinTypeCodec<T, Endian>` for individual scalar values and `StructTypeCodec<T, ElementSchema>` for fixed-size nested schemas. Both expose `size`, `serialize<Policy>(value, output)`, and `deserialize<Policy>(input, value)`. The lower-level `read_integral_from_memory` and `write_integral_to_memory` primitives assume sufficient bytes.

## Examples

The following declarations can be placed after including `SchemaForStruct.hpp`, `<array>`, and `<cstdint>`.

### Fixed arrays and nested structures

```cpp
struct Level {
    std::int32_t price;
    std::uint32_t quantity;
};

using LevelSchema = Schema<
    FieldBuiltInType<&Level::price>,
    FieldBuiltInType<&Level::quantity>
>;

struct Book {
    std::uint32_t sequence;
    std::array<Level, 5> levels;
    std::uint8_t symbol[8];
};

using BookSchema = Schema<
    FieldBuiltInType<&Book::sequence>,
    FieldStructType<&Book::levels, LevelSchema>,
    FieldBuiltInType<&Book::symbol>
>;

static_assert(BookSchema::size == 52);
static_assert(BookSchema::offset<2>() == 44);
```

Use `BookSchema::try_get_element<1, 2>(input)` to decode the third level, or `BookSchema::view<2>(input)` to borrow the eight raw symbol bytes after validating the buffer length.

Array access returns decoded values (`std::array` for fixed arrays). `view` is different: it returns a non-owning `std::span<const std::byte>`, performs no endian conversion, and is supported for built-in fixed arrays whose element width is one byte or whose byte order matches the host, and for raw union slots. Keep the source storage alive; a view is neither a string nor a typed object reference.

### Single-byte bit packing

A protocol byte is independent of the compiler's C++ bit-field storage order:

```cpp
struct Flags {
    std::uint8_t priority;
    std::uint8_t channel;
    std::uint8_t ready;
};

using FlagsSchema = Schema<
    Field8BitsPack<BitOrder::msb_first,
        BitsPart<3,
            [](const Flags& m) { return m.priority; },
            [](Flags& m, std::uint8_t v) { m.priority = v; }>,
        BitsPart<4,
            [](const Flags& m) { return m.channel; },
            [](Flags& m, std::uint8_t v) { m.channel = v; }>,
        BitsPart<1,
            [](const Flags& m) { return m.ready; },
            [](Flags& m, std::uint8_t v) { m.ready = v; }>
    >
>;

static_assert(FlagsSchema::size == 1);
```

For `Flags{5, 9, 1}`, MSB-first produces `101 1001 1` = `0xB3`. Using `BitOrder::lsb_first` instead places the first declared segment in the lowest bits and produces `0xCD`. Segment order is distinct from multi-byte integer endianness.

The total declared width must not exceed eight bits. Unused bits are zero on encoding; use `BitPadding<N>` for explicit reserved segments. Bit-pack `get<I>` returns the raw byte; full decoding invokes the setters. Use non-throwing getters and setters.

### Discriminated unions

```cpp
enum class Kind : std::uint8_t { number = 1, real = 2 };

union Payload {
    std::uint16_t number;
    float real;
};

struct Tagged {
    Kind kind;
    Payload payload;
};

using TaggedSchema = Schema<
    FieldBuiltInType<&Tagged::kind>,
    FieldUnion<&Tagged::payload,
        [](const Tagged& m) { return m.kind; },
        CaseBuiltin<Kind::number, &Payload::number>,
        CaseBuiltin<Kind::real, &Payload::real>
    >
>;

static_assert(TaggedSchema::size == 5);
static_assert(TaggedSchema::offset<1>() == 1);

// Read just the number alternative without decoding the whole message.
std::optional<std::uint16_t>
read_tagged_number(std::span<const std::byte> frame) {
    const auto tag = TaggedSchema::try_get<0>(frame);
    if (!tag || *tag != Kind::number)
        return std::nullopt;

    const auto slot = TaggedSchema::try_get<1>(frame);
    if (!slot)
        return std::nullopt;

    std::span<const std::byte> payload{*slot};
    std::uint16_t value{};
    if (!BuiltinTypeCodec<std::uint16_t>::deserialize(payload, value))
        return std::nullopt;
    return value;
}
```

The selector uses an already populated tag; place the discriminator before the union in the schema. The union consumes the **largest case's wire size**, not the host's `sizeof(Payload)` or the selected case's size. A two-byte number occupies a four-byte slot with two trailing zero bytes on serialization. Decoding skips the unused slot bytes.

Use `CaseStruct` with a fixed-size child schema for structure alternatives, including arrays. Keep the tag and active member consistent before encoding. Restrict union members to suitable trivial types; this is not a general C++ variant lifetime manager.

The raw union field supports three ways to access its complete wire slot:

| Access | Return type | Buffer check |
| --- | --- | --- |
| `TaggedSchema::get<1>(frame)` | `std::array<std::byte, 4>` | Caller must validate length |
| `TaggedSchema::try_get<1>(frame)` | `std::optional<std::array<std::byte, 4>>` | Returns `std::nullopt` for a truncated fixed header |
| `TaggedSchema::view<1>(frame)` | `std::span<const std::byte>` | Caller must validate length |

The first two copy the slot; the third borrows its bytes. None selects or decodes the active alternative automatically. The example reads the discriminator first and then decodes the matching scalar separately.

For `Tagged{Kind::number, {.number = 0x1234}}`, the complete wire frame is `01 12 34 00 00`. The checked slot accessor returns the four payload bytes `12 34 00 00`; it returns an empty optional if the supplied frame is shorter than five bytes.

Default checked full-message encoding/decoding rejects unmatched tags. In the current implementation this check is tied to `check_bounds`, not `check_values`; validate tags separately before using other policies. Checked raw access validates the byte span, not the meaning of the tag.

### Selective access to union array alternatives

A union alternative may contain a fixed array of nested structures. Define its element schema and use `CaseStruct` to decode individual elements without reconstructing the entire union.

```cpp
struct Entry {
    std::uint16_t id;
    std::uint8_t value;
};

using EntrySchema = Schema<
    FieldBuiltInType<&Entry::id>,
    FieldBuiltInType<&Entry::value>
>;

enum class RecordKind : std::uint8_t { single = 1, entries = 2 };

union RecordPayload {
    std::uint32_t single;
    std::array<Entry, 2> entries;
};

struct Record {
    RecordKind kind;
    RecordPayload payload;
};

using EntryArrayCase = CaseStruct<
    RecordKind::entries, &RecordPayload::entries, EntrySchema
>;

using RecordSchema = Schema<
    FieldBuiltInType<&Record::kind>,
    FieldUnion<&Record::payload,
        [](const Record& m) { return m.kind; },
        CaseBuiltin<RecordKind::single, &RecordPayload::single>,
        EntryArrayCase
    >
>;

static_assert(EntrySchema::size == 3);
static_assert(EntryArrayCase::size == 6);
static_assert(RecordSchema::size == 7);

std::optional<Entry>
read_second_entry(std::span<const std::byte> frame) {
    const auto kind = RecordSchema::try_get<0>(frame);
    if (!kind || *kind != RecordKind::entries)
        return std::nullopt;

    const auto slot = RecordSchema::view<1>(frame);
    return EntryArrayCase::try_get_element<1>(slot);
}
```

For a record with two entries `{0x1234, 0x56}` and `{0xABCD, 0xEF}`, the wire frame is `02 12 34 56 AB CD EF`. The function above returns the second entry, with ID `0xABCD` and value `0xEF`.

Both fixed-array case descriptors, `CaseBuiltin` and `CaseStruct`, expose `get_element<J>(slot)` and `try_get_element<J>(slot)`. Their input starts at the beginning of the **union slot**, not the message header. Index J is checked at compile time; `try_get_element` returns an empty optional if there are insufficient bytes for the requested element or decoding fails.

Case-level access does not verify the discriminator. Verify the associated tag first. In the example, the checked schema-level tag read also confirms that the full fixed header is available before borrowing the slot. Use unique case tags and fixed-size child schemas; a union reserves the largest case's wire size.

### Trailing flexible arrays

```cpp
struct Samples {
    std::uint32_t count;
    std::uint16_t values[];
};

using SamplesSchema = Schema<
    FieldBuiltInType<&Samples::count>,
    FieldBuiltInType<&Samples::values, std::endian::big,
        [](const Samples& m) { return m.count; }>
>;

static_assert(SamplesSchema::size == 4);
static_assert(SamplesSchema::has_variable_array);
```

The unsigned count getter determines the number of elements during full-message encoding and decoding. The schema permits only one flexible-array descriptor, and it must be the final physical descriptor. Nested element schemas must have a fixed wire size. For three samples, the wire length is 4 + 3 × 2 = 10 bytes.

Flexible members (`T[]` or the supported extension `T[0]`) are not standard portable C++20 storage. The library does not allocate or track their capacity. Before full decoding, read and validate the count, check that the wire frame has enough bytes and the destination has correctly aligned, live storage for every element. Before encoding, validate the source capacity and arithmetic used to size the output. Never deserialize a nonempty tail into a header-only stack object.

For read-only inspection, the tail accessors `get<I>` / `try_get<I>` return a `std::vector` based on the supplied trailing span length, **not** the decoded count field. Pass exactly one validated frame and compare its tail length with the count. The checked tail accessor rejects partial elements; the unchecked accessor truncates a partial trailing element. These vector-returning methods can allocate and throw.

## Validation policies

| Policy | `check_bounds` | `check_values` |
| --- | --- | --- |
| `CheckedPolicy` (default) | true | true |
| `FastPolicy` | false | true |
| `UncheckedPolicy` | false | false |

Select explicitly, e.g. `HeaderSchema::serialize<FastPolicy>(message, output)`.

- Use `CheckedPolicy` by default. It checks available wire-buffer bytes along the implemented paths and validates bit-part width on encoding.
- Use `FastPolicy` only after validating the complete buffer, dynamic sizes, tags, and semantic constraints. It retains bit-width checks but does not guarantee propagation of failures through every composite field.
- Use `UncheckedPolicy` only with trusted, fully prevalidated storage and values. Oversized bit-part values may contaminate adjacent segments.

Policy flags are compile-time constants. They do **not** provide automatic enum-range, reserved-bit, magic-number, checksum, protocol-version, or application-level validation. Bounds-disabled operations may invoke undefined behavior on short buffers. The current flexible scalar bulk-write path still checks the output span even when bounds checks are disabled.

## Build, test, and benchmark

Install compatible Google Test (including Google Mock) and Google Benchmark packages so CMake can find their package configurations. The benchmark main uses `benchmark::MaybeReenterWithoutASLR` and the benchmark cases use template-fixture macros; choose a Google Benchmark release exposing those APIs.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
./build/PODCodeECUnitTest
./build/PODCodeECBenchMark --benchmark_list_tests
./build/PODCodeECBenchMark --benchmark_min_time=0.5s
```

On multi-config generators such as Visual Studio, run the executables from the configuration subdirectory (for example, `build/Release/PODCodeECUnitTest.exe`). The project uses standalone executable targets, not CTest registration.

The [unit tests](unittest/) include scalar codecs, fixed and flexible arrays, nested schemas, padding, tagged unions, bit packs, and TCP-style / market-data examples. The [benchmarks](benchmark/) cover header, array, bit-pack, nested, tagged, and market-data workloads, including handwritten baselines and policy comparisons.

The implementation uses `memcpy` for compatible scalar-array copies and compiler byte-swap intrinsics when necessary. Explicit offsets and selective access can avoid decoding unused fields. Measure throughput and latency on your own target with an optimized build; no universal speedup or zero-allocation guarantee is implied.  API policy templates control the checks.

## Current limitations and integration notes

- Schemas describe ordered, externally agreed layouts; no automatic reflection, schema negotiation, field IDs, or backward-compatibility mechanism is provided.
- The wire size, field offset, and implicit C++ object layout are different concepts. In-place conversion and arbitrary overlapping buffers are not supported by the exposed API.
- Flexible-tail size calculations do not guard every addition or multiplication against overflow. Apply limits and check arithmetic before calling `serialized_size`.
- Checked policies protect wire access, not the capacity or lifetime of arbitrary destination objects. Composite operations may partially complete on failure.
- Use only the documented view types; ordinary nested structures and structure arrays do not provide a raw view API.
- Union-slot and case-array accessors check byte availability in their checked forms, but do not validate the union tag. Verify the selector separately; use unique case tags and fixed-size child schemas.
- Full portability across compilers and ABIs, particularly for flexible-array members and unions, should be verified in the consuming project.

## Source map

| Header | Responsibility |
| --- | --- |
| [CodeECBasic.hpp](include/CodeECBasic.hpp) | Concepts, traits, policies, endian helpers, scalar and nested codecs |
| [ForFieldBuiltInType.hpp](include/ForFieldBuiltInType.hpp) | Built-in scalar and array fields |
| [ForFieldStructType.hpp](include/ForFieldStructType.hpp) | Nested structure and structure-array fields |
| [ForField8BitsPack.hpp](include/ForField8BitsPack.hpp) | Single-byte bit packing |
| [ForFieldPadding.hpp](include/ForFieldPadding.hpp) | Wire byte padding |
| [ForFieldUnionType.hpp](include/ForFieldUnionType.hpp) | Tagged union cases and slots |
| [SchemaForStruct.hpp](include/SchemaForStruct.hpp) | Schema composition, wire sizing, offsets, access and cursor-based codecs |

## License

PODTypeCodeEC is distributed under the [MIT License](LICENSE).

Copyright (c) 2026 Wang Xiaotao.
