# PODTypeCodeEC

**C++20 声明式二进制协议编解码库 / A C++20 Declarative Binary Protocol
Codec**

[GitHub](https://github.com/wangxiaotao1980/PODTypeCodeEC) · [MIT
License](LICENSE)

------------------------------------------------------------------------

# 中文文档

## 1. 项目简介

**PODTypeCodeEC** 是一个基于 C++20 模板、Concepts 和编译期 Schema 的Header-only 二进制协议编解码库。

它通过成员指针和字段描述符，将业务数据结构与 Wire Format分离。开发者可以显式描述字段顺序、宽度、字节序、填充区域、数组、嵌套结构及
Tagged Union，无需外部 IDL生成器，也不必为了匹配协议布局而重新排列业务结构体。

适用场景：

-   自定义 TCP/UDP 二进制报文；
-   行情、交易及网关数据结构；
-   工业设备和嵌入式通信协议；
-   需要精确控制字段偏移、字节序和报文布局的固定格式数据；
-   需要直接读取报文中特定字段，而不必解码整包的场景。

项目目标是提供显式的 Wire Layout、编译期 Schema组合和低开销编解码路径。实际性能取决于编译器、优化选项、平台、报文结构及执行策略；仓库中的
Benchmark 数据不构成跨平台性能保证。

## 2. 核心特性

-   **Header-only**：库本身不需要单独编译运行期库。
-   **声明式 Schema**：通过成员指针和字段描述符定义 Wire Format。
-   **编译期布局计算**：计算固定字段尺寸、逻辑字段索引和字段偏移。
-   **显式字节序**：整数、枚举、浮点数和数组元素可指定大端或小端。
-   **非对齐安全访问**：基础整数和浮点 Codec 使用 `std::memcpy`读写原始字节。
-   **随机访问**：通过 `get`、`get_element`、`view`读取指定字段或字节视图。
-   **复合字段**：支持定长数组、嵌套结构、Tagged Union 和尾部变长数组。
-   **执行策略**：通过模板 Policy 选择边界检查和值检查行为。

## 3. 支持的字段描述符

| Descriptor                               | Purpose                                  |
| ---------------------------------------- | ---------------------------------------- |
| `FieldInteger<Ptr, Endian>`              | 1、2、4、8 字节整数或字符；不支持 `bool` |
| `FieldEnum<Ptr, Endian>`                 | `enum` /`enum class`，按底层整数类型编码 |
| `FieldFloat<Ptr, Endian>`                | IEEE 754 `float` 和 `double`             |
| `Field8BitsPack<Order, Parts...>`        | 单字节位段，支持 MSB-first / LSB-first   |
| `FieldPadding<N>`                        | 协议保留字节；序列化时写零，解码时跳过   |
| `FixedBytesField<Ptr>`                   | 定长一字节元素数组，使用连续块复制       |
| `FixedArrayFieldForBuiltin<Ptr, Endian>` | 定长内建标量数组                         |
| `FixedArrayFieldForStruct<Ptr, Schema>`  | 定长结构体数组                           |
| `FieldNested<Ptr, SubSchema>`            | 定长嵌套结构体                           |
| `FieldUnion<Ptr, Selector, Cases...>`    | Tagged Union 固定槽位                    |
| `VariableArrayFieldForBuiltin`           | 尾部内建类型柔性数组                     |
| `VariableArrayFieldForStruct`            | 尾部结构体柔性数组                       |

`PodCodeEC.hpp` 提供`Schema`，但不会自动包含所有字段描述符。使用字段类型时，请显式包含对应头文件。

## 4. 快速开始

### 4.1 定义业务结构体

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

### 4.2 定义 Wire Schema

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

`FieldPadding<1>` 不绑定业务结构体成员。它在 Wire Format
中占一个字节，但不计入 `field_count`，逻辑索引会跳过 Padding。

### 4.3 序列化与反序列化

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

### 4.4 随机访问

``` cpp
// Raw-pointer overload：调用方必须保证字段范围可读。
double price = OrderSchema::get<3>(buffer.data());

// Span overload：CheckedPolicy 下执行字段范围检查。
double checked_price =
    OrderSchema::get<3>(std::span<const std::byte>{buffer});

// FixedBytesField::view 返回引用原缓冲区的只读视图，不复制字节。
auto symbol_view = OrderSchema::view<2>(buffer.data());
```

数组字段可使用`Schema::get_element<Index, ElementIndex>()`。变长数组使用接收完整报文`std::span<const std::byte>` 的重载。

原始指针形式的随机访问接口不携带缓冲区长度，调用方必须保证字段范围有效。需要边界检查时，优先使用`std::span` 重载。

## 5. Schema 与字段行为

-   `Schema::size`：固定部分的 Wire Size；不包含尾部变长数组 Payload。
-   `Schema::field_count`：逻辑字段数量，不包含 `FieldPadding`。
-   `Schema::physical_field_count`：字段描述符总数，包含 Padding。
-   `Schema::offset<Index>()`：逻辑字段的编译期 Wire Offset。
-   `Schema::serialized_size(msg)`：固定部分加尾部变长 Payload的总长度。
-   `Schema::get<Index>()`：读取单个字段。
-   `Schema::get_element<Index, ElementIndex>()`：读取数组元素。
-   `Schema::view<Index>()`：为 `FixedBytesField`返回固定长度只读字节视图。
-   `Schema::convert_in_place()`：按字段声明原地转换字节序。

Schema最多允许一个变长数组字段，并要求它是最后一个物理字段。`FieldNested`要求子 Schema 为定长 Schema。

## 6. Policy 执行策略

| Policy            | `check_bounds` | `check_values` | 适用场景                               |
| ----------------- | -------------- | -------------- | -------------------------------------- |
| `CheckedPolicy`   | `true`         | `true`         | 默认策略；优先用于外部输入             |
| `FastPolicy`      | `false`        | `true`         | 调用方已保证缓冲区范围有效             |
| `UncheckedPolicy` | `false`        | `false`        | 仅用于调用方完全控制且已验证的内部数据 |

示例：

``` cpp
OrderSchema::serialize<CheckedPolicy>(src, write_p, write_end);
OrderSchema::deserialize<FastPolicy>(read_p, read_end, dst);
```

不指定 Policy 时，默认使用 `CheckedPolicy`。`FastPolicy` 和`UncheckedPolicy` 会跳过边界检查；使用前必须由调用方保证缓冲区范围有效。

**安全提示：** 当前部分复合字段的错误传播和 Policy行为仍需进一步审计。尤其是 Tagged Union 分支匹配及位段值检查，不应仅凭Policy 名称推断所有字段都具有完全一致的行为。处理不可信网络数据时使用`CheckedPolicy`，并结合"当前限制"部分评估风险。

## 7. Tagged Union

`FieldUnion<UnionPtr, Selector, Cases...>` 使用 `Selector(msg)`选择分支。当前 Case 描述符包括：

-   `CaseBuiltin<Tag, UnionMemberPtr, Endian>`
-   `CaseStruct<Tag, UnionMemberPtr, Schema>`
-   `CaseArrayImpl` 及源码提供的快捷别名（例如 `CaseBuiltinArray`）。

Union 的 Wire Slot 长度等于所有 Case中最大的分支长度。序列化较短分支时，固定槽位的剩余部分会写零。

**当前限制：** `FieldUnion::convert_in_place()` 没有外层消息的 Tag上下文，目前只跳过 Union 固定槽位，不会根据活动分支转换Payload。包含需要字节序转换的 Union Payload 时，不应依赖当前`Schema::convert_in_place()` 自动完成该分支转换。

## 8. 尾部变长数组与安全注意事项

当前变长数组描述符基于尾部柔性数组成员，例如：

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

`T[]` / `T[0]` 尾部成员属于编译器扩展，并非标准 C++20成员数组。使用前应确认编译器支持，并由调用方保证目标对象具有足够的尾部存储空间以及有效的元素对象生命周期。

当前 `VariableArrayFieldImpl::deserialize()` 根据 Count写入目标柔性数组，但接口没有单独接收目标数组容量的参数。因此，`CheckedPolicy`
对输入字节范围的检查**不等于**目标数组容量检查。不得将未经验证的外部Count 直接用于容量未知的目标缓冲区。

`Schema::get<Index>(std::span<const std::byte>)` 对变长数组返回`std::vector`，这是拥有型结果，不是零拷贝视图。

## 9. 原地字节序转换

``` cpp
std::byte* p = buffer.data();
const std::byte* end = buffer.data() + buffer.size();

bool ok = OrderSchema::convert_in_place(p, end);
```

该操作会修改原始缓冲区。调用前应确认缓冲区处于预期字节序；重复转换会再次改变字节顺序。单字节字段和Padding 只推进游标。

当前 `FieldUnion::convert_in_place()` 不会解析 Tag并转换活动分支，包含需要转换的 Union Payload 时应显式处理。

## 10. 构建与测试

### 环境要求

-   C++20 编译器；
-   CMake 3.28.3 或更高版本；
-   GoogleTest；
-   Google Benchmark。

当前 CMake 配置在配置阶段同时执行 `find_package(GTest REQUIRED)` 和`find_package(benchmark REQUIRED)`。

### 构建

``` bash
git clone https://github.com/wangxiaotao1980/PODTypeCodeEC.git
cd PODTypeCodeEC

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

### 运行单元测试

``` bash
./build/PODCodeECUnitTest
```

Windows 多配置生成器的典型路径：

``` powershell
.\build\Release\PODCodeECUnitTest.exe
```

### 运行 Benchmark

``` bash
./build/PODCodeECBenchMark
```

Windows：

``` powershell
.\build\Release\PODCodeECBenchMark.exe
```

Google Benchmark 可使用过滤参数：

``` bash
./build/PODCodeECBenchMark --benchmark_filter=Serialize
```

## 11. Benchmark 参考数据

仓库记录的一组示例结果如下。测试报文为 48 字节混合字段行情结构，Schema
路径在 Benchmark 源码中使用 `UncheckedPolicy`。

| Benchmark      | Schema   | 手写实现 |
| -------------- | -------- | -------- |
| Serialize      | 3.96 ns  | 3.91 ns  |
| Deserialize    | 2.78 ns  | 2.30 ns  |
| ConvertInPlace | 2.29 ns  | ---      |
| 单字段 `get`   | 0.292 ns | ---      |

这些数值不是跨 CPU、编译器或协议结构的性能保证。原始记录没有完整列出 CPU型号、编译器版本和全部运行参数。复测时应记录硬件、编译器、优化选项、Policy、报文尺寸及Benchmark 命令。

单字段 `get`只读取一个字段，不等价于整包解码吞吐量。与其他库比较时，应使用相同报文布局、检查策略、优化级别和测量方式。

## 12. 当前限制与后续方向

以下是当前实现的限制及可能的后续工作，并非已实现功能：

1.  **柔性数组容量：**
    当前尾部变长数组接口没有独立的目标容量参数，且依赖 `T[]` / `T[0]`编译器扩展。可考虑增加基于 `std::span<T>` 的标准 C++ 接口。
2.  **Union 原地转换：** 当前 `FieldUnion::convert_in_place()`只跳过固定槽位，尚未根据 Tag 转换活动分支。
3.  **Policy 一致性：** 部分复合字段的错误传播和检查策略需要统一审计。
4.  **位段范围检查：** 当前 `BitsPart::encode()` 的检查条件使用`CheckedPolicy`，需要核对其与传入 Policy 的一致性。
5.  **变长长度计算：**
    应进一步统一元素数量转换、乘法溢出和总长度加法溢出检查。
6.  **批量数组优化：**
    在对象表示、字节序及语义条件允许时，可为定长标量数组增加批量处理路径。
7.  **工程集成：** 可补充安装规则、导出 CMake Target、跨平台 CI、Fuzz测试和 Sanitizer 配置。

## 13. 目录结构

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

本项目使用 [MIT License](LICENSE)。
