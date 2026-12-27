#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#if defined(USE_SSE2NEON)
#include "sse2neon.h"
#else
#include <smmintrin.h>
#endif

// VIF1's UNPACK for the usual case: S, V2, V3 or V4 with 32, 16 or 8 bit numbers, no mask, no skipped cycles. Each
// format has its own loop that fills the four numbers of a vector at once. Same result as the general loop in
// ps2_vif1_interpreter.cpp: S fills all four, the others keep what they have no number for, and with ROW all four get it
// added (mode 1), and ROW becomes the sum (mode 2).
namespace ps2_vif_unpack
{
    struct Run
    {
        uint8_t *memory;       // the VU's data, 1024 vectors
        uint32_t address;      // of the first vector, below 1024
        const uint8_t *source; // exactly count vectors are read
        uint32_t count;
        uint32_t cycle, write; // CL and WL, with CL >= WL: after every WL vectors CL - WL are left as they are
        uint32_t *row;
    };

    enum class Row { None, Add, AddAndKeep };

    template <typename Number>
    inline Number read(const uint8_t *source)
    {
        Number number;
        std::memcpy(&number, source, sizeof number);
        return number;
    }

    // Reads exactly this many bytes; the rest is 0.
    template <uint32_t Bytes>
    inline __m128i read(const uint8_t *source)
    {
        if constexpr (Bytes == 16)
            return _mm_loadu_si128(reinterpret_cast<const __m128i *>(source));
        else if constexpr (Bytes >= 8)
        {
            const __m128i first = _mm_loadl_epi64(reinterpret_cast<const __m128i *>(source));
            if constexpr (Bytes == 12)
                return _mm_unpacklo_epi64(first, _mm_cvtsi32_si128(read<int32_t>(source + 8)));
            else
                return first;
        }
        else if constexpr (Bytes == 6)
            return _mm_insert_epi16(_mm_cvtsi32_si128(read<int32_t>(source)), read<int16_t>(source + 4), 2);
        else if constexpr (Bytes == 4)
            return _mm_cvtsi32_si128(read<int32_t>(source));
        else if constexpr (Bytes == 3)
            return _mm_cvtsi32_si128(read<uint16_t>(source) | (source[2] << 16));
        else if constexpr (Bytes == 2)
            return _mm_cvtsi32_si128(read<uint16_t>(source));
        else
            return _mm_cvtsi32_si128(*source);
    }

    template <uint32_t Numbers, uint32_t Size, bool Unsigned>
    inline __m128i load(const uint8_t *source)
    {
        const __m128i packed = read<Numbers * Size>(source);
        __m128i value;
        if constexpr (Size == 4)
            value = packed;
        else if constexpr (Size == 2)
            value = Unsigned ? _mm_cvtepu16_epi32(packed) : _mm_cvtepi16_epi32(packed);
        else
            value = Unsigned ? _mm_cvtepu8_epi32(packed) : _mm_cvtepi8_epi32(packed);
        if constexpr (Numbers == 1)
            value = _mm_shuffle_epi32(value, 0);
        return value;
    }

    template <uint32_t Numbers, uint32_t Size, bool Unsigned, Row Mode>
    void run(const Run &what)
    {
        const uint8_t *source = what.source;
        uint32_t address = what.address, written = 0;
        const uint32_t skip = what.cycle - what.write;
        __m128i row = _mm_loadu_si128(reinterpret_cast<const __m128i *>(what.row));
        for (uint32_t left = what.count; left != 0; --left, source += Numbers * Size)
        {
            uint8_t *const place = what.memory + address * 16u;
            if constexpr (Size == 4 && Numbers != 1 && Mode == Row::None)
                std::memcpy(place, source, Numbers * 4u);
            else
            {
                __m128i *const vector = reinterpret_cast<__m128i *>(place);
                __m128i value = load<Numbers, Size, Unsigned>(source);
                if constexpr (Numbers == 2)
                    value = _mm_blend_epi16(value, _mm_loadu_si128(vector), 0xF0);
                else if constexpr (Numbers == 3)
                    value = _mm_blend_epi16(value, _mm_loadu_si128(vector), 0xC0);
                if constexpr (Mode != Row::None)
                    value = _mm_add_epi32(value, row);
                if constexpr (Mode == Row::AddAndKeep)
                    row = value;
                _mm_storeu_si128(vector, value);
            }
            ++address;
            if (++written == what.write)
            {
                written = 0;
                address += skip;
            }
            address &= 0x3FFu;
        }
        if constexpr (Mode == Row::AddAndKeep)
            _mm_storeu_si128(reinterpret_cast<__m128i *>(what.row), row);
    }

    using Function = void (*)(const Run &);

    template <uint32_t Size, bool Unsigned, Row Mode>
    constexpr std::array<Function, 4> kNumbers{&run<1, Size, Unsigned, Mode>, &run<2, Size, Unsigned, Mode>,
                                               &run<3, Size, Unsigned, Mode>, &run<4, Size, Unsigned, Mode>};
    template <Row Mode>
    constexpr std::array<std::array<Function, 4>, 6> kFormats{kNumbers<4, false, Mode>, kNumbers<2, false, Mode>, kNumbers<1, false, Mode>,
                                                              kNumbers<4, false, Mode>, kNumbers<2, true, Mode>, kNumbers<1, true, Mode>};

    // vn and vl as in the command (vl 0 to 2), mode as in STMOD.
    inline void unpack(const Run &what, uint32_t vn, uint32_t vl, bool zeroExtend, uint32_t mode)
    {
        const uint32_t format = vl + (zeroExtend ? 3u : 0u);
        const auto &formats = mode == 1u ? kFormats<Row::Add> : mode == 2u ? kFormats<Row::AddAndKeep> : kFormats<Row::None>;
        formats[format][vn](what);
    }
}
