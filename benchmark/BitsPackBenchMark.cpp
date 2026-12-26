/***************************************************************************************************************************************************************
 * @file    BitsPackBenchMark.cpp 2026-12-25 19:08:10
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "SchemaForStruct.hpp"

#include "utility.hpp"

#include "benchmark/benchmark.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct Bits
    {
        std::uint8_t priority : 3;
        std::uint8_t channel  : 4;
        std::uint8_t ready    : 1;
    };

    using BitsSchema = Schema<Field8BitsPack<BitOrder::msb_first,
                                             BitsPart<3, [](const Bits& m) noexcept
                                                      {
                                                          return m.priority;
                                                      },
                                                      [](Bits& m, const std::uint8_t v) noexcept
                                                      {
                                                          m.priority = v;
                                                      }>,
                                             BitsPart<4, [](const Bits& m) noexcept
                                                      {
                                                          return m.channel;
                                                      },
                                                      [](Bits& m, const std::uint8_t v) noexcept
                                                      {
                                                          m.channel = v;
                                                      }>,
                                             BitsPart<1, [](const Bits& m) noexcept
                                                      {
                                                          return m.ready;
                                                      },
                                                      [](Bits& m, const std::uint8_t v) noexcept
                                                      {
                                                          m.ready = v;
                                                      }>>>;

    inline std::byte* serialize_Bits(const Bits& bits, std::byte* p) noexcept
    {
        *p = static_cast<std::byte>((bits.priority << 5) | (bits.channel << 1) | bits.ready);

        return p + 1;
    }

    inline const std::byte* deserialize_Bits(const std::byte* p, Bits& bits) noexcept
    {
        std::uint8_t value = std::bit_cast<uint8_t>(*p);
        bits = static_cast<Bits>(((value & 0xE0) >> 5) |((value & 0x1E) << 2) |((value & 0x01) << 7));

        return p + 1;
    }



    template <typename T>
    class BitsFixture : public benchmark::Fixture
    {
    public:
        BitsFixture()
            : input(sample_count), output(sample_count)
        {
            std::uint64_t seed = UINT64_C(0x987654321abcedf0);
            for (std::size_t i = 0; i < sample_count; ++i)
            {
                input[i]   = std::bit_cast<Bits>(value<uint8_t>(seed));
                readers[i] = std::span<const std::byte> { output[i] };
                writers[i] = std::span<std::byte> { output[i] };
            }
        }

    protected:
        using Policy = T;
        std::vector<Bits>                                    input;
        std::vector<std::array<std::byte, BitsSchema::size>> output;
        std::array<std::span<const std::byte>, sample_count> readers;
        std::array<std::span<std::byte>, sample_count>       writers;
    };
}

BENCHMARK_TEMPLATE_METHOD_F(BitsFixture, serialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = this->writers[i];
            BitsSchema::serialize<typename Base::Policy>(this->input[i], w);
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * BitsSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_DEFINE_F(BitsFixture, serialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = writers[i];
            serialize_Bits(this->input[i], w.data());
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * BitsSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(BitsFixture, serialize, CheckedPolicy)->Name("Bits\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(BitsFixture, serialize, FastPolicy)->Name("Bits\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(BitsFixture, serialize, UncheckedPolicy)->Name("Bits\\serialize\\UncheckedPolicy");
BENCHMARK_REGISTER_F(BitsFixture, serialize_handwritten)->Name("Bits\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_METHOD_F(BitsFixture, deserialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = this->readers[i];
            BitsSchema::deserialize<typename Base::Policy>(r, this->input[i]);
            benchmark::DoNotOptimize(this->input[i]);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * BitsSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_DEFINE_F(BitsFixture, deserialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = readers[i];
            deserialize_Bits(r.data(), input[i]);
            benchmark::DoNotOptimize(input[i]);
            benchmark::ClobberMemory();
        }
    }

    st.SetBytesProcessed(st.iterations() * BitsSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(BitsFixture, deserialize, CheckedPolicy)->Name("Bits\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(BitsFixture, deserialize, FastPolicy)->Name("Bits\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(BitsFixture, deserialize, UncheckedPolicy)->Name("Bits\\deserialize\\UncheckedPolicy");
BENCHMARK_REGISTER_F(BitsFixture, deserialize_handwritten)->Name("Bits\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_DEFINE_F(BitsFixture, get, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::uint8_t result = BitsSchema::get<0>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * BitsSchema::field_type<0>::size * sample_count);
}

BENCHMARK_REGISTER_F(BitsFixture, get)->Name("Bits\\get");

BENCHMARK_TEMPLATE_DEFINE_F(BitsFixture, try_get, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::optional<std::uint8_t> result = BitsSchema::try_get<0>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * BitsSchema::field_type<0>::size * sample_count);
}

BENCHMARK_REGISTER_F(BitsFixture, try_get)->Name("Bits\\try_get");



//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
