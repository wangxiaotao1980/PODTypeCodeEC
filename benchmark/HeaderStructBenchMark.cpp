/***************************************************************************************************************************************************************
 * @file    HeaderStructBenchMark.cpp 2026-12-24 19:48:25
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "SchemaForStruct.hpp"

#include "utility.hpp"

#include "benchmark/benchmark.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
template <typename T>
class HeaderFixture : public benchmark::Fixture
{
public:
    HeaderFixture()
        : input(sample_count), output(sample_count)
    {
        std::uint64_t seed = UINT64_C(0x987654321abcedf0);
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            input[i]   = make_header(seed);
            readers[i] = std::span<const std::byte> { output[i] };
            writers[i] = std::span<std::byte> { output[i] };
        }
    }

protected:
    using Policy = T;
    std::vector<Header>                                    input;
    std::vector<std::array<std::byte, HeaderSchema::size>> output;
    std::array<std::span<const std::byte>, sample_count>   readers;
    std::array<std::span<std::byte>, sample_count>         writers;
};

BENCHMARK_TEMPLATE_METHOD_F(HeaderFixture, serialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = this->writers[i];
            HeaderSchema::serialize<typename Base::Policy>(this->input[i], w);
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(HeaderFixture, serialize, CheckedPolicy)->Name("Header\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(HeaderFixture, serialize, FastPolicy)->Name("Header\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(HeaderFixture, serialize, UncheckedPolicy)->Name("Header\\serialize\\UncheckedPolicy");

BENCHMARK_TEMPLATE_DEFINE_F(HeaderFixture, serialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = writers[i];
            serialize_Header(input[i], w.data());
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_REGISTER_F(HeaderFixture, serialize_handwritten)->Name("Header\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_METHOD_F(HeaderFixture, deserialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = this->readers[i];
            HeaderSchema::deserialize<typename Base::Policy>(r, this->input[i]);
            benchmark::DoNotOptimize(this->input[i]);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(HeaderFixture, deserialize, CheckedPolicy)->Name("Header\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(HeaderFixture, deserialize, FastPolicy)->Name("Header\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(HeaderFixture, deserialize, UncheckedPolicy)->Name("Header\\deserialize\\UncheckedPolicy");

BENCHMARK_TEMPLATE_DEFINE_F(HeaderFixture, deserialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = readers[i];
            deserialize_Header(r.data(), input[i]);
            benchmark::DoNotOptimize(input[i]);
            benchmark::ClobberMemory();
        }
    }

    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_REGISTER_F(HeaderFixture, deserialize_handwritten)->Name("Header\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_DEFINE_F(HeaderFixture, get, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::uint32_t result = HeaderSchema::get<1>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::field_type<1>::size * sample_count);
}

BENCHMARK_REGISTER_F(HeaderFixture, get)->Name("Header\\get");

BENCHMARK_TEMPLATE_DEFINE_F(HeaderFixture, try_get, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::optional<std::uint32_t> result = HeaderSchema::try_get<1>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::field_type<1>::size * sample_count);
}

BENCHMARK_REGISTER_F(HeaderFixture, try_get)->Name("Header\\try_get");
////
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
