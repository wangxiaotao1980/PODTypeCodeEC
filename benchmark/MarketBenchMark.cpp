/***************************************************************************************************************************************************************
 * @file    MarketBenchMark.cpp 2026-12-13 20:10:27
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "PodCodeECBase.hpp"
#include "ForFieldInteger.hpp"
#include "ForFieldEnum.hpp"
#include "ForFixedBytesField.hpp"
#include "ForFieldPadding.hpp"
#include "ForFieldFloat.hpp"
#include "PodCodeEC.hpp"


#include "benchmark/benchmark.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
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
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 1. 定义测试报文模型（贴近真实高频行情/订单报文：混合整数、枚举、字节数组、浮点）
namespace
{
    enum class Side : uint8_t
    {
        Buy  = 1,
        Sell = 2
    };
#pragma pack(push, 4) 
    struct OrderTick
    {
        uint16_t msg_type;      // 2B (BE)
        uint16_t channel_id;    // 2B (BE)
        uint64_t sequence_num;  // 8B (BE)
        uint64_t timestamp_ns;  // 8B (BE)
        char     symbol[8];     // 8B (Raw Bytes)
        Side     side;          // 1B
        // 3B Padding           // 3B (对齐到 32 字节)
        double   price;         // 8B (BE)
        uint32_t quantity;      // 4B (BE)
        uint32_t order_flags;   // 4B (LE)
    };                          // 总计协议字节数：2+2+8+8+8+1+3+8+4+4 = 48 字节
#pragma pack(pop)

    using OrderTickSchema = Schema<
        FieldInteger<&OrderTick::msg_type, std::endian::big>,
        FieldInteger<&OrderTick::channel_id, std::endian::big>,
        FieldInteger<&OrderTick::sequence_num, std::endian::big>,
        FieldInteger<&OrderTick::timestamp_ns, std::endian::big>,
        FixedBytesField<&OrderTick::symbol>,
        FieldEnum<&OrderTick::side, std::endian::big>,
        FieldPadding<3>,
        FieldFloat<&OrderTick::price, std::endian::big>,
        FieldInteger<&OrderTick::quantity, std::endian::big>,
        FieldInteger<&OrderTick::order_flags, std::endian::little>
    >;

    static_assert(OrderTickSchema::size == 48);

    // 构造标准测试样本
    static OrderTick make_sample_tick() noexcept
    {
        OrderTick t {};
        t.msg_type     = 0x0105;
        t.channel_id   = 12;
        t.sequence_num = 987654321012345ULL;
        t.timestamp_ns = 1734088560123456789ULL;
        std::memcpy(t.symbol, "AAPL.OQ\0", 8);
        t.side        = Side::Buy;
        t.price       = 248.75;
        t.quantity    = 500;
        t.order_flags = 0x0000001F;
        return t;
    }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 2. 手写 C 风格 memcpy + bswap 基线实现（理论性能天花板参照物）
namespace
{
    inline void handwritten_serialize(std::byte* p, const OrderTick& t) noexcept
    {
        const uint16_t msg_type   = host_to_big(t.msg_type);
        const uint16_t channel_id = host_to_big(t.channel_id);
        const uint64_t seq        = host_to_big(t.sequence_num);
        const uint64_t ts         = host_to_big(t.timestamp_ns);
        const uint8_t  side       = static_cast<uint8_t>(t.side);
        const uint64_t price_bits = host_to_big(std::bit_cast<uint64_t>(t.price));
        const uint32_t qty        = host_to_big(t.quantity);
        const uint32_t flags      = host_to_little(t.order_flags);

        std::memcpy(p + 0, &msg_type, 2);
        std::memcpy(p + 2, &channel_id, 2);
        std::memcpy(p + 4, &seq, 8);
        std::memcpy(p + 12, &ts, 8);
        std::memcpy(p + 20, t.symbol, 8);
        std::memcpy(p + 28, &side, 1);
        std::memset(p + 29, 0, 3);
        std::memcpy(p + 32, &price_bits, 8);
        std::memcpy(p + 40, &qty, 4);
        std::memcpy(p + 44, &flags, 4);
    }

    inline void handwritten_deserialize(const std::byte* p, OrderTick& t) noexcept
    {
        uint16_t msg_type   = 0;
        uint16_t channel_id = 0;
        uint64_t seq        = 0;
        uint64_t ts         = 0;
        uint64_t price_bits = 0;
        uint8_t  side       = 0;
        uint32_t qty        = 0;
        uint32_t flags      = 0;

        std::memcpy(&msg_type, p + 0, 2);
        std::memcpy(&channel_id, p + 2, 2);
        std::memcpy(&seq, p + 4, 8);
        std::memcpy(&ts, p + 12, 8);
        std::memcpy(t.symbol, p + 20, 8);
        std::memcpy(&side, p + 28, 1);
        std::memcpy(&price_bits, p + 32, 8);
        std::memcpy(&qty, p + 40, 4);
        std::memcpy(&flags, p + 44, 4);

        t.msg_type     = big_to_host(msg_type);
        t.channel_id   = big_to_host(channel_id);
        t.sequence_num = big_to_host(seq);
        t.timestamp_ns = big_to_host(ts);
        t.side         = static_cast<Side>(side);
        t.price        = std::bit_cast<double>(big_to_host(price_bits));
        t.quantity     = big_to_host(qty);
        t.order_flags  = little_to_host(flags);
    }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 3. 序列化（Serialize）性能对比：Schema vs 手写 memcpy
namespace
{
    void BenchMark_Schema_Serialize(benchmark::State& state)
    {
        const OrderTick                                          tick = make_sample_tick();
        alignas(64) std::array<std::byte, OrderTickSchema::size> buffer {};

        for (auto _ : state)
        {
            std::byte*       p   = buffer.data();
            const std::byte* end = buffer.data() + buffer.size();
            OrderTickSchema::serialize<UncheckedPolicy>(tick, p, end);
            benchmark::DoNotOptimize(buffer.data());
            benchmark::ClobberMemory();
        }
        state.SetBytesProcessed(state.iterations() * OrderTickSchema::size);
    }
}

BENCHMARK(BenchMark_Schema_Serialize);

namespace
{
    void BenchMark_Handwritten_Serialize(benchmark::State& state)
    {
        const OrderTick                                          tick = make_sample_tick();
        alignas(64) std::array<std::byte, OrderTickSchema::size> buffer {};

        for (auto _ : state)
        {
            handwritten_serialize(buffer.data(), tick);
            benchmark::DoNotOptimize(buffer.data());
            benchmark::ClobberMemory();
        }
        state.SetBytesProcessed(state.iterations() * OrderTickSchema::size);
    }
}

BENCHMARK(BenchMark_Handwritten_Serialize);

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 4. 反序列化（Deserialize）性能对比：Schema vs 手写 memcpy
namespace
{
    static void BenchMark_Schema_Deserialize(benchmark::State& state)
    {
        const OrderTick                                          src = make_sample_tick();
        alignas(64) std::array<std::byte, OrderTickSchema::size> buffer {};
        std::byte*                                               wp = buffer.data();
        (void)OrderTickSchema::serialize<UncheckedPolicy>(src, wp, buffer.data() + buffer.size());

        OrderTick dst {};

        for (auto _ : state)
        {
            const std::byte* p   = buffer.data();
            const std::byte* end = buffer.data() + buffer.size();
            OrderTickSchema::deserialize<UncheckedPolicy>(p, end, dst);
            benchmark::DoNotOptimize(dst);
            benchmark::ClobberMemory();
        }
        state.SetBytesProcessed(state.iterations() * OrderTickSchema::size);
    }
}

BENCHMARK(BenchMark_Schema_Deserialize);

namespace
{
    void BenchMark_Handwritten_Deserialize(benchmark::State& state)
    {
        const OrderTick                                          src = make_sample_tick();
        alignas(64) std::array<std::byte, OrderTickSchema::size> buffer {};
        handwritten_serialize(buffer.data(), src);

        OrderTick dst {};

        for (auto _ : state)
        {
            handwritten_deserialize(buffer.data(), dst);
            benchmark::DoNotOptimize(dst);
            benchmark::ClobberMemory();
        }
        state.SetBytesProcessed(state.iterations() * OrderTickSchema::size);
    }
}

BENCHMARK(BenchMark_Handwritten_Deserialize);

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 5. 特性测试：原地字节序转换 & 单字段零拷贝随机读取（Schema::get）
namespace
{
    void BenchMark_Schema_ConvertInPlace(benchmark::State& state)
    {
        const OrderTick                                          src = make_sample_tick();
        alignas(64) std::array<std::byte, OrderTickSchema::size> buffer {};
        std::byte*                                               wp = buffer.data();
        (void)OrderTickSchema::serialize<UncheckedPolicy>(src, wp, buffer.data() + buffer.size());

        for (auto _ : state)
        {
            std::byte*       p   = buffer.data();
            const std::byte* end = buffer.data() + buffer.size();
            OrderTickSchema::convert_in_place<UncheckedPolicy>(p, end);
            benchmark::DoNotOptimize(buffer.data());
            benchmark::ClobberMemory();
        }
        state.SetBytesProcessed(state.iterations() * OrderTickSchema::size);
    }
}

BENCHMARK(BenchMark_Schema_ConvertInPlace);
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
// 模拟行情网关过滤场景：只读取 price（逻辑索引 6）判断是否触发价格告警，跳过整包解包
namespace
{
    void BenchMark_Schema_ZeroCopyGetSingleField(benchmark::State& state)
    {
        const OrderTick                                          src = make_sample_tick();
        alignas(64) std::array<std::byte, OrderTickSchema::size> buffer {};
        std::byte*                                               wp = buffer.data();
        (void)OrderTickSchema::serialize<UncheckedPolicy>(src, wp, buffer.data() + buffer.size());

        for (auto _ : state)
        {
            double price = OrderTickSchema::get<6, UncheckedPolicy>(buffer.data());
            benchmark::DoNotOptimize(price);
            benchmark::ClobberMemory();
        }
        state.SetBytesProcessed(state.iterations() * sizeof(OrderTick));
    }
}

BENCHMARK(BenchMark_Schema_ZeroCopyGetSingleField);
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
