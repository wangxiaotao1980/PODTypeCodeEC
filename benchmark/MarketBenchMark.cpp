/***************************************************************************************************************************************************************
 * @file    MarketBenchMark.cpp 2026-12-13 20:10:27
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "SchemaForStruct.hpp"

#include "utility.hpp"

#include "benchmark/benchmark.h"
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
        FieldBuiltInType<&OrderTick::msg_type, std::endian::big>,
        FieldBuiltInType<&OrderTick::channel_id, std::endian::big>,
        FieldBuiltInType<&OrderTick::sequence_num, std::endian::big>,
        FieldBuiltInType<&OrderTick::timestamp_ns, std::endian::big>,
        FieldBuiltInType<&OrderTick::symbol>,
        FieldBuiltInType<&OrderTick::side, std::endian::big>,
        FieldPadding<3>,
        FieldBuiltInType<&OrderTick::price, std::endian::big>,
        FieldBuiltInType<&OrderTick::quantity, std::endian::big>,
        FieldBuiltInType<&OrderTick::order_flags, std::endian::little>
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
template <typename T>
class OrderTickFixture : public benchmark::Fixture
{
public:
    OrderTickFixture()
        : input(sample_count), output(sample_count)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            input[i]   = make_sample_tick();
            readers[i] = std::span<const std::byte> { output[i] };
            writers[i] = std::span<std::byte> { output[i] };
        }
    }

protected:
    using Policy = T;
    std::vector<OrderTick>                                    input;
    std::vector<std::array<std::byte, OrderTickSchema::size>> output;
    std::array<std::span<const std::byte>, sample_count>      readers;
    std::array<std::span<std::byte>, sample_count>            writers;
};


BENCHMARK_TEMPLATE_METHOD_F(OrderTickFixture, serialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = this->writers[i];
            OrderTickSchema::template serialize<typename Base::Policy>(this->input[i], w);
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_DEFINE_F(OrderTickFixture, serialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = writers[i];
            handwritten_serialize(w.data(), input[i]);
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(OrderTickFixture, serialize, CheckedPolicy)->Name("MarketData\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(OrderTickFixture, serialize, FastPolicy)->Name("MarketData\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(OrderTickFixture, serialize, UncheckedPolicy)->Name("MarketData\\serialize\\UncheckedPolicy");

BENCHMARK_REGISTER_F(OrderTickFixture, serialize_handwritten)->Name("MarketData\\serialize\\ByHandWritten------->");


BENCHMARK_TEMPLATE_METHOD_F(OrderTickFixture, deserialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = this->readers[i];
            OrderTickSchema::deserialize<typename Base::Policy>(r, this->input[i]);
            benchmark::DoNotOptimize(this->input[i]);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_DEFINE_F(OrderTickFixture, deserialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = readers[i];
            handwritten_deserialize(r.data(), input[i]);
            benchmark::DoNotOptimize(input[i]);
            benchmark::ClobberMemory();
        }
    }

    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}
BENCHMARK_TEMPLATE_INSTANTIATE_F(OrderTickFixture, deserialize, CheckedPolicy)->Name("MarketData\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(OrderTickFixture, deserialize, FastPolicy)->Name("MarketData\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(OrderTickFixture, deserialize, UncheckedPolicy)->Name("MarketData\\deserialize\\UncheckedPolicy");

BENCHMARK_REGISTER_F(OrderTickFixture, deserialize_handwritten)->Name("MarketData\\deserialize\\ByHandWritten------->");


BENCHMARK_TEMPLATE_DEFINE_F(OrderTickFixture, get, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::uint64_t result = OrderTickSchema::get<2>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * OrderTickSchema::field_type<1>::size * sample_count);
}

BENCHMARK_REGISTER_F(OrderTickFixture, get)->Name("MarketData\\get");

BENCHMARK_TEMPLATE_DEFINE_F(OrderTickFixture, try_get, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::optional<std::uint64_t> result = OrderTickSchema::try_get<2>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * OrderTickSchema::field_type<1>::size * sample_count);
}

BENCHMARK_REGISTER_F(OrderTickFixture, try_get)->Name("MarketData\\try_get");


BENCHMARK_TEMPLATE_DEFINE_F(OrderTickFixture, view, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> result = OrderTickSchema::view<4>(readers[i]);
            benchmark::DoNotOptimize(result.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * OrderTickSchema::field_type<4>::size * sample_count);
}

BENCHMARK_REGISTER_F(OrderTickFixture, try_get)->Name("MarketData\\view");


//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
