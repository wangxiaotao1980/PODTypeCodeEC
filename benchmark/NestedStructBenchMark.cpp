/***************************************************************************************************************************************************************
 * @file    NestedStructBenchMark.cpp 2026-12-25 14:52:16
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "SchemaForStruct.hpp"

#include "utility.hpp"

#include "benchmark/benchmark.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    struct Nested
    {
        Header                 header;
        std::array<Record, 32> records;
        bool                   operator==(const Nested&) const = default;
    };

    using NestedSchema = Schema<
        FieldStructType<&Nested::header, HeaderSchema>,
        FieldStructType<&Nested::records, RecordSchema>>;

    static_assert(NestedSchema::size == HeaderSchema::size + 32 * RecordSchema::size);

    inline Nested make_nested(std::uint64_t& seed)
    {
        Nested res;
        res.header = make_header(seed);
        for (int i = 0; i < 32; ++i)
        {
            res.records[i] = make_record(seed);
        }

        return res;
    }

    inline const std::byte* deserialize_Nested(const std::byte* p, Nested& t) noexcept
    {
        p = deserialize_Header(p, t.header);
        for (int i = 0; i < 32; ++i)
        {
            p = deserialize_Record(p, t.records[i]);
        }

        return p;
    }

    inline std::byte* serialize_Nested(const Nested& t, std::byte* p) noexcept
    {
        p = serialize_Header(t.header, p);
        for (int i = 0; i < 32; ++i)
        {
            p = serialize_Record(t.records[i], p);
        }

        return p;
    }

    template <typename T>
    class NestedFixture : public benchmark::Fixture
    {
    public:
        NestedFixture()
            : input(sample_count), output(sample_count)
        {
            std::uint64_t seed = UINT64_C(0x987654321abcedf0);
            for (std::size_t i = 0; i < sample_count; ++i)
            {
                input[i]   = make_nested(seed);
                readers[i] = std::span<const std::byte> { output[i] };
                writers[i] = std::span<std::byte> { output[i] };
            }
        }

    protected:
        using Policy = T;
        std::vector<Nested>                                    input;
        std::vector<std::array<std::byte, NestedSchema::size>> output;
        std::array<std::span<const std::byte>, sample_count>   readers;
        std::array<std::span<std::byte>, sample_count>         writers;
    };
}

BENCHMARK_TEMPLATE_METHOD_F(NestedFixture, serialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = this->writers[i];
            NestedSchema::serialize<typename Base::Policy>(this->input[i], w);
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * NestedSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_DEFINE_F(NestedFixture, serialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = writers[i];
            serialize_Nested(input[i], w.data());
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * NestedSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(NestedFixture, serialize, CheckedPolicy)->Name("Nested\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(NestedFixture, serialize, FastPolicy)->Name("Nested\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(NestedFixture, serialize, UncheckedPolicy)->Name("Nested\\serialize\\UncheckedPolicy");
BENCHMARK_REGISTER_F(NestedFixture, serialize_handwritten)->Name("Nested\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_METHOD_F(NestedFixture, deserialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = this->readers[i];
            NestedSchema::deserialize<typename Base::Policy>(r, this->input[i]);
            benchmark::DoNotOptimize(this->input[i]);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * NestedSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_DEFINE_F(NestedFixture, deserialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = readers[i];
            deserialize_Nested(r.data(), input[i]);
            benchmark::DoNotOptimize(input[i]);
            benchmark::ClobberMemory();
        }
    }

    st.SetBytesProcessed(st.iterations() * NestedSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(NestedFixture, deserialize, CheckedPolicy)->Name("Nested\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(NestedFixture, deserialize, FastPolicy)->Name("Nested\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(NestedFixture, deserialize, UncheckedPolicy)->Name("Nested\\deserialize\\UncheckedPolicy");
BENCHMARK_REGISTER_F(NestedFixture, deserialize_handwritten)->Name("Nested\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_DEFINE_F(NestedFixture, get, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            Header result = NestedSchema::get<0>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * NestedSchema::field_type<0>::size * sample_count);
}

BENCHMARK_REGISTER_F(NestedFixture, get)->Name("Nested\\get");

BENCHMARK_TEMPLATE_DEFINE_F(NestedFixture, try_get, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::optional<Header> result = NestedSchema::try_get<0>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * NestedSchema::field_type<0>::size * sample_count);
}

BENCHMARK_REGISTER_F(NestedFixture, try_get)->Name("Nested\\try_get");

BENCHMARK_TEMPLATE_DEFINE_F(NestedFixture, get_element, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            Record result = NestedSchema::get_element<1, 2>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * (NestedSchema::field_type<1>::size / NestedSchema::field_type<1>::count) * sample_count);
}

BENCHMARK_REGISTER_F(NestedFixture, get_element)->Name("Nested\\get_element");

BENCHMARK_TEMPLATE_DEFINE_F(NestedFixture, try_get_element, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::optional<Record> result = NestedSchema::try_get_element<1, 2>(readers[i]);
            benchmark::DoNotOptimize(result);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * (NestedSchema::field_type<1>::size / NestedSchema::field_type<1>::count) * sample_count);
}

BENCHMARK_REGISTER_F(NestedFixture, try_get_element)->Name("Nested\\try_get_element");

//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
