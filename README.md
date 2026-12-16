<p align="center">   
<a href="./README.md">English</a> | <a href="./README_ZH_CN.md">简体中文</a> 
</p>

# English Documentation

## 1. Overview

**PODTypeCodeEC** is a header-only binary protocol serialization and deserialization library built with C++20 templates, Concepts, and compile-time schemas.

It separates application data structures from their wire representation. Developers describe field order, width, byte order, padding, arrays, nested structures, and tagged unions through member pointers and field descriptors. No external IDL generator is required, and application structures do not need to be rearranged to match the wire layout.

Typical use cases include:

-   Custom TCP/UDP binary messages;
-   Market-data, trading, and gateway messages;
-   Industrial and embedded communication protocols;
-   Fixed-format binary data requiring explicit field offsets and byte order;
-   Applications that inspect selected fields without decoding an entire message.

The project focuses on explicit wire-layout control, compile-time schema composition, and low-overhead codec paths. Actual performance depends on the compiler, optimization flags, target architecture, message layout, and selected policy. Repository benchmark results are observations, not universal performance guarantees.

## 2. Key Features

-   **Header-only:** no separately built runtime library is required.
-   **Declarative schemas:** describe wire formats using member pointers and field descriptors.
-   **Compile-time layout:** calculate fixed field sizes, logical indices, and offsets.
-   **Explicit endianness:** select big-endian or little-endian encoding per field.
-   **Unaligned-safe access:** basic integer and floating-point codecs use `std::memcpy`.
-   **Random access:** read selected fields with `get`, `get_element`, and `view`.
-   **Composite fields:** fixed arrays, nested structures, tagged unions, and trailing variable arrays.
-   **Execution policies:** select bounds-checking and value-checking behavior at compile time.

## 3. Supported Field Descriptors

| Descriptor                               | Purpose                                                      |
| ---------------------------------------- | ------------------------------------------------------------ |
| `FieldInteger<Ptr, Endian>`              | 1-, 2-, 4-, and 8-byte integers or characters; excludes `bool` |
| `FieldEnum<Ptr, Endian>`                 | `enum` / `enum class`, encoded using the underlying integer type |
| `FieldFloat<Ptr, Endian>`                | IEEE 754 `float` and `double`                                |
| `Field8BitsPack<Order, Parts...>`        | Single-byte bit packing; MSB-first/LSB-first                 |
| `FieldPadding<N>`                        | Reserved wire bytes; writes zeros during serialization and skips during decoding |
| `FixedBytesField<Ptr>`                   | Fixed arrays of one-byte elements, copied as a contiguous block |
| `FixedArrayFieldForBuiltin<Ptr, Endian>` | Fixed arrays of built-in scalar types                        |
| `FixedArrayFieldForStruct<Ptr, Schema>`  | Fixed arrays of structures                                   |
| `FieldNested<Ptr, SubSchema>`            | Fixed-size nested structures                                 |
| `FieldUnion<Ptr, Selector, Cases...>`    | Fixed-slot tagged unions                                     |
| `VariableArrayFieldForBuiltin`           | Trailing flexible arrays of built-in types                   |
| `VariableArrayFieldForStruct`            | Trailing flexible arrays of structures                       |

`PodCodeEC.hpp` provides `Schema` but does not include every field descriptor. Include the corresponding header for each descriptor used by your schema.

## 4. Quick Start

### 4.1 Define an Application Structure

``` cpp
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

#include "PodCodeEC.hpp"
#include "ForFieldInteger.hpp"
#include "ForFieldEnum.hpp"
#include "ForFieldFloat.hpp"
#include "ForFixedBytesField.hpp"

enum class Side : std::uint8_t { Buy = 1, Sell = 2 };

struct OrderMsg
{
    std::uint16_t msg_type{};
    Side side{};
    char symbol[4]{};
    double price{};
    std::uint32_t flags{};
};
```

### 4.2 Define the Wire Schema

``` cpp
using OrderSchema = Schema<
    FieldInteger<&OrderMsg::msg_type, std::endian::big>,
    FieldEnum<&OrderMsg::side, std::endian::big>,
    FieldPadding<1>,
    FixedBytesField<&OrderMsg::symbol>,
    FieldFloat<&OrderMsg::price, std::endian::big>,
    FieldInteger<&OrderMsg::flags, std::endian::little>
>;

static_assert(OrderSchema::size == 20);
static_assert(OrderSchema::field_count == 5);
static_assert(OrderSchema::offset<0>() == 0);
static_assert(OrderSchema::offset<1>() == 2);
static_assert(OrderSchema::offset<2>() == 4);
static_assert(OrderSchema::offset<3>() == 8);
static_assert(OrderSchema::offset<4>() == 16);
```

`FieldPadding<1>` does not bind to an application member. It occupies one wire byte but is excluded from `field_count`, so logical field indices skip padding descriptors.

### 4.3 Serialize and Deserialize

``` cpp
OrderMsg src{
    .msg_type = 0x0102,
    .side = Side::Buy,
    .symbol = {'A', 'A', 'P', 'L'},
    .price = 248.75,
    .flags = 0x0000001F
};

std::array<std::byte, OrderSchema::size> buffer{};

std::byte* write_p = buffer.data();
const std::byte* write_end = buffer.data() + buffer.size();

bool ok = OrderSchema::serialize(src, write_p, write_end);

OrderMsg dst{};
const std::byte* read_p = buffer.data();
const std::byte* read_end = buffer.data() + buffer.size();

ok = OrderSchema::deserialize(read_p, read_end, dst);
```

### 4.4 Random Access

``` cpp
// Raw-pointer overload: the caller must ensure that the field range is readable.
double price = OrderSchema::get<3>(buffer.data());

// Span overload: performs a field-range check with CheckedPolicy.
double checked_price =
    OrderSchema::get<3>(std::span<const std::byte>{buffer});

// FixedBytesField::view returns a read-only view into the original buffer.
auto symbol_view = OrderSchema::view<2>(buffer.data());
```

Use `Schema::get_element<Index, ElementIndex>()` for array elements. For variable-length arrays, use the overload accepting a `std::span<const std::byte>` covering the complete message.

The raw-pointer random-access overload does not carry a buffer length. The caller must ensure that the requested field is readable. Prefer the
`std::span` overload when bounds checking is required.

## 5. Schema and Field Behavior

-   `Schema::size`: fixed wire size; excludes the trailing variable-array payload.
-   `Schema::field_count`: logical field count; excludes `FieldPadding`.
-   `Schema::physical_field_count`: total number of descriptors, including padding.
-   `Schema::offset<Index>()`: compile-time wire offset of a logical field.
-   `Schema::serialized_size(msg)`: total size of the fixed portion plus trailing variable payload.
-   `Schema::get<Index>()`: reads one field.
-   `Schema::get_element<Index, ElementIndex>()`: reads one array element.
-   `Schema::view<Index>()`: returns a fixed-size read-only byte view for `FixedBytesField`.
-   `Schema::convert_in_place()`: converts byte order in place according to field descriptors.

A schema can contain at most one variable-length array field, and it must be the final physical field. `FieldNested` requires a fixed-size sub-schema.

## 6. Execution Policies

| Policy            | `check_bounds` | `check_values` | Intended use                          |
| ----------------- | -------------- | -------------- | ------------------------------------- |
| `CheckedPolicy`   | `true`         | `true`         | Default preferred for external input  |
| `FastPolicy`      | `false`        | `true`         | Caller guarantees valid buffer ranges |
| `UncheckedPolicy` | `false`        | `false`        | Trusted internal data only            |

Example:

``` cpp
OrderSchema::serialize<CheckedPolicy>(src, write_p, write_end);
OrderSchema::deserialize<FastPolicy>(read_p, read_end, dst);
```

If omitted, the Policy defaults to `CheckedPolicy`. `FastPolicy` and `UncheckedPolicy` skip bounds checks; callers must guarantee valid
buffer ranges before using them.

**Safety note:** Error propagation and policy behavior in some composite descriptors still need further review. In particular, do not assume that
Tagged Union branch matching and bit-field value validation behave identically across all policies based solely on the policy names. Use
`CheckedPolicy` for untrusted network data and review the limitations below.

## 7. Tagged Unions

`FieldUnion<UnionPtr, Selector, Cases...>` selects a branch using `Selector(msg)`. Current Case descriptors include:

-   `CaseBuiltin<Tag, UnionMemberPtr, Endian>`
-   `CaseStruct<Tag, UnionMemberPtr, Schema>`
-   `CaseArrayImpl` and convenience aliases provided by the source, such as `CaseBuiltinArray`.

The Union wire slot size is the maximum size among all Cases. When a shorter branch is serialized, the remaining bytes in the fixed slot are zero-filled.

**Current limitation:** `FieldUnion::convert_in_place()` has no access to the enclosing message's tag. It currently skips the Union's fixed-size slot and does not convert the active branch payload. Do not rely on the current `Schema::convert_in_place()` to convert Union payloads automatically.

## 8. Trailing Variable-Length Arrays and Safety

The current variable-array descriptors are based on trailing flexible-array members:

``` cpp
struct FlexiblePacket
{
    std::uint32_t count;
    std::uint32_t data[];
};

using FlexiblePacketSchema = Schema<
    FieldInteger<&FlexiblePacket::count, std::endian::big>,
    VariableArrayFieldForBuiltin<
        &FlexiblePacket::data,
        [](const FlexiblePacket& msg) { return msg.count; },
        std::endian::big
    >
>;
```

Trailing `T[]` / `T[0]` members are compiler extensions, not standard C++20 array members. Verify compiler support and ensure that the destination object has sufficient trailing storage and valid element object lifetimes.

The current `VariableArrayFieldImpl::deserialize()` writes to the destination flexible array according to Count, but its interface does
not accept a separate destination-capacity argument. Therefore, checking the input byte range with `CheckedPolicy` **does not** check destination-array capacity. Never use an untrusted external Count to write into a destination buffer whose capacity has not been established.

`Schema::get<Index>(std::span<const std::byte>)` returns a `std::vector` for a variable-length array. This is an owning result, not a zero-copy
view.

## 9. In-Place Endian Conversion

``` cpp
std::byte* p = buffer.data();
const std::byte* end = buffer.data() + buffer.size();

bool ok = OrderSchema::convert_in_place(p, end);
```

This operation modifies the original buffer. Ensure that the buffer is in the expected byte order before calling it; repeated conversion changes the byte order again. Single-byte fields and padding only advance the cursor.

The current `FieldUnion::convert_in_place()` does not parse the tag or convert the active branch. Handle Union payloads requiring conversion explicitly.

## 10. Build and Test

### Requirements

-   A C++20 compiler;
-   CMake 3.28.3 or later;
-   GoogleTest;
-   Google Benchmark.

The current CMake configuration calls both `find_package(GTest REQUIRED)` and `find_package(benchmark REQUIRED)` during configuration.

### Build

``` bash
git clone https://github.com/wangxiaotao1980/PODTypeCodeEC.git
cd PODTypeCodeEC

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

### Run Unit Tests

``` bash
./build/PODCodeECUnitTest
```

Typical path with a multi-configuration generator on Windows:

``` powershell
.\build\Release\PODCodeECUnitTest.exe
```

### Run Benchmarks

``` bash
./build/PODCodeECBenchMark
```

On Windows:

``` powershell
.\build\Release\PODCodeECBenchMark.exe
```

Google Benchmark filters can be used:

``` bash
./build/PODCodeECBenchMark --benchmark_filter=Serialize
```

## 11. Benchmark Reference

A sample result recorded in the repository is shown below. The test
message is a 48-byte mixed-field market-data structure. The Schema
benchmark paths use `UncheckedPolicy` in the benchmark source.



| Benchmark          | Schema   | Hand-written |
| ------------------ | -------- | ------------ |
| Serialize          | 3.96 ns  | 3.91 ns      |
| Deserialize        | 2.78 ns  | 2.30 ns      |
| ConvertInPlace     | 2.29 ns  | ---          |
| Single-field `get` | 0.292 ns | ---          |

These values are not performance guarantees across CPUs, compilers, or protocol layouts. The original record does not fully specify the CPU model, compiler version, or all runtime parameters. Reproductions should record hardware, compiler, optimization flags, Policy, message size, and benchmark command.

The single-field `get` benchmark reads one field; it is not equivalent to whole-message decoding throughput. Comparisons with other libraries should use the same wire layout, validation policy, optimization level, and measurement method.

## 12. Current Limitations and Future Work

The following are limitations of the current implementation and possible
future improvements, not existing features:

1.  **Flexible-array capacity:** The trailing variable-array API has no separate destination-capacity argument and relies on compiler extensions for `T[]` / `T[0]`. A standard C++ interface based on `std::span<T>` could address this.
2.  **Union in-place conversion:** The current `FieldUnion::convert_in_place()` skips the fixed slot and does not convert the active branch based on its tag.
3.  **Policy consistency:** Error propagation and validation behavior across composite fields need a unified review.
4.  **Bit-field range validation:** The current `BitsPart::encode()` check condition uses `CheckedPolicy`; it should be reconciled with the Policy template parameter.
5.  **Variable-length arithmetic:** Element-count conversion, multiplication overflow, and total-size addition should use a consistent set of checks.
6.  **Bulk array optimization:** Bulk processing may be added for fixed-size scalar arrays when object representation, endianness, and validation requirements permit it.
7.  **Project integration:** Installation rules, exported CMake targets, cross-platform CI, fuzz testing, and sanitizer configurations can be added.

## 13. Repository Layout

``` text
PODTypeCodeEC/
├── include/
│   ├── PodCodeEC.hpp
│   ├── PodCodeECBase.hpp
│   ├── ForFieldInteger.hpp
│   ├── ForFieldEnum.hpp
│   ├── ForFieldFloat.hpp
│   ├── ForField8BitsPack.hpp
│   ├── ForFieldPadding.hpp
│   ├── ForFixedBytesField.hpp
│   ├── ForFixedArrayField.hpp
│   ├── ForFieldNested.hpp
│   ├── ForFieldUnion.hpp
│   └── ForVariableArrayField.hpp
├── unittest/
├── benchmark/
├── CMakeLists.txt
├── LICENSE
└── README.md
```

## 14. License

This project is distributed under the [MIT License](LICENSE).