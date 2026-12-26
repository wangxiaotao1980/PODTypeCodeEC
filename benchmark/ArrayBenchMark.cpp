/***************************************************************************************************************************************************************
 * @file    ArrayBenchMark.cpp 2026-12-24 22:46:38
 * @author  Wang Xiaotao<wangxiaotao1980@gmail.com>
 **************************************************************************************************************************************************************/
#include "SchemaForStruct.hpp"

#include "utility.hpp"

#include <bit>

#include "benchmark/benchmark.h"
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
namespace
{
    template <class T, std::size_t N>
    struct ArrayMessage
    {
        std::array<T, N> items {};
        bool             operator==(const ArrayMessage&) const = default;
    };

    template <class T, std::size_t N, std::endian E>
    using ArraySchema = Schema<FieldBuiltInType<&ArrayMessage<T, N>::items, E>>;

    static_assert(sizeof(ArrayMessage<std::uint8_t, 64>) == ArraySchema<std::uint8_t, 64, std::endian::little>::size);
    static_assert(sizeof(ArrayMessage<std::uint16_t, 64>) == ArraySchema<std::uint16_t, 64, std::endian::little>::size);
    static_assert(sizeof(ArrayMessage<std::uint32_t, 64>) == ArraySchema<std::uint32_t, 64, std::endian::little>::size);
    static_assert(sizeof(ArrayMessage<std::uint64_t, 64>) == ArraySchema<std::uint64_t, 64, std::endian::little>::size);

    template <class T, std::size_t N, std::endian E, typename P>
    class ArrayMessageFixture : public benchmark::Fixture
    {
    public:
        ArrayMessageFixture()
            : input(sample_count), output(sample_count)
        {
            const auto factory = [](std::uint64_t& seed)
            {
                ArrayMessage<T, N> m;
                for (auto& x : m.items)
                {
                    x = value<T>(seed);
                }
                return m;
            };

            std::uint64_t seed = UINT64_C(0x987654321abcedf0);
            for (std::size_t i = 0; i < sample_count; ++i)
            {
                input[i]   = factory(seed);
                readers[i] = std::span<const std::byte> { output[i] };
                writers[i] = std::span<std::byte> { output[i] };
            }
        }

    protected:
        using Type                              = T;
        static constexpr std::size_t Len        = N;
        static constexpr std::endian endianness = E;
        using Policy                            = P;
        std::vector<ArrayMessage<T, N>>                                input;
        std::vector<std::array<std::byte, ArraySchema<T, N, E>::size>> output;
        std::array<std::span<const std::byte>, sample_count>           readers;
        std::array<std::span<std::byte>, sample_count>                 writers;
    };

    template <std::size_t N>
    using Size = std::integral_constant<std::size_t, N>;

    template <std::endian E>
    using Endian = std::integral_constant<std::endian, E>;

    template <class T, class N, class E, class P>
    class ArrayMessageBenchmarkFixture
            : public ArrayMessageFixture<T, N::value, E::value, P>
    {};

    template <class T, std::size_t N, std::endian E>
    inline void serialize_ArrayMessage(const ArrayMessage<T, N>& t, std::byte* p) noexcept
    {
        if constexpr (sizeof(T) == 1 || E == std::endian::little)
        {
            std::memcpy(p, t.items.data(), sizeof(T) * N);
        }
        else
        {
            std::array<T, N> temp {};

            if constexpr (std::is_same_v<float, T>)
            {
                for (int i = 0; i < N; ++i)
                {
                    temp[i] = std::bit_cast<float>(host_to_big(std::bit_cast<uint32_t>(t.items[i])));
                }
            }
            else if constexpr (std::is_same_v<double, T>)
            {
                for (int i = 0; i < N; ++i)
                {
                    temp[i] = std::bit_cast<double>(host_to_big(std::bit_cast<uint64_t>(t.items[i])));
                }
            }
            else
            {
                for (int i = 0; i < N; ++i)
                {
                    temp[i] = host_to_big(t.items[i]);
                }
            }
            std::memcpy(p, temp.data(), sizeof(T) * N);
        }
    }

    template <class T, std::size_t N, std::endian E>
    inline void deserialize_ArrayMessage(const std::byte* p, ArrayMessage<T, N>& t) noexcept
    {
        if constexpr (sizeof(T) == 1 || E == std::endian::little)
        {
            std::memcpy(t.items.data(), p, sizeof(T) * N);
        }
        else
        {
            std::array<T, N> temp {};
            if constexpr (std::is_same_v<float, T>)
            {
                for (int i = 0; i < N; ++i)
                {
                    temp[i] = std::bit_cast<float>(big_to_host(std::bit_cast<uint32_t>(t.items[i])));
                }
            }
            else if constexpr (std::is_same_v<double, T>)
            {
                for (int i = 0; i < N; ++i)
                {
                    temp[i] = std::bit_cast<double>(big_to_host(std::bit_cast<uint64_t>(t.items[i])));
                }
            }
            else
            {
                for (int i = 0; i < N; ++i)
                {
                    temp[i] = big_to_host(t.items[i]);
                }
            }

            std::memcpy(t.items.data(), temp.data(), sizeof(T) * N);
        }
    }
}

BENCHMARK_TEMPLATE_METHOD_F(ArrayMessageBenchmarkFixture, serialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w   = this->writers[i];
            ArraySchema<typename Base::Type, Base::Len, Base::endianness>::template serialize<typename Base::Policy>(this->input[i], w);
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count);

    if (Base::endianness == std::endian::big)
    {
        st.counters["wire_bytes_be"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
    else
    {
        st.counters["wire_bytes_le"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
}

BENCHMARK_TEMPLATE_METHOD_F(ArrayMessageBenchmarkFixture, serialize_handwritten)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<std::byte> w   = this->writers[i];
            serialize_ArrayMessage<typename Base::Type, Base::Len, Base::endianness>(this->input[i], w.data());
            benchmark::DoNotOptimize(w.data());
            benchmark::ClobberMemory();
        }
    }

    st.SetBytesProcessed(st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count);

    if (Base::endianness == std::endian::big)
    {
        st.counters["wire_bytes_be"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
    else
    {
        st.counters["wire_bytes_le"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint8_t, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("u8x64_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint8_t, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("u8x64_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint8_t, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("u8x64_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint8_t, Size<64>, Endian<std::endian::big>, Empty)
->Name("u8x64_BE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint16_t, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("u16x64_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint16_t, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("u16x64_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint16_t, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("u16x64_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint16_t, Size<64>, Endian<std::endian::big>, Empty)
->Name("u16x64_BE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint32_t, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("u32x64_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint32_t, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("u32x64_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint32_t, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("u32x64_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint32_t, Size<64>, Endian<std::endian::big>, Empty)
->Name("u32x64_BE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("u64x64_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("u64x64_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("u64x64_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint64_t, Size<64>, Endian<std::endian::big>, Empty)
->Name("u64x64_BE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<1024>, Endian<std::endian::big>, CheckedPolicy)
->Name("u64x1024_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<1024>, Endian<std::endian::big>, FastPolicy)
->Name("u64x1024_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<1024>, Endian<std::endian::big>, UncheckedPolicy)
->Name("u64x1024_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint64_t, Size<1024>, Endian<std::endian::big>, Empty)
->Name("u64x1024_BE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("floatx64_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("floatx64_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("floatx64_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, float, Size<64>, Endian<std::endian::big>, Empty)
->Name("floatx64_BE\\serialize\\ByHandWritten------->");



BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<1024>, Endian<std::endian::big>, CheckedPolicy)
->Name("floatx1024_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<1024>, Endian<std::endian::big>, FastPolicy)
->Name("floatx1024_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<1024>, Endian<std::endian::big>, UncheckedPolicy)
->Name("floatx1024_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, float, Size<1024>, Endian<std::endian::big>, Empty)
->Name("floatx1024_BE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("doublex64_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("doublex64_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("doublex64_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, double, Size<64>, Endian<std::endian::big>, Empty)
->Name("doublex64_BE\\serialize\\ByHandWritten------->");


BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<1024>, Endian<std::endian::big>, CheckedPolicy)
->Name("doublex1024_BE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<1024>, Endian<std::endian::big>, FastPolicy)
->Name("doublex1024_BE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<1024>, Endian<std::endian::big>, UncheckedPolicy)
->Name("doublex1024_BE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, double, Size<1024>, Endian<std::endian::big>, Empty)
->Name("doublex1024_BE\\serialize\\ByHandWritten------->");

//--------------------------------------------------------------------------------------------------------------------------------------------------------------
//
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint8_t, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("u8x64_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint8_t, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("u8x64_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint8_t, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u8x64_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint8_t, Size<64>, Endian<std::endian::little>, Empty)
->Name("u8x64_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint16_t, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("u16x64_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint16_t, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("u16x64_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint16_t, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u16x64_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint16_t, Size<64>, Endian<std::endian::little>, Empty)
->Name("u16x64_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint32_t, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("u32x64_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint32_t, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("u32x64_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint32_t, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u32x64_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint32_t, Size<64>, Endian<std::endian::little>, Empty)
->Name("u32x64_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("u64x64_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("u64x64_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u64x64_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint64_t, Size<64>, Endian<std::endian::little>, Empty)
->Name("u64x64_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<1024>, Endian<std::endian::little>, CheckedPolicy)
->Name("u64x1024_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<1024>, Endian<std::endian::little>, FastPolicy)
->Name("u64x1024_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, std::uint64_t, Size<1024>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u64x1024_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, std::uint64_t, Size<1024>, Endian<std::endian::little>, Empty)
->Name("u64x1024_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("floatx64_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("floatx64_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("floatx64_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, float, Size<64>, Endian<std::endian::little>, Empty)
->Name("floatx64_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<1024>, Endian<std::endian::little>, CheckedPolicy)
->Name("floatx1024_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<1024>, Endian<std::endian::little>, FastPolicy)
->Name("floatx1024_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, float, Size<1024>, Endian<std::endian::little>, UncheckedPolicy)
->Name("floatx1024_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, float, Size<1024>, Endian<std::endian::little>, Empty)
->Name("floatx1024_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("doublex64_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("doublex64_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("doublex64_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, double, Size<64>, Endian<std::endian::little>, Empty)
->Name("doublex64_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<1024>, Endian<std::endian::little>, CheckedPolicy)
->Name("doublex1024_LE\\serialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<1024>, Endian<std::endian::little>, FastPolicy)
->Name("doublex1024_LE\\serialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize, double, Size<1024>, Endian<std::endian::little>, UncheckedPolicy)
->Name("doublex1024_LE\\serialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, serialize_handwritten, double, Size<1024>, Endian<std::endian::little>, Empty)
->Name("doublex1024_LE\\serialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_METHOD_F(ArrayMessageBenchmarkFixture, deserialize)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte>                    r   = this->readers[i];
            ArraySchema<typename Base::Type, Base::Len, Base::endianness>::template deserialize<typename Base::Policy>(r, this->input[i]);
            benchmark::DoNotOptimize(this->input[i]);
            benchmark::ClobberMemory();
        }
    }

    st.SetBytesProcessed(st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count);

    if (Base::endianness == std::endian::big)
    {
        st.counters["wire_bytes_be"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
    else
    {
        st.counters["wire_bytes_le"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
}

BENCHMARK_TEMPLATE_METHOD_F(ArrayMessageBenchmarkFixture, deserialize_handwritten)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte>                    r   = this->readers[i];
            deserialize_ArrayMessage<typename Base::Type, Base::Len, Base::endianness>(r.data(), this->input[i]);
            benchmark::DoNotOptimize(this->input[i]);
            benchmark::ClobberMemory();
        }
    }

    st.SetBytesProcessed(st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count);

    if (Base::endianness == std::endian::big)
    {
        st.counters["wire_bytes_be"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
    else
    {
        st.counters["wire_bytes_le"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint8_t, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("u8x64_BE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint8_t, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("u8x64_BE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint8_t, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("u8x64_BE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, std::uint8_t, Size<64>, Endian<std::endian::big>, Empty)
->Name("u8x64_BE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint16_t, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("u16x64_BE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint16_t, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("u16x64_BE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint16_t, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("u16x64_BE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, std::uint16_t, Size<64>, Endian<std::endian::big>, Empty)
->Name("u8x64_BE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint32_t, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("u32x64_BE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint32_t, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("u32x64_BE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint32_t, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("u32x64_BE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, std::uint32_t, Size<64>, Endian<std::endian::big>, Empty)
->Name("u32x64_BE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("floatx64_BE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("floatx64_BE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("floatx64_BE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, float, Size<64>, Endian<std::endian::big>, Empty)
->Name("floatx64_BE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<1024>, Endian<std::endian::big>, CheckedPolicy)
->Name("floatx1024_BE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<1024>, Endian<std::endian::big>, FastPolicy)
->Name("floatx1024_BE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<1024>, Endian<std::endian::big>, UncheckedPolicy)
->Name("floatx1024_BE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, float, Size<1024>, Endian<std::endian::big>, Empty)
->Name("floatx1024_BE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<64>, Endian<std::endian::big>, CheckedPolicy)
->Name("doublex64_BE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<64>, Endian<std::endian::big>, FastPolicy)
->Name("doublex64_BE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<64>, Endian<std::endian::big>, UncheckedPolicy)
->Name("doublex64_BE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, double, Size<64>, Endian<std::endian::big>, Empty)
->Name("doublex64_BE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<1024>, Endian<std::endian::big>, CheckedPolicy)
->Name("doublex1024_BE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<1024>, Endian<std::endian::big>, FastPolicy)
->Name("doublex1024_BE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<1024>, Endian<std::endian::big>, UncheckedPolicy)
->Name("doublex1024_BE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, double, Size<1024>, Endian<std::endian::big>, Empty)
->Name("doublex1024_BE\\deserialize\\ByHandWritten------->");


BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint8_t, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("u8x64_LE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint8_t, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("u8x64_LE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint8_t, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u8x64_LE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, std::uint8_t, Size<64>, Endian<std::endian::little>, Empty)
->Name("u8x64_LE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint16_t, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("u16x64_LE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint16_t, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("u16x64_LE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint16_t, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u16x64_LE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, std::uint16_t, Size<64>, Endian<std::endian::little>, Empty)
->Name("u16x64_LE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint32_t, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("u32x64_LE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint32_t, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("u32x64_LE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint32_t, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u32x64_LE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, std::uint32_t, Size<64>, Endian<std::endian::little>, Empty)
->Name("u32x64_LE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint64_t, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("u64x64_LE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint64_t, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("u64x64_LE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, std::uint64_t, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("u64x64_LE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, std::uint64_t, Size<64>, Endian<std::endian::little>, Empty)
->Name("u64x64_LE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("floatx64_LE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("floatx64_LE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("floatx64_LE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, float, Size<64>, Endian<std::endian::little>, Empty)
->Name("floatx64_LE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<1024>, Endian<std::endian::little>, CheckedPolicy)
->Name("floatx1024_LE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<1024>, Endian<std::endian::little>, FastPolicy)
->Name("floatx1024_LE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, float, Size<1024>, Endian<std::endian::little>, UncheckedPolicy)
->Name("floatx1024_LE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, float, Size<1024>, Endian<std::endian::little>, Empty)
->Name("floatx1024_LE\\deserialize\\ByHandWritten------->");


BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<64>, Endian<std::endian::little>, CheckedPolicy)
->Name("doublex64_LE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<64>, Endian<std::endian::little>, FastPolicy)
->Name("doublex64_LE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<64>, Endian<std::endian::little>, UncheckedPolicy)
->Name("doublex64_LE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, double, Size<64>, Endian<std::endian::little>, Empty)
->Name("doublex64_LE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<1024>, Endian<std::endian::little>, CheckedPolicy)
->Name("doublex1024_LE\\deserialize\\CheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<1024>, Endian<std::endian::little>, FastPolicy)
->Name("doublex1024_LE\\deserialize\\FastPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize, double, Size<1024>, Endian<std::endian::little>, UncheckedPolicy)
->Name("doublex1024_LE\\deserialize\\UncheckedPolicy");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, deserialize_handwritten, double, Size<1024>, Endian<std::endian::little>, Empty)
->Name("doublex1024_LE\\deserialize\\ByHandWritten------->");

BENCHMARK_TEMPLATE_METHOD_F(ArrayMessageBenchmarkFixture, view)(benchmark::State& st)
{
    for (auto _ : st)
    {
        for (std::size_t i = 0; i < sample_count; ++i)
        {
            std::span<const std::byte> r   = this->readers[i];
            std::span<const std::byte> res = ArraySchema<typename Base::Type, Base::Len, Base::endianness>::template view<0>(r);
            benchmark::DoNotOptimize(res.data());
            benchmark::ClobberMemory();
        }
    }
    st.SetBytesProcessed(st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count);

    if (Base::endianness == std::endian::big)
    {
        st.counters["wire_bytes_be"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
    else
    {
        st.counters["wire_bytes_le"] = st.iterations() * ArraySchema<typename Base::Type, Base::Len, Base::endianness>::size * sample_count;
    }
}

BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, view, std::uint8_t, Size<64>, Endian<std::endian::little>, Empty)->Name("u8x64_LE\\view");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, view, std::uint16_t, Size<64>, Endian<std::endian::little>, Empty)->Name("u16x64_LE\\view");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, view, std::uint32_t, Size<64>, Endian<std::endian::little>, Empty)->Name("u32x64_LE\\view");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, view, std::uint64_t, Size<64>, Endian<std::endian::little>, Empty)->Name("u64x64_LE\\view");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, view, std::uint64_t, Size<1024>, Endian<std::endian::little>, Empty)->Name("u64x1024_LE\\view");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, view, float, Size<1024>, Endian<std::endian::little>, Empty)->Name("floatx1024_LE\\view");
BENCHMARK_TEMPLATE_INSTANTIATE_F(ArrayMessageBenchmarkFixture, view, double, Size<1024>, Endian<std::endian::little>, Empty)->Name("doublex1024_LE\\view");
//
//--------------------------------------------------------------------------------------------------------------------------------------------------------------
