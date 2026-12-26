/***************************************************************************************************************************************************************
 * @file    TaggedBenchMark.cpp 2026-12-25 21:24:48
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include <random>

#include "SchemaForStruct.hpp"
#include "utility.hpp"

#include "benchmark/benchmark.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    union Payload
    {
        std::uint16_t                small;
        std::uint64_t                large;
        std::array<std::uint32_t, 4> array;
        Record                       record;
    };

    struct Tagged
    {
        std::uint8_t  tag;
        Payload       payload;
        std::uint32_t tail;
    };

    using TaggedSchema = Schema<
        FieldBuiltInType<&Tagged::tag>,
        FieldUnion<&Tagged::payload, &Tagged::tag,
                   CaseBuiltin<1, &Payload::small>,
                   CaseBuiltin<2, &Payload::large>,
                   CaseBuiltin<3, &Payload::array>,
                   CaseStruct<4, &Payload::record, RecordSchema>>,
        FieldBuiltInType<&Tagged::tail>>;

    static_assert(TaggedSchema::size == 21);

    Tagged make_tagged(std::uint64_t& seed, const std::uint8_t tag)
    {
        Tagged msg {};
        msg.tag  = tag;
        msg.tail = value<std::uint32_t>(seed);
        switch (tag)
        {
        case 1 : std::construct_at(&msg.payload.small, value<std::uint16_t>(seed));
            break;
        case 2 : std::construct_at(&msg.payload.large, value<std::uint64_t>(seed));
            break;
        case 3 :
        {
            std::construct_at(&msg.payload.array);
            for (auto& x : msg.payload.array)
            {
                x = value<std::uint32_t>(seed);
            }
            break;
        }
        case 4 : std::construct_at(&msg.payload.record,
                                   Record { value<std::uint32_t>(seed), value<float>(seed),
                                            value<float>(seed), value<std::uint16_t>(seed) }
                                  );
            break;
        }
        return msg;
    }

    inline std::byte* serialize_Tagged(const Tagged& t, std::byte* p) noexcept
    {
        const std::uint8_t tag = t.tag;
        Payload            payload;
        switch (tag)
        {
        case 1 :
            payload.small = host_to_big(t.payload.small);
            break;
        case 2 :
            payload.large = host_to_big(t.payload.large);
            break;
        case 3 :
            payload.array[0] = host_to_big(t.payload.array[0]);
            payload.array[1] = host_to_big(t.payload.array[1]);
            payload.array[2] = host_to_big(t.payload.array[2]);
            payload.array[3] = host_to_big(t.payload.array[3]);
            break;
        case 4 :
            payload.record.id = host_to_big(t.payload.record.id);
            payload.record.x     = t.payload.record.x;
            payload.record.y     = std::bit_cast<uint32_t>(host_to_big(std::bit_cast<uint32_t>(t.payload.record.y)));
            payload.record.flags = host_to_big(t.payload.record.flags);
            break;
        default :
            break;
        }

        const std::uint32_t tail = host_to_big(t.tail);

        std::memcpy(p + 0, &tag, 1);
        std::memcpy(p + 1, &payload, sizeof(payload));
        std::memcpy(p + 1 + sizeof(payload), &tail, 4);
        return p + 1 + sizeof(payload) + 4;
    }

    inline const std::byte* deserialize_Tagged(const std::byte* p, Tagged& t) noexcept
    {
        std::uint8_t  tag {};
        Payload       payload {};
        std::uint32_t tail {};

        std::memcpy(&tag, p + 0, 1);
        std::memcpy(&payload, p + 1, sizeof(payload));
        std::memcpy(&tail, p + 1 + sizeof(payload), 4);

        t.tag = tag;
        switch (tag)
        {
        case 1 :
            t.payload.small = big_to_host(payload.small);
            break;
        case 2 :
            t.payload.large = big_to_host(payload.large);
            break;
        case 3 :
            t.payload.array[0] = big_to_host(payload.array[0]);
            t.payload.array[1] = big_to_host(payload.array[1]);
            t.payload.array[2] = big_to_host(payload.array[2]);
            t.payload.array[3] = big_to_host(payload.array[3]);
            break;
        case 4 :
            t.payload.record.id = big_to_host(payload.record.id);
            t.payload.record.x     = payload.record.x;
            t.payload.record.y     = std::bit_cast<float>(big_to_host(std::bit_cast<uint32_t>(payload.record.y)));
            t.payload.record.flags = big_to_host(payload.record.flags);
            break;
        default :
            break;
        }
        t.tail = big_to_host(tail);
        return p + 1 + sizeof(payload) + 4;
    }

    template <typename T>
    class TaggedFixture : public benchmark::Fixture
    {
    public:
        TaggedFixture()
            : input(sample_count), output(sample_count)
        {
            std::uint64_t seed = UINT64_C(0x987654321abcedf0);
            for (std::size_t i = 0; i < sample_count; ++i)
            {
                input[i]   = make_tagged(seed, static_cast<std::uint8_t>(1 + next(seed) % 4));
                readers[i] = std::span<const std::byte> { output[i] };
                writers[i] = std::span<std::byte> { output[i] };
            }
        }

    protected:
        using Policy = T;
        std::vector<Tagged>                                    input;
        std::vector<std::array<std::byte, TaggedSchema::size>> output;
        std::array<std::span<const std::byte>, sample_count>   readers;
        std::array<std::span<std::byte>, sample_count>         writers;
    };
}

BENCHMARK_TEMPLATE_METHOD_F(TaggedFixture, serialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = this->writers[i];
            TaggedSchema::serialize<typename Base::Policy>(this->input[i], w);
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * TaggedSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_DEFINE_F(TaggedFixture, serialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w = writers[i];
            serialize_Tagged(input[i], w.data());
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(TaggedFixture, serialize, CheckedPolicy)->Name("Tagged\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(TaggedFixture, serialize, FastPolicy)->Name("Tagged\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(TaggedFixture, serialize, UncheckedPolicy)->Name("Tagged\\serialize\\UncheckedPolicy");
BENCHMARK_REGISTER_F(TaggedFixture, serialize_handwritten)->Name("Tagged\\serialize\\ByHandWritten------->");


BENCHMARK_TEMPLATE_METHOD_F(TaggedFixture, deserialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = this->readers[i];
            TaggedSchema::deserialize<typename Base::Policy>(r, this->input[i]);
            benchmark::DoNotOptimize(this->input[i]);
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * TaggedSchema::size * sample_count);
}
BENCHMARK_TEMPLATE_DEFINE_F(TaggedFixture, deserialize_handwritten, Empty)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r = readers[i];
            deserialize_Tagged(r.data(), input[i]);
            benchmark::DoNotOptimize(input[i]);
            benchmark::ClobberMemory();
        }
    }

    st.SetBytesProcessed(st.iterations() * HeaderSchema::size * sample_count);
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(TaggedFixture, deserialize, CheckedPolicy)->Name("Tagged\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(TaggedFixture, deserialize, FastPolicy)->Name("Tagged\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(TaggedFixture, deserialize, UncheckedPolicy)->Name("Tagged\\deserialize\\UncheckedPolicy");
BENCHMARK_REGISTER_F(TaggedFixture, deserialize_handwritten)->Name("Tagged\\deserialize\\ByHandWritten------->");
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
