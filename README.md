# PODTypeCodeEC— 现代 C++20 零开销声明式二进制序列化库

**PODTypeCodeEC** 是一个基于 **C++20 Concepts、模板元编程与编译期反射** 的高性能二进制协议编解码库，专为低延迟网络通信、高频行情/交易网关、嵌入式总线及自定义二进制报文解析场景设计。

无需外部 IDL 代码生成器（如 `protoc`），直接通过成员变量指针声明式绑定 C++ 结构体与网络字节流布局，在开启 `-O2`/`-O3` 优化后生成的机器码与手写 `memcpy` + `bswap` 完全一致。

---

## 核心特性

- **零成本抽象（Zero-Cost Abstraction）**
  - 利用 C++17 折叠表达式（Fold Expressions）与 `if constexpr` 在编译期展开所有字段读写与字节序判断。
  - 字节序与本机一致时编译期自动裁剪为空操作（No-Op）；不一致时在运行期直接派发至编译器内置硬件指令（`__builtin_bswap*` / `_byteswap_*`），在 `constexpr` 上下文中自动切换为纯标准位运算。
- **内存安全与零未定义行为（UB-Free）**
  - **无非对齐访存风险**：底层全部采用 `std::memcpy` 读写，彻底规避网络报文奇数偏移指针强转引发的 `SIGBUS` 硬件异常及 Strict Aliasing 规则违例。
  - **有符号数与溢出防护**：字节翻转统一先转为无符号整数再移位；浮点数严格校验 IEEE 754（`is_iec559`）并通过 `std::bit_cast` 无损转换；缓冲区长度校验内置 `PTRDIFF_MAX` 与乘法溢出防御。
- **零拷贝单字段随机访问（Zero-Copy Random Access）**
  - 无需反序列化整包，直接通过 `Schema::get<Index>(ptr)`、`Schema::get_element<Index, ElemIdx>(ptr)` 或 `Schema::view<Index>(ptr)` 按编译期计算的精确偏移提取单个字段（适用于行情过滤、网关路由分发等场景）。
- **丰富的协议字段建模能力**
  - 支持 **整数/字符**、**强类型枚举**、**IEEE 754 浮点数**、**跨平台单字节位段（MSB/LSB 优先）**、**协议对齐填充（自动补零）**、**定长字节块与定长数组**、**任意层级嵌套结构体**、**定长槽位标签联合体（Tagged Union）** 以及 **包尾柔性变长数组（`T[]`）**。
- **原地字节序转换（In-Place Endian Conversion）**
  - 内置 `convert_in_place` 接口，支持直接在接收缓冲区上原地翻转字节序，省去额外目标结构体拷贝。

------

## 支持的字段描述符一览

| 字段描述符                                   | 适用 C++ 成员类型                                            | 核心能力与说明                                               |
| -------------------------------------------- | ------------------------------------------------------------ | ------------------------------------------------------------ |
| **`FieldInteger<Ptr, Endian>`**              | 定长整数与字符（排除 `bool`）                                | 支持大端/小端编解码与零拷贝 `get()`                          |
| **`FieldEnum<Ptr, Endian>`**                 | `enum` / `enum class`                                        | 自动萃取 `std::underlying_type_t` 进行安全转换               |
| **`FieldFloat<Ptr, Endian>`**                | `float` / `double`                                           | 基于 IEEE 754 与 `std::bit_cast` 保留 `NaN`/`Inf` 完整比特位 |
| **`Field8BitsPack<Order, Parts...>`**        | 位段组合（通过 Lambda/函数绑定）                             | 支持 `msb_first` / `lsb_first` 与 `BitPadding<W>`，规避原生位域 UB |
| **`FieldPadding<N>`**                        | 无（协议保留/填充字节）                                      | 序列化自动写入 `0x00`，反序列化跳过，逻辑索引自动忽略填充字段 |
| **`FixedBytesField<Ptr>`**                   | `char[N]` / `uint8_t[N]` / `std::array<std::byte, N>`        | 单次 `std::memcpy` 块拷贝极速路径，支持 `Schema::view<Index>()` |
| **`FixedArrayFieldForBuiltin<Ptr, Endian>`** | 标量定长数组（`T[N]` / `std::array`）                        | 支持整组读取与编译期索引单元素访问 `get_element<Idx>()`      |
| **`FixedArrayFieldForStruct<Ptr, Schema>`**  | 嵌套结构体定长数组                                           | 逐元素按子 `Schema` 编解码与原地转换                         |
| **`FieldNested<Ptr, SubSchema>`**            | 嵌套子结构体                                                 | 编译期禁止嵌套变长 Schema，支持任意层级组合                  |
| **`FieldUnion<Ptr, Selector, Cases...>`**    | `union`（搭配 `CaseBuiltin` / `CaseStruct` / `CaseArrayImpl`） | 编译期计算最大槽位尺寸，短分支序列化自动尾部清零             |
| **`VariableArrayFieldForBuiltin / Struct`**  | 尾部柔性数组 `T[]` / `T[0]`                                  | 必须位于 `Schema` 最后一位，根据前置长度字段动态计算总字节数 |

------

## 快速上手

1. 定义协议结构体与 Schema

```cpp
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "PODTypeCodeEC.hpp"

enum class Side : uint8_t { Buy = 1, Sell = 2 };

struct OrderMsg {
    uint16_t msg_type;     // 逻辑索引 0, 偏移 0 (2B, 大端)
    Side     side;         // 逻辑索引 1, 偏移 2 (1B)
                           // [FieldPadding<1>], 偏移 3 (1B, 逻辑索引自动跳过)
    char     symbol[4];    // 逻辑索引 2, 偏移 4 (4B, 块拷贝)
    double   price;        // 逻辑索引 3, 偏移 8 (8B, 大端)
    uint32_t flags;        // 逻辑索引 4, 偏移 16 (4B, 小端)
};

using OrderSchema = Schema<
    FieldInteger<&OrderMsg::msg_type, std::endian::big>,
    FieldEnum<&OrderMsg::side, std::endian::big>,
    FieldPadding<1>,
    FixedBytesField<&OrderMsg::symbol>,
    FieldFloat<&OrderMsg::price, std::endian::big>,
    FieldInteger<&OrderMsg::flags, std::endian::little>
>;

static_assert(OrderSchema::size == 20);
static_assert(OrderSchema::field_count == 5); // 逻辑字段数不含 FieldPadding
```

2. 序列化、反序列化与零拷贝随机访问

```cpp
void example() {
    OrderMsg src{
        .msg_type = 0x0102,
        .side     = Side::Buy,
        .symbol   = {'A', 'A', 'P', 'L'},
        .price    = 248.75,
        .flags    = 0x0000001F
    };

    // 1. 序列化（Serialization）
    alignas(64) std::array<std::byte, OrderSchema::size> buffer{};
    std::byte* wp       = buffer.data();
    const std::byte* we = buffer.data() + buffer.size();
    bool ok = OrderSchema::serialize(wp, we, src);

    // 2. 零拷贝单字段读取（无需解包整条消息）
    double price = OrderSchema::get<3>(buffer.data());             // 直接读取 offset 8 处的 price
    auto sym_span = OrderSchema::view<2>(buffer.data());           // 返回 std::span<const std::byte, 4>
    double safe_price = OrderSchema::get<3>(std::span{buffer});    // 带边界校验的 span 重载

    // 3. 完整反序列化（Deserialization）
    OrderMsg dst{};
    const std::byte* rp = buffer.data();
    const std::byte* re = buffer.data() + buffer.size();
    ok = OrderSchema::deserialize(rp, re, dst);
}
```

------

## 集成与构建要求

- **编译器要求**：支持 **C++20** 及以上标准的现代编译器（GCC 11+、Clang 14+、MSVC 19.29+），依赖标准库 `<bit>`、`<concepts>`、`<span>`、`<type_traits>`。
- **Header-Only 集成**：纯头文件实现，无任何第三方运行期依赖。
- **测试与基准构建**：
  - 单元测试基于 **GoogleTest**，覆盖边界条件、恶意超长字段溢出防御（`SIZE_MAX`）、非对齐内存访问及特殊浮点值（`NaN`/`Inf`）。
  - 性能测试基于 **Google Benchmark**（建议编译选项：`-std=c++20 -O3 -march=native -DNDEBUG`）。

------

## 性能表现

在 x86-64（`-O3 -march=native`）环境下针对 48 字节混合协议报文实测：

- **整包序列化 / 反序列化**：单次耗时 **3.0 – 4.0 ns** 与手写 `memcpy` + `bswap` 汇编指令完全一致。
- **单字段零拷贝读取（`Schema::get`）**：单次耗时 **~0.3ns**左右，比整包解码快 **10～13 倍**。

以下是一次benchmark的典型结果

```
CPU Caches:
  L1 Data 32 KiB (x6)
  L1 Instruction 32 KiB (x6)
  L2 Unified 256 KiB (x6)
  L3 Unified 12288 KiB (x1)
Load Average: 0.13, 0.06, 0.04
---------------------------------------------------------------------------------------------------
Benchmark                                        Time             CPU   Iterations bytes_per_second
---------------------------------------------------------------------------------------------------
BenchMark_Schema_Serialize                    3.96 ns         3.96 ns    195859584      11.2958Gi/s
BenchMark_Handwritten_Serialize               3.91 ns         3.91 ns    179873030      11.4275Gi/s
BenchMark_Schema_Deserialize                  2.78 ns         2.78 ns    259021343      16.1043Gi/s
BenchMark_Handwritten_Deserialize             2.30 ns         2.46 ns    294773208      18.1603Gi/s
BenchMark_Schema_ConvertInPlace               2.29 ns         2.46 ns    291746897      18.2058Gi/s
BenchMark_Schema_ZeroCopyGetSingleField      0.292 ns        0.312 ns   2179402837       143.07Gi/s
```

