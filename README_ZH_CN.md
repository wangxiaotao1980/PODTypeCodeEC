# PODCodeEC

**面向显式二进制协议布局的 Header-only C++20 编解码库。**

[English](README.md) | 简体中文

## 项目简介

PODCodeEC 通过编译期 Schema 建立 C++ 数据结构与二进制协议之间的映射，面向需要精确控制字段顺序、字节序、字段宽度、填充字节及报文内容的应用场景。

Schema 描述的是**线协议布局**，而不是 C++ 对象的内存表示。库使用 `std::span` 将消息编码到调用方提供的字节缓冲区，或者从缓冲区解码到调用方提供的对象。

适用于网络通信、工业设备协议、嵌入式通信、自定义二进制文件以及高吞吐消息处理。它并非自描述序列化格式，而是由通信双方预先约定 Schema。

## 主要特性

- **纯头文件、模板化实现**：无必需的第三方运行时依赖，无需运行时注册字段。
- **编译期布局**：编译期确定定长线协议大小、逻辑字段索引和字节偏移。
- **逐字段端序控制**：默认大端，每个字段可独立使用大端或小端。
- **标量及数组**：支持 1、2、4、8 字节整数、枚举、IEEE 754 浮点数、定长 C 数组及 `std::array`。
- **嵌套数据**：支持定长结构体 Schema、嵌套结构体和结构体数组。
- **位域打包**：显式指定 MSB First 或 LSB First，不依赖编译器 bit-field 内存布局。
- **带 Tag 的 Union**：按 Tag 选择有效分支，使用固定长度的线协议槽位。
- **显式填充**：支持保留字节及保留位。
- **柔性尾部**：支持可选的尾部变长数组，依赖编译器扩展及调用方管理存储。
- **编译期校验策略**：分别提供边界检查和值检查开关。
- **按需读取**：不解码整个消息即可访问指定字段或数组元素，部分字段支持原始字节视图。
- **低分配开销**：常规 Codec 使用调用者提供的存储；返回 vector 的柔性数组访问接口会分配内存。

## 环境要求及接入方式

- C++20：Concepts、模板、`std::span`、`std::endian`、`std::bit_cast`。
- 8 位字节及常见大端或小端架构；浮点类型要求 IEEE 754 的 32 位 `float` 和 64 位 `double`。
- 本次功能验证使用 GCC 14.2.0 的 GNU C++20 模式。源码提供 MSVC 和 GCC/Clang 的字节交换分支，但尚未完成全部跨编译器验证。
- 基础头文件中包含零长度数组特化，属于编译器扩展。GCC 的严格 ISO C++20 `-pedantic-errors` 模式当前无法编译该特化。柔性数组应视为依赖编译器扩展的功能。

将七个头文件按原始名称放在同一个 include 目录中。新版统一入口为：

```cpp
#include "SchemaForStruct.hpp"
```

无需单独编译库文件。以 GCC 为例：

```sh
g++ -std=gnu++20 -O2 -I./include main.cpp -o demo
./demo
```

GCC 工程中可使用以下 CMake 接入方式（根据实际目录调整，并在使用编译器扩展时配置消费目标）：

```cmake
add_library(PODCodeEC INTERFACE)
target_include_directories(PODCodeEC INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(PODCodeEC INTERFACE cxx_std_20)

add_executable(demo main.cpp)
target_link_libraries(demo PRIVATE PODCodeEC)
set_target_properties(demo PROPERTIES CXX_EXTENSIONS ON)
```

## 快速开始

下面定义一个固定 12 字节的协议消息，包含混合端序、枚举、填充和定长数组。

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

序列化后的字节：

```text
12 34 | 01 | 00 | 04 03 02 01 | AB CD 56 78
```

| 逻辑索引 | 偏移 | 字段 | 编码形式 | 字节数 |
| ---: | ---: | --- | --- | ---: |
| 0 | 0 | version | 大端 | 2 |
| 1 | 2 | kind | 单字节枚举 | 1 |
| — | 3 | 保留 | 填充零 | 1 |
| 2 | 4 | sequence | 小端 | 4 |
| 3 | 8 | samples | 两个大端整数 | 4 |

协议布局由 Schema 决定，不依赖 `sizeof(Message)`、成员内存对齐或编译器隐式填充，因此没有必要对整个 C++ 结构体使用压缩对齐。

## 库的架构

```text
Schema<Fields...>
    ├── FieldBuiltInType   ── BuiltinTypeCodec
    ├── FieldStructType    ── StructTypeCodec ── 定长元素 Schema
    ├── Field8BitsPack     ── BitsPart / BitPadding
    ├── FieldUnion         ── CaseBuiltin / CaseStruct
    └── FieldPadding

            serialize / deserialize
                       ↕
                std::span<std::byte>
```

### 字段描述器

| 字段描述器 | 主要用途 |
| --- | --- |
| `FieldBuiltInType<MemberPtr, Endian, CountGetter>` | 内置标量、定长数组、尾部柔性数组；默认大端 |
| `FieldStructType<MemberPtr, ElementSchema, CountGetter>` | 嵌套结构体、定长结构体数组、定长元素的柔性数组 |
| `Field8BitsPack<Order, Parts...>` | 将一个或多个位段打包为一个字节 |
| `BitsPart<Width, Getter, Setter>` | 描述逻辑位段；Getter 返回 `std::uint8_t` |
| `BitPadding<Width>` | 保留位：编码写零，解码忽略 |
| `FieldPadding<N>` | 保留字节：编码写零，解码跳过 |
| `FieldUnion<UnionPtr, Selector, Cases...>` | 按 Tag 选择 Union 分支，使用固定长度槽位 |
| `CaseBuiltin<Tag, UnionMemberPtr, Endian>` | 内置标量或定长数组的 Union 分支 |
| `CaseStruct<Tag, UnionMemberPtr, ElementSchema>` | 结构体或结构体数组的 Union 分支；应使用平凡定长成员 |

`BuiltinTypeCodec<T, Endian>` 负责标量编码和字节序转换。`StructTypeCodec<T, ElementSchema>` 将操作委托给定长元素 Schema；新版已通过编译期断言拒绝含直接柔性字段的嵌套 Schema。

支持的标量不包含 `bool`，包括满足宽度约束的整数、底层为受支持整数的枚举、`float`、`double`。设计跨平台协议时推荐使用固定宽度整数及显式指定底层类型的枚举。

当前没有针对字符串、标准 vector、任意指针、`std::variant`、`std::optional` 的内置字段描述器。柔性数组访问函数返回 vector，并不表示能够直接为 vector 成员建立柔性数组描述器。

## Schema API

| API | 说明 |
| --- | --- |
| `S::size` | 固定线协议长度，包含显式字节填充；柔性尾部贡献 0 |
| `S::serialized_size(msg)` | 固定头部和运行时尾部的总长度；当前不具备完整溢出保护 |
| `S::field_count` | 逻辑字段数，不包含字节填充 |
| `S::physical_field_count` | 全部物理描述器数量 |
| `S::has_variable_array` | 是否存在直接柔性数组字段 |
| `S::variable_field_count` | 直接柔性数组字段数（0 或 1） |
| `S::field_type<I>` | 逻辑索引 I 对应的描述器类型 |
| `S::offset<I>()` | 逻辑字段 I 的编译期字节偏移 |
| `S::serialize<Policy>(msg, out)` | 编码到可写字节 span，返回 bool |
| `S::deserialize<Policy>(in, msg)` | 从只读字节 span 解码，返回 bool |
| `S::get<I>(bytes)` | 无边界检查的按需字段读取 |
| `S::try_get<I>(bytes)` | 返回 optional 的有检查读取，当前要求整个固定头部存在 |
| `S::get_element<I, J>(bytes)` | 无边界检查读取数组指定元素 |
| `S::try_get_element<I, J>(bytes)` | 有检查地读取数组指定元素 |
| `S::view<I>(bytes)` | 支持的字段的非拥有式原始字节视图 |

**游标语义：** 编解码接受 span 引用，在处理各字段时逐步推进游标。成功表示 Schema 的字段处理完毕，但可能仍存在剩余字节。若处理单个完整报文，应同时检查 bool 返回值和 span 是否为空。失败时对象、缓冲区及 span 可能已发生部分修改，操作不具有事务性。

直接调用 `get`、`get_element`、`view` 之前必须由调用方保证偏移和长度合法。字节填充不参与逻辑索引，一个完整位包算作一个逻辑字段。视图生命周期依赖原始缓冲区。

## 进阶使用示例

下面的示例沿用快速开始中的 include，可通过统一入口使用。

### 1. 嵌套结构体与定长数组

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

PointSchema 的线协议长度为 8 字节，由外层 Schema 组合为 24 字节的报文。嵌套元素 Schema 必须具有固定的线协议长度，新版 `StructTypeCodec` 已对普通嵌套字段进行这一约束。

### 2. 单字节位域打包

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

在相同成员取值下，两种位序分别产生：

```text
MSB first: [priority:101][channel:1001][ready:1] = 0xB3
LSB first: [ready:1][channel:1001][priority:101] = 0xCD
```

上述位模式从 bit 7 至 bit 0 排列。位序决定整个位段的存放位置，并非反转每个数值内部的位模式。总位宽不能超过 8 位。可使用 `BitPadding<N>` 定义保留位；编码时未使用位初始化为零，解码时不检查保留位值。Getter 必须返回 `std::uint8_t`，Setter 应避免抛出异常；无检查模式下所有 Getter 结果必须符合声明位宽。

### 3. 带 Tag 的 Union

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
small 分支：01 | 12 34 00 00
large 分支：02 | xx xx xx xx
                  4 字节 Union 槽位
```

槽位大小等于最大 Case 的线协议长度，而非 `sizeof(Payload)`。成功编码时较短分支的剩余字节自动填零。Tag 必须在 Union 字段之前解码，Selector 从消息中获取 Tag。编码时必须保证活动成员与 Tag 一致，使用唯一 Tag 和平凡定长成员。`CaseStruct` 也可描述结构体或结构体数组，但不应将柔性元素 Schema 用于 Union 分支。

当前 CheckedPolicy 拒绝未知 Tag，但 FastPolicy/UncheckedPolicy 可能接受未知 Tag。Union 的 optional 访问路径还有编译期缺陷，建议使用有检查的完整解码。

### 4. 原始字节视图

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

视图不拥有数据、不分配内存，也不执行字节序转换。当前 view 只支持单字节元素或与本机端序一致的定长内置数组，以及 Union 原始槽位。必须保证原始缓冲区在视图使用期间有效。

### 5. 尾部柔性数组（实验性功能）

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

以上仅演示完整报文的只读尾部访问，不实例化、不写入柔性数组对象，依赖 GNU 柔性数组扩展。一个 Schema 最多包含一个直接柔性字段，且必须位于物理字段列表最后。CountGetter 应返回无符号整数，解码时提供元素数的字段必须先被解码。

按需读取尾部时，函数使用报文剩余字节推算元素数，而不调用 CountGetter。应传入一个准确的完整帧，校验字节对齐和声明数量，并在分配 vector 或处理数据前设定业务上限。

完整编码或解码要求调用者独立验证对象存储容量、元素生命周期和长度计算溢出。当前接口无法获得实际分配的元素数，所以仅检查线协议 span 不能保证柔性数组写入安全。在容量管理 API 完善前，推荐先使用上述只读访问方式。

## 校验策略

| 策略 | 边界检查 | 值检查开关 | 预期场景 |
| --- | --- | --- | --- |
| `CheckedPolicy`（默认） | 开启 | 开启 | 外部数据，配合业务校验 |
| `FastPolicy` | 关闭 | 开启 | 已确认缓冲区范围，希望保留值校验 |
| `UncheckedPolicy` | 关闭 | 关闭 | 已完成验证的可信内部数据 |

自定义策略可以满足 WirePolicy concept：

```cpp
struct CustomPolicy {
    static constexpr bool check_bounds = true;
    static constexpr bool check_values = false;
};

static_assert(WirePolicy<CustomPolicy>);
```

默认推荐使用有检查的编解码方式。当前值检查主要体现在位包编码的位宽验证。普通枚举取值域、魔数、数值范围、保留字节以及业务规则并不会自动得到校验。

**当前注意事项：** 部分复合 Codec 根据 `check_bounds` 决定是否传播失败结果，因此 FastPolicy 可能忽略子字段的值检查失败。修复前不应将 FastPolicy 作为协议语义校验器。即使 CheckedPolicy 也需要调用方执行柔性对象容量和协议语义检查。

## 性能设计

库通过以下方式减少运行时开销：

- 编译期字段布局和策略选择。
- 编译器提供的字节交换 intrinsic，以及编译期端序分支。
- 基于 `memcpy` 的标量访问，避免直接从协议字节缓冲区解引用未对齐的类型指针。
- 适用的内置数组执行批量复制，跨端序时使用逐元素 Codec。
- 固定字段按编译期计算的偏移直接访问。
- 调用方管理输出缓冲区和目标对象。

常规 Codec 不需要内部堆内存分配；返回 vector 的柔性数组访问会分配。只有符合条件的字节视图是无拷贝操作，并非所有编解码都属于零拷贝。

本文不声明未经实测的吞吐量或延迟。建议通过 Google Benchmark 使用等价的已验证输入，对标量消息、本机及跨端序数组、位包、嵌套结构和 Union 的各校验策略进行对比测试。

## 当前限制及开发状态

| 项目 | 当前状态 |
| --- | --- |
| 统一入口 | `SchemaForStruct.hpp` 已包含全部字段描述器 |
| 定长嵌套布局 | `StructTypeCodec` 拒绝含直接柔性数组的 Schema |
| 位包有检查访问 | 截断读取已正确返回 `std::nullopt` |
| 柔性对象容量 | 不检查实际对象容量，调用方必须单独验证 |
| 复合字段错误传播 | 关闭边界检查时部分路径会丢失子操作失败结果 |
| Union 分支 | 定长约束及生命周期约束不统一，未限制重复 Tag |
| Union optional 访问 | `FieldUnion::try_get`、`CaseStruct::try_get_element` 因返回 false 可能无法实例化 |
| 动态长度计算 | `serialized_size` 的乘法及加法没有完整溢出保护 |
| 无检查访问 | 非法 span 或偏移违反前置条件；不支持的 view 类型约束不完整 |
| 头文件可移植性 | `ForFieldStructType.hpp` 单独包含时仍缺少 `<functional>` |
| 编译器扩展 | GCC 下零长度数组支持不完整，空 Schema 当前无法实例化 |

建议下一步增加显式柔性对象容量、独立于边界策略传播子操作失败、禁止变长 Union 分支、统一平凡类型及 Tag 唯一性约束，增加安全长度计算、完善 view 约束及 sanitizer、模糊测试、Benchmark 覆盖。

### 测试验证

在 GCC 14.2.0、GNU C++20 模式下完成以下针对性验证：

- 混合大小端、枚举、定长数组、填充、逻辑索引和精确编码字节。
- 定长消息的往返编解码及 CheckedPolicy 拒绝截断输入。
- 嵌套结构体及数组编解码。
- MSB/LSB 位包（`0xB3`、`0xCD`）及截断访问正确返回 nullopt。
- 固定槽位 Union 编解码及受支持的数组字节视图。
- 柔性尾部只读访问，以及 StructTypeCodec 对嵌套变长 Schema 的编译期拒绝。
- 已复现剩余的 FastPolicy 错误传播及未知 Tag 缺陷、Union optional 实例化错误和独立头文件包含问题。

上述是针对性的功能验证，并非完整测试覆盖或性能实测。MSVC、Clang、柔性尾部完整分配/生命周期，以及全部 sanitizer 路径尚未验证。

## 头文件结构

```text
SchemaForStruct.hpp       # 统一入口、Schema 与字段访问
CodeECBasic.hpp           # 类型萃取、Concepts、Policy 和基础 Codec
ForFieldBuiltInType.hpp   # 内置标量与数组
ForFieldStructType.hpp    # 嵌套结构体及结构体数组
ForField8BitsPack.hpp     # 单字节位域打包
ForFieldPadding.hpp       # 显式字节填充
ForFieldUnionType.hpp     # 带 Tag 的 Union 及其分支
```

## 作者与许可证

作者：**Wang Xiaotao**（`wangxiaotao1980@gmail.com`）。

当前提供的头文件未明确指定许可证。分发或复用前请以仓库实际提供的 LICENSE 为准。
