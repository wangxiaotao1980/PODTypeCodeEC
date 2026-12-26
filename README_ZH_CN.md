# PODTypeCodeEC

**面向 C++20 的轻量级、Schema 驱动二进制编解码库。**

[English](README.md) | 简体中文

PODTypeCodeEC 用于将普通 C++ 消息结构体映射到显式定义的二进制协议格式。通过一次声明字段、字段顺序、字节序、保留字节以及带标签的 Union 分支，即可复用同一套 Schema 完成序列化、反序列化、协议长度计算和局部字段读取。

适用于已有二进制通信协议、网络报文头、金融行情消息、遥测数据、定长二进制记录等场景，尤其适合需要精确控制协议布局，而非使用库自定义数据格式的项目。

## 核心特性

- **Header-only：** 核心库仅由头文件组成，无运行时序列化依赖，无须额外的 Schema 编译器或代码生成工具。
- **显式协议布局：** 不依赖编译器自动生成的结构体填充和成员偏移，每个字段可以单独指定字节序。
- **编译期组合：** 使用模板、成员指针、C++20 Concepts，以及编译期字段偏移实现可复用的 Schema。
- **调用方管理缓冲区：** 基于 `std::span` 实现可推进的读写游标。
- **局部字段访问：** 无须完整反序列化即可读取指定字段或数组元素；支持对特定原始字节区域进行非拥有式访问。
- **面向性能设计：** 编译期选择字节序转换路径，使用编译器字节翻转 intrinsic，对符合条件的内置类型数组执行批量复制。
- **可选校验策略：** 默认使用带检查的策略，也可针对已完成预校验的数据选择更精简的执行路径。

本库不是自动对象序列化框架，也不是自描述的数据交换格式；不会在报文中额外写入字段名称、Schema、类型信息或对象关系，不代替应用层协议校验。

## 环境要求与集成方式

- 支持 C++20 的编译器和标准库，包括 Concepts、`std::span`、`std::endian` 和 `std::bit_cast`。
- 支持常规大端或小端主机；`float` 和 `double` 分别要求 IEEE 754 的 32 位和 64 位表示。
- 柔性数组成员需要编译器扩展；普通定长 Schema 不依赖该扩展。
- 如需构建仓库自带的单元测试和性能基准：CMake 3.28.3 或更高版本、Google Test/Google Mock 和 Google Benchmark。

克隆仓库，将其 `include/` 目录加入项目的头文件搜索路径：

```sh
git clone https://github.com/wangxiaotao1980/PODTypeCodeEC.git
```

假设仓库放置于项目的 `third_party/PODTypeCodeEC`，可以直接在 CMake 中集成：

```cmake
target_compile_features(my_app PRIVATE cxx_std_20)
target_include_directories(my_app PRIVATE third_party/PODTypeCodeEC/include)
```

通过 `#include "SchemaForStruct.hpp"` 使用完整 Schema 接口。当前版本的公开类型位于全局命名空间。仓库顶层 CMake 工程用于构建测试和 benchmark 可执行文件，尚未导出可安装的库 target。

## 快速入门

假设协议头由三部分组成：大端 16 位消息类型、两个保留字节、小端 32 位序列号。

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

    // 协议字节: 12 34 00 00 04 03 02 01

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

将示例保存为 `example.cpp`，在仓库根目录编译执行：

```sh
c++ -std=c++20 -Iinclude example.cpp -o example
./example
```

### 协议布局说明

| 字段描述符 | 协议偏移 | 长度（字节） | 编码方式 |
| --- | ---: | ---: | --- |
| `type` | 0 | 2 | 大端序 |
| `FieldPadding<2>` | 2 | 2 | 写入零，读取时跳过 |
| `sequence` | 4 | 4 | 小端序 |

协议长度由 Schema 决定，而不是 `sizeof(Header)`。Padding 字段参与物理字节偏移计算，却不占用逻辑字段索引，因此无须对 C++ 结构体使用 `#pragma pack` 才能定义紧凑的网络协议。

## 支持的数据类型与字段描述符

| 字段描述符 | 用途 |
| --- | --- |
| `FieldBuiltInType<Member, Endian, CountGetter>` | 整数、字符、枚举、IEEE 754 float/double、定长 C 数组或 `std::array`、尾部柔性数组 |
| `FieldStructType<Member, ElementSchema, CountGetter>` | 嵌套结构体、定长结构体数组、尾部柔性结构体数组 |
| `Field8BitsPack<Order, Parts...>` | 使用 getter/setter 将多个位段编解码为一个字节 |
| `BitsPart<Width, Getter, Setter>` | 单个无符号位段，getter 返回 `uint8_t` |
| `BitPadding<Width>` | 保留位，写零、读时忽略 |
| `FieldPadding<N>` | 显式协议填充字节 |
| `FieldUnion<Member, Selector, Cases...>` | 定长带标签联合体（Tagged Union） |
| `CaseBuiltin<Tag, Member, Endian>` | Union 的内置标量或定长数组分支 |
| `CaseStruct<Tag, Member, ElementSchema>` | Union 的结构体或定长结构体数组分支 |

整数类型要求宽度为 1、2、4 或 8 字节，不包含 `bool`。枚举使用底层整数类型进行编解码。为了保证协议的可移植性，建议优先使用固定宽度整数和显式指定底层类型的枚举。内置类型描述符及对应 Codec 默认为大端序。

独立标志位可通过 `Field8BitsPack` 描述。普通 `std::string`、`std::vector` 成员、指针、多态对象、任意多维数组及动态对象图不是内置支持的 Schema 字段类型。

## Schema 核心 API

| API | 功能 |
| --- | --- |
| `Schema::size` | 固定协议长度（字节），不包含尾部柔性数组内容 |
| `Schema::serialized_size(msg)` | 固定长度与动态尾部长度之和 |
| `Schema::field_count` | 逻辑字段数，不包含字节 Padding |
| `Schema::physical_field_count` | 全部物理描述符数量，包含 Padding |
| `Schema::variable_field_count`、`has_variable_array` | 编译期柔性数组元信息 |
| `Schema::field_type<I>`、`offset<I>()` | 获取逻辑字段的描述符类型、协议字节偏移 |
| `Schema::serialize<Policy>(msg, output)` | 序列化到可写字节 span，返回 `bool` |
| `Schema::deserialize<Policy>(input, msg)` | 从只读字节 span 反序列化，返回 `bool` |
| `Schema::get<I>(input)`、`try_get<I>(input)` | 局部字段读取；支持检查的版本返回 `std::optional` |
| `Schema::get_element<I, J>(input)`、`try_get_element<I, J>(input)` | 读取支持的数组字段中编译期索引 J 对应的元素 |
| `Schema::view<I>(input)` | 对支持的定长字段获取原始字节视图 |
| `CaseBuiltin::get_element<J>(slot)`、`CaseStruct::get_element<J>(slot)` | 校验标签及长度后读取 Union 定长数组分支的指定元素 |
| `CaseBuiltin::try_get_element<J>(slot)`、`CaseStruct::try_get_element<J>(slot)` | 带检查的 Union 定长数组分支元素访问，返回 optional |

`serialize` 和 `deserialize` 均通过**引用**接收 span，在处理字节后自动推进游标。如果需要保留整个原始缓冲区视图，应提前保留一份 span 副本。成功不代表消费了所有提供的字节；如果一个输入帧必须恰好包含一条消息，应检查剩余 span 是否为空。

失败操作**不具有事务性**。此前已处理的字段、缓冲区、目标对象以及 span 游标可能已经被修改。应用层需要完整成功后才更新业务对象时，应先解码到临时对象。

局部字段访问方法通过值传递 span，不会推进调用方的游标。`get`、`get_element` 和 `view` 依赖调用方保证缓冲区长度；Schema 层的 checked access 会先检查整个固定协议头，而不仅是目标字段本身的长度。

### 底层 Codec

`BuiltinTypeCodec<T, Endian>` 用于单个内置标量，`StructTypeCodec<T, ElementSchema>` 用于具有定长 Schema 的嵌套结构体。二者提供 `size`、`serialize<Policy>(value, output)` 和 `deserialize<Policy>(input, value)`。更底层的 `read_integral_from_memory` 与 `write_integral_to_memory` 原语要求调用者事先保证足够的缓冲区字节数。

## 典型使用示例

以下各段声明可放置于包含 `SchemaForStruct.hpp`、`<array>` 和 `<cstdint>` 的源文件中。

### 定长数组与嵌套结构体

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

使用 `BookSchema::try_get_element<1, 2>(input)` 可读取第三档价格和数量；确认缓冲区长度后，使用 `BookSchema::view<2>(input)` 可直接借用八个证券代码原始字节。

数组读取返回经过解码的值，定长数组返回 `std::array`。`view` 则返回非拥有式 `std::span<const std::byte>`，不执行字节序转换，仅支持元素宽度为一个字节或与主机字节序一致的内置类型定长数组，以及原始 Union 区域。必须保证原始缓冲区生命周期有效；视图不是字符串，也不是类型化对象引用。

### 单字节位域打包

显式描述协议中的位序，不依赖编译器对 C++ bit-field 的内存分配顺序：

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

对于 `Flags{5, 9, 1}`，MSB-first 的结果为 `101 1001 1`，即 `0xB3`；改用 `BitOrder::lsb_first` 后，第一个位段从最低位开始，结果为 `0xCD`。单字节位段排列顺序与多字节整数的大端、小端序是两个不同概念。

所有位段的总宽度不得超过 8 位。编码时未占用的位自动为零；可使用 `BitPadding<N>` 显式声明保留位。位打包字段的 `get<I>` 返回原始字节，完整反序列化时则调用各位段 setter。getter 与 setter 应保证不抛出异常。

### 带标签的 Union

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

// 仅读取 number 分支，不需要反序列化完整消息。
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

Selector 依赖已经有效的标签，因此应将标签字段放在 Union 描述符之前。Union 的协议长度取所有分支中**最大的协议长度**，而不是主机上的 `sizeof(Payload)`，也不是当前有效分支的长度。上述 2 字节整数分支在 4 字节 Union 区域中编码后，剩余两个字节填零；解码时跳过未使用区域。

结构体及结构体数组分支可通过 `CaseStruct` 与定长子 Schema 描述。编码前必须保证标签对应实际处于活动状态的 Union 成员。注意限制为合适的平凡类型，本库不是通用的 C++ variant 对象生命周期管理器。

Union 字段提供三种访问整个原始协议区域的方式：

| 访问方式 | 返回类型 | 缓冲区检查 |
| --- | --- | --- |
| `TaggedSchema::get<1>(frame)` | `std::array<std::byte, 4>` | 调用方必须验证长度 |
| `TaggedSchema::try_get<1>(frame)` | `std::optional<std::array<std::byte, 4>>` | 固定协议头长度不足时返回 `std::nullopt` |
| `TaggedSchema::view<1>(frame)` | `std::span<const std::byte>` | 调用方必须验证长度 |

前两种方式复制原始 Union 区域，第三种借用原始缓冲区。它们均不会自动选择或解码活动分支。上述示例先读取标签，然后使用相应 Codec 独立解码该分支。

对于 `Tagged{Kind::number, {.number = 0x1234}}`，完整协议字节为 `01 12 34 00 00`。带检查的读取接口返回四个 payload 字节 `12 34 00 00`，输入帧不足 5 字节时返回空 optional。

默认检查策略下的完整序列化和反序列化能够拒绝未定义标签；当前实现的未知标签检查与 `check_bounds` 绑定，而非 `check_values`，使用其他策略前应独立验证标签。带检查的原始字节读取只验证缓冲区长度，不校验标签的语义。

### Union 数组分支的局部元素访问

Union 分支可以包含定长结构体数组。定义元素的子 Schema 后，使用 `CaseStruct` 即可单独解码指定数组元素，不必构造完整的 Union 对象。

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

假设两条记录分别为 `{0x1234, 0x56}` 与 `{0xABCD, 0xEF}`，完整协议字节为 `02 12 34 56 AB CD EF`。上述函数读取第二条记录，返回 ID 为 `0xABCD`、value 为 `0xEF` 的结构体。

`CaseBuiltin` 和 `CaseStruct` 的定长数组特化均提供 `get_element<J>(slot)` 及 `try_get_element<J>(slot)`。传入的 span 从 **Union 协议区域**起始位置开始，而非整个消息头。索引 J 在编译期进行检查；所请求元素的字节数不足或解码失败时，`try_get_element` 返回空 optional。

Case 层接口不会自动校验标签，必须先确认对应分支。上述示例通过 Schema 层带检查的标签读取确认整个固定协议头可用，再获取 Union 区域的视图。不同分支应使用互不重复的标签及定长子 Schema；Union 协议长度取所有分支的最大协议长度。

### 尾部柔性数组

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

完整序列化、反序列化通过无符号 CountGetter 决定数组元素数量。一个 Schema 最多允许一个柔性数组描述符，并且它必须位于最后一个物理字段；嵌套元素 Schema 必须为定长格式。例如有三个采样值时，协议长度为 4 + 3 × 2 = 10 字节。

柔性成员（`T[]` 或受支持的扩展形式 `T[0]`）不是标准可移植的 C++20 存储。本库不负责分配内存，也无法追踪柔性数组实际容量。完整解码前必须先读取并验证 count，检查输入帧长度，并确保目标具备足够容量、正确对齐及有效元素生命周期；编码前同样要验证源对象容量和计算缓冲区时的算术安全。不要将非空柔性数组直接反序列化到仅分配有固定头部的栈对象中。

如果仅需局部读取，尾部的 `get<I>` / `try_get<I>` 返回 `std::vector`，按传入尾部 span 的字节长度计算元素数量，**不是**按消息中的 count 字段计算。应传入经过验证的单个完整协议帧，并比较尾部长度与 count。带检查的尾部读取会拒绝不完整的元素，unchecked 读取则会忽略不足一个元素的尾部字节。这类接口可能进行动态内存分配并抛出异常。

## 校验策略（Policy）

| 策略 | `check_bounds` | `check_values` |
| --- | --- | --- |
| `CheckedPolicy`（默认） | true | true |
| `FastPolicy` | false | true |
| `UncheckedPolicy` | false | false |

例如：`HeaderSchema::serialize<FastPolicy>(message, output)`。

- **CheckedPolicy：** 默认推荐。检查实现路径中可用的协议缓冲区字节数，并在编码位段时验证数值是否超过允许位宽。
- **FastPolicy：** 仅在缓冲区、动态长度、标签和业务约束均已预校验后使用。保留位宽检查，但部分组合字段不能保证将内部失败完整向上传递。
- **UncheckedPolicy：** 仅适合可信且已全面验证的存储和数据。超出位宽的位段数据可能污染相邻位段。

策略的标志是编译期常量，并不意味着库会自动校验枚举是否为已声明枚举值、保留位、magic number、校验和、协议版本或其他业务值。对短缓冲区执行关闭边界检查的操作可能导致未定义行为。当前柔性内置类型数组的批量写入路径即使关闭 bounds 检查，仍会执行输出 span 长度检查。

## 构建、单元测试与性能测试

安装 Google Test（包含 Google Mock）和 Google Benchmark，确保 CMake 能找到其 package config。benchmark 主函数使用 `benchmark::MaybeReenterWithoutASLR`，测试用例还使用模板 Fixture 相关宏，因此应选择提供这些接口的 Google Benchmark 版本。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
./build/PODCodeECUnitTest
./build/PODCodeECBenchMark --benchmark_list_tests
./build/PODCodeECBenchMark --benchmark_min_time=0.5s
```

Visual Studio 等多配置生成器需从相应配置目录运行，例如 `build/Release/PODCodeECUnitTest.exe`。当前项目构建独立可执行文件，没有注册 CTest 测试。

[单元测试](unittest/) 覆盖内置类型 Codec、定长数组、柔性数组、嵌套 Schema、Padding、Tagged Union、位打包以及 TCP 风格报文和行情消息等示例。

[性能基准](benchmark/) 涵盖普通消息头、数组、位打包、嵌套结构、Tagged Union 和行情消息，包含手工编解码基线与不同校验策略的对比。

源码中，对符合条件的内置数组使用 `memcpy`，在需要时通过编译器字节翻转 intrinsic 进行转换；编译期字段偏移和局部读取有助于减少不必要的完整解码。实际吞吐量和延迟应以目标平台的 Release 构建测试为准，不应据此声称在所有场景都更快或全部无动态内存分配。

## 当前限制与集成注意事项

- Schema 描述双方预先约定的有序协议布局，不提供自动反射、Schema 协商、字段 ID 或自动向后兼容机制。
- 协议长度、协议偏移和 C++ 对象内部布局是不同概念。当前公开 API 不支持原地字节序转换或任意重叠缓冲区操作。
- 柔性数组长度计算没有覆盖全部加法和乘法溢出检查。调用 `serialized_size` 前请验证元素数量、上限和算术安全。
- Checked 策略检查协议缓冲区，不负责保证目标对象的实际容量和生命周期；组合操作失败时可能已经部分完成。
- 只对文档所列支持的类型调用 `view`。普通嵌套结构体及结构体数组不提供原始字节视图接口。
- Union 原始区域及 Case 数组的带检查访问接口负责检查字节是否充足，不校验 Union 标签。应用层应先确认标签，使用互不重复的 Case 标签与定长子 Schema。
- 不同编译器及 ABI 的可移植性需要在集成项目中验证，尤其是柔性数组成员及联合体类型。

## 源码结构

| 头文件 | 主要职责 |
| --- | --- |
| [CodeECBasic.hpp](include/CodeECBasic.hpp) | Concepts、Traits、Policy、字节序工具、标量及结构体 Codec |
| [ForFieldBuiltInType.hpp](include/ForFieldBuiltInType.hpp) | 内置标量与数组字段 |
| [ForFieldStructType.hpp](include/ForFieldStructType.hpp) | 嵌套结构体及结构体数组字段 |
| [ForField8BitsPack.hpp](include/ForField8BitsPack.hpp) | 单字节位段打包 |
| [ForFieldPadding.hpp](include/ForFieldPadding.hpp) | 协议字节填充 |
| [ForFieldUnionType.hpp](include/ForFieldUnionType.hpp) | 带标签 Union 分支和固定协议区域 |
| [SchemaForStruct.hpp](include/SchemaForStruct.hpp) | Schema 组合、协议长度、字段偏移、局部读取和游标式编解码 |

## 开源许可证

PODTypeCodeEC 采用 [MIT License](LICENSE) 开源。

Copyright (c) 2026 Wang Xiaotao.
