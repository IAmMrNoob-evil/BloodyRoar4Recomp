#include "runtime/ps2_vu1.h"
#include "ps2_vu1_detail.h"

#include <array>
#include <cmath>
#include <cstring>
#include <limits>

namespace
{
    int32_t vuFloatToInt(float value, float scale)
    {
        const double scaled = static_cast<double>(value) * static_cast<double>(scale);
        if (scaled >= static_cast<double>(std::numeric_limits<int32_t>::max()))
            return std::numeric_limits<int32_t>::max();
        if (scaled <= static_cast<double>(std::numeric_limits<int32_t>::min()))
            return std::numeric_limits<int32_t>::min();
        return static_cast<int32_t>(scaled);
    }
}

namespace
{
    // Arithmetic of an FMAC instruction: an optional product of fs and the second operand, and an optional sum.
    enum FmacKind : uint8_t
    {
        FmacNone = 0,
        FmacAdd,  // fs + b
        FmacSub,  // fs - b
        FmacMul,  // fs * b
        FmacMadd, // ACC + fs * b
        FmacMsub  // ACC - fs * b
    };

    enum FmacSource : uint8_t
    {
        SourceBroadcast,
        SourceVector,
        SourceQ,
        SourceI
    };

    struct FmacOp
    {
        FmacKind kind = FmacNone;
        FmacSource source = SourceVector;
    };

    // The FD forms (bits 5:0) and the ACC forms (the special selector) share this layout.
    constexpr std::array<FmacOp, 0x30> makeFmacTable()
    {
        std::array<FmacOp, 0x30> table{};
        constexpr FmacKind broadcastKinds[4] = {FmacAdd, FmacSub, FmacMadd, FmacMsub};
        for (uint32_t op = 0; op < 0x10u; ++op)
            table[op] = {broadcastKinds[op >> 2], SourceBroadcast};
        for (uint32_t op = 0x18u; op < 0x1Cu; ++op)
            table[op] = {FmacMul, SourceBroadcast};
        table[0x1C] = {FmacMul, SourceQ};
        table[0x1E] = {FmacMul, SourceI};
        table[0x20] = {FmacAdd, SourceQ};
        table[0x21] = {FmacMadd, SourceQ};
        table[0x22] = {FmacAdd, SourceI};
        table[0x23] = {FmacMadd, SourceI};
        table[0x24] = {FmacSub, SourceQ};
        table[0x25] = {FmacMsub, SourceQ};
        table[0x26] = {FmacSub, SourceI};
        table[0x27] = {FmacMsub, SourceI};
        table[0x28] = {FmacAdd, SourceVector};
        table[0x29] = {FmacMadd, SourceVector};
        table[0x2A] = {FmacMul, SourceVector};
        table[0x2C] = {FmacSub, SourceVector};
        table[0x2D] = {FmacMsub, SourceVector};
        return table;
    }
    constexpr std::array<FmacOp, 0x30> kFmacTable = makeFmacTable();

    // Lane masks come out of movemask as x = bit 0; the MAC flags want x = bit 3.
    constexpr uint8_t kReverseLanes[16] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15};

    // True in every lane whose exponent is in [low, high].
    inline __m128i exponentBetween(__m128 value, int low, int high)
    {
        const __m128i magnitude = _mm_and_si128(_mm_castps_si128(value), _mm_set1_epi32(0x7FFFFFFF));
        return _mm_and_si128(_mm_cmpgt_epi32(magnitude, _mm_set1_epi32((low << 23) - 1)),
                             _mm_cmpgt_epi32(_mm_set1_epi32((high + 1) << 23), magnitude));
    }

    inline __m128i isZero(__m128 value)
    {
        return _mm_cmpeq_epi32(_mm_slli_epi32(_mm_castps_si128(value), 1), _mm_setzero_si128());
    }
}

// Executes an add, subtract, multiply or multiply-add on four lanes at once. Returns false without any effect when a
// lane needs the exact path (denormal, maximum or overflowing values, or a sum that mostly cancelled out).
bool VU1Interpreter::tryExecFmac(uint32_t instr)
{
    const uint32_t direct = instr & 0x3Fu;
    const bool toAcc = direct >= 0x3Cu;
    const uint32_t op = toAcc ? ((instr & 3u) | ((instr >> 4) & 0x7Cu)) : direct;
    if (op >= kFmacTable.size() || kFmacTable[op].kind == FmacNone)
        return false;
    const FmacOp fmac = kFmacTable[op];

    const __m128 a = _mm_loadu_ps(m_state.vf[FS(instr)]);
    __m128 b;
    switch (fmac.source)
    {
    case SourceBroadcast:
        b = _mm_set1_ps(m_state.vf[FT(instr)][op & 3u]);
        break;
    case SourceQ:
        b = _mm_set1_ps(m_state.q);
        break;
    case SourceI:
        b = _mm_set1_ps(m_state.i);
        break;
    default:
        b = _mm_loadu_ps(m_state.vf[FT(instr)]);
        break;
    }

    const auto plain = [](__m128 value)
    {
        return _mm_or_si128(exponentBetween(value, 1, 254), isZero(value));
    };
    __m128i exact = _mm_and_si128(plain(a), plain(b));
    const uint8_t dest = DEST(instr);
    const __m128i lanes = vuLaneMask(dest);
    const uint32_t laneBits = kReverseLanes[dest];

    __m128 result;
    uint32_t extraSticky = 0u;
    if (fmac.kind == FmacAdd || fmac.kind == FmacSub)
    {
        result = fmac.kind == FmacAdd ? _mm_add_ps(a, b) : _mm_sub_ps(a, b);
        exact = _mm_and_si128(exact, _mm_or_si128(exponentBetween(result, 1, 253), isZero(result)));
    }
    else
    {
        const __m128 product = _mm_mul_ps(a, b);
        const __m128i zeroFactor = _mm_or_si128(isZero(a), isZero(b));
        exact = _mm_and_si128(exact, _mm_or_si128(exponentBetween(product, 2, 253), zeroFactor));
        if (fmac.kind == FmacMul)
        {
            result = product;
        }
        else
        {
            const __m128 acc = _mm_loadu_ps(m_state.acc);
            result = fmac.kind == FmacMadd ? _mm_add_ps(acc, product) : _mm_sub_ps(acc, product);
            // The product was rounded before the sum, so a small sum only has the right flags when the
            // product was exactly zero.
            const __m128i smallSum = _mm_or_si128(exponentBetween(result, 1, 253), isZero(result));
            exact = _mm_and_si128(exact, plain(acc));
            exact = _mm_and_si128(exact, _mm_or_si128(exponentBetween(result, 64, 253), _mm_and_si128(zeroFactor, smallSum)));
            const uint32_t productSign = static_cast<uint32_t>(_mm_movemask_ps(product)) & laneBits;
            const uint32_t productZero = static_cast<uint32_t>(_mm_movemask_ps(_mm_castsi128_ps(zeroFactor))) & laneBits;
            extraSticky = (productZero != 0u ? 0x1u : 0u) | (productSign != 0u ? 0x2u : 0u);
        }
    }
    if ((static_cast<uint32_t>(_mm_movemask_ps(_mm_castsi128_ps(exact))) & laneBits) != laneBits)
        return false;

    float *target = toAcc ? m_state.acc : m_state.vf[FD(instr)];
    const __m128i old = _mm_castps_si128(_mm_loadu_ps(target));
    _mm_storeu_ps(target, _mm_castsi128_ps(_mm_or_si128(_mm_andnot_si128(lanes, old), _mm_and_si128(lanes, _mm_castps_si128(result)))));
    if (dest != 0u)
    {
        const uint32_t sign = static_cast<uint32_t>(_mm_movemask_ps(result)) & laneBits;
        const uint32_t zero = static_cast<uint32_t>(_mm_movemask_ps(_mm_castsi128_ps(isZero(result)))) & laneBits;
        queueFmacFlags(kReverseLanes[zero] | (static_cast<uint32_t>(kReverseLanes[sign]) << 4),
                       (zero != 0u ? 0x1u : 0u) | (sign != 0u ? 0x2u : 0u), extraSticky);
    }
    return true;
}

// ============================================================================
// Upper instructions (FMAC pipeline)
// ============================================================================
void VU1Interpreter::execUpper(uint32_t instr)
{
    if (tryExecFmac(instr))
        return;
    if ((instr & 0x7FFu) == 0x2FFu) // NOP
        return;

    m_currentUpperInstruction = instr;
    uint8_t dest = DEST(instr);
    uint8_t ft = FT(instr);
    uint8_t fs = FS(instr);
    uint8_t fd = FD(instr);
    uint8_t op = instr & 0x3F;

    float *vd = m_state.vf[fd];
    float normalizedVs[4];
    float normalizedVt[4];
    float normalizedAcc[4];
    for (uint32_t component = 0; component < 4u; ++component)
    {
        normalizedVs[component] = normalizeOperand(m_state.vf[fs][component]);
        normalizedVt[component] = normalizeOperand(m_state.vf[ft][component]);
        normalizedAcc[component] = normalizeOperand(m_state.acc[component]);
    }
    const float *vs = normalizedVs;
    const float *vt = normalizedVt;
    const float *acc = normalizedAcc;
    const float q = normalizeOperand(m_state.q);
    const float i = normalizeOperand(m_state.i);
    float result[4];

    // Upper opcode decoding (bits 5:0 of upper word)
    switch (op)
    {
    case 0x00:
    case 0x01:
    case 0x02:
    case 0x03: // ADDbc
    {
        float bc = broadcast(vt, op & 3);
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] + bc;
        applyFmacDest(vd, result, dest);
        return;
    }
    case 0x04:
    case 0x05:
    case 0x06:
    case 0x07: // SUBbc
    {
        float bc = broadcast(vt, op & 3);
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] - bc;
        applyFmacDest(vd, result, dest);
        return;
    }
    case 0x08:
    case 0x09:
    case 0x0A:
    case 0x0B: // MADDbc
    {
        float bc = broadcast(vt, op & 3);
        for (int c = 0; c < 4; c++)
            result[c] = acc[c] + vs[c] * bc;
        applyFmacDest(vd, result, dest);
        return;
    }
    case 0x0C:
    case 0x0D:
    case 0x0E:
    case 0x0F: // MSUBbc
    {
        float bc = broadcast(vt, op & 3);
        for (int c = 0; c < 4; c++)
            result[c] = acc[c] - vs[c] * bc;
        applyFmacDest(vd, result, dest);
        return;
    }
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13: // MAXbc
    {
        float bc = broadcast(vt, op & 3);
        for (int c = 0; c < 4; c++)
            result[c] = (vs[c] > bc) ? vs[c] : bc;
        applyDest(vd, result, dest);
        return;
    }
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17: // MINIbc
    {
        float bc = broadcast(vt, op & 3);
        for (int c = 0; c < 4; c++)
            result[c] = (vs[c] < bc) ? vs[c] : bc;
        applyDest(vd, result, dest);
        return;
    }
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x1B: // MULbc
    {
        float bc = broadcast(vt, op & 3);
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] * bc;
        applyFmacDest(vd, result, dest);
        return;
    }
    case 0x1C: // MULq
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] * q;
        applyFmacDest(vd, result, dest);
        return;
    case 0x1D: // MAXi
        for (int c = 0; c < 4; c++)
            result[c] = (vs[c] > i) ? vs[c] : i;
        applyDest(vd, result, dest);
        return;
    case 0x1E: // MULi
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] * i;
        applyFmacDest(vd, result, dest);
        return;
    case 0x1F: // MINIi
        for (int c = 0; c < 4; c++)
            result[c] = (vs[c] < i) ? vs[c] : i;
        applyDest(vd, result, dest);
        return;
    case 0x20: // ADDq
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] + q;
        applyFmacDest(vd, result, dest);
        return;
    case 0x21: // MADDq
        for (int c = 0; c < 4; c++)
            result[c] = acc[c] + vs[c] * q;
        applyFmacDest(vd, result, dest);
        return;
    case 0x22: // ADDi
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] + i;
        applyFmacDest(vd, result, dest);
        return;
    case 0x23: // MADDi
        for (int c = 0; c < 4; c++)
            result[c] = acc[c] + vs[c] * i;
        applyFmacDest(vd, result, dest);
        return;
    case 0x24: // SUBq
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] - q;
        applyFmacDest(vd, result, dest);
        return;
    case 0x25: // MSUBq
        for (int c = 0; c < 4; c++)
            result[c] = acc[c] - vs[c] * q;
        applyFmacDest(vd, result, dest);
        return;
    case 0x26: // SUBi
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] - i;
        applyFmacDest(vd, result, dest);
        return;
    case 0x27: // MSUBi
        for (int c = 0; c < 4; c++)
            result[c] = acc[c] - vs[c] * i;
        applyFmacDest(vd, result, dest);
        return;
    case 0x28: // ADD
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] + vt[c];
        applyFmacDest(vd, result, dest);
        return;
    case 0x29: // MADD
        for (int c = 0; c < 4; c++)
            result[c] = acc[c] + vs[c] * vt[c];
        applyFmacDest(vd, result, dest);
        return;
    case 0x2A: // MUL
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] * vt[c];
        applyFmacDest(vd, result, dest);
        return;
    case 0x2B: // MAX
        for (int c = 0; c < 4; c++)
            result[c] = (vs[c] > vt[c]) ? vs[c] : vt[c];
        applyDest(vd, result, dest);
        return;
    case 0x2C: // SUB
        for (int c = 0; c < 4; c++)
            result[c] = vs[c] - vt[c];
        applyFmacDest(vd, result, dest);
        return;
    case 0x2D: // MSUB
        for (int c = 0; c < 4; c++)
            result[c] = acc[c] - vs[c] * vt[c];
        applyFmacDest(vd, result, dest);
        return;
    case 0x2E: // OPMSUB
        result[0] = acc[0] - vs[1] * vt[2];
        result[1] = acc[1] - vs[2] * vt[0];
        result[2] = acc[2] - vs[0] * vt[1];
        result[3] = 0.0f;
        applyFmacDest(vd, result, dest);
        return;
    case 0x2F: // MINI
        for (int c = 0; c < 4; c++)
            result[c] = (vs[c] < vt[c]) ? vs[c] : vt[c];
        applyDest(vd, result, dest);
        return;

    // Upper special group (low op 0x3C..0x3F).
    // Like lower1 special, the real selector is not just bits 5:0.  Dobie decodes:
    //   op = (instr & 0x3) | ((instr >> 4) & 0x7C)
    // Several instructions in this group also use FT as the destination, not FD.
    case 0x3C:
    case 0x3D:
    case 0x3E:
    case 0x3F:
    {
        const uint8_t specialOp = static_cast<uint8_t>((instr & 0x3u) | ((instr >> 4) & 0x7Cu));
        float *vtDest = m_state.vf[ft];

        switch (specialOp)
        {
        case 0x00:
        case 0x01:
        case 0x02:
        case 0x03: // ADDAbc
        {
            float bc = broadcast(vt, specialOp & 3);
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] + bc;
            applyFmacDestAcc(result, dest);
            return;
        }
        case 0x04:
        case 0x05:
        case 0x06:
        case 0x07: // SUBAbc
        {
            float bc = broadcast(vt, specialOp & 3);
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] - bc;
            applyFmacDestAcc(result, dest);
            return;
        }
        case 0x08:
        case 0x09:
        case 0x0A:
        case 0x0B: // MADDAbc
        {
            float bc = broadcast(vt, specialOp & 3);
            for (int c = 0; c < 4; c++)
                result[c] = acc[c] + vs[c] * bc;
            applyFmacDestAcc(result, dest);
            return;
        }
        case 0x0C:
        case 0x0D:
        case 0x0E:
        case 0x0F: // MSUBAbc
        {
            float bc = broadcast(vt, specialOp & 3);
            for (int c = 0; c < 4; c++)
                result[c] = acc[c] - vs[c] * bc;
            applyFmacDestAcc(result, dest);
            return;
        }
        case 0x10: // ITOF0
            for (int c = 0; c < 4; c++)
            {
                int32_t iv;
                std::memcpy(&iv, &m_state.vf[fs][c], 4);
                result[c] = static_cast<float>(iv);
            }
            applyDest(vtDest, result, dest);
            return;
        case 0x11: // ITOF4
            for (int c = 0; c < 4; c++)
            {
                int32_t iv;
                std::memcpy(&iv, &m_state.vf[fs][c], 4);
                result[c] = static_cast<float>(iv) / 16.0f;
            }
            applyDest(vtDest, result, dest);
            return;
        case 0x12: // ITOF12
            for (int c = 0; c < 4; c++)
            {
                int32_t iv;
                std::memcpy(&iv, &m_state.vf[fs][c], 4);
                result[c] = static_cast<float>(iv) / 4096.0f;
            }
            applyDest(vtDest, result, dest);
            return;
        case 0x13: // ITOF15
            for (int c = 0; c < 4; c++)
            {
                int32_t iv;
                std::memcpy(&iv, &m_state.vf[fs][c], 4);
                result[c] = static_cast<float>(iv) / 32768.0f;
            }
            applyDest(vtDest, result, dest);
            return;
        case 0x14: // FTOI0
            for (int c = 0; c < 4; c++)
            {
                int32_t iv = vuFloatToInt(vs[c], 1.0f);
                std::memcpy(&result[c], &iv, 4);
            }
            applyDest(vtDest, result, dest);
            return;
        case 0x15: // FTOI4
            for (int c = 0; c < 4; c++)
            {
                int32_t iv = vuFloatToInt(vs[c], 16.0f);
                std::memcpy(&result[c], &iv, 4);
            }
            applyDest(vtDest, result, dest);
            return;
        case 0x16: // FTOI12
            for (int c = 0; c < 4; c++)
            {
                int32_t iv = vuFloatToInt(vs[c], 4096.0f);
                std::memcpy(&result[c], &iv, 4);
            }
            applyDest(vtDest, result, dest);
            return;
        case 0x17: // FTOI15
            for (int c = 0; c < 4; c++)
            {
                int32_t iv = vuFloatToInt(vs[c], 32768.0f);
                std::memcpy(&result[c], &iv, 4);
            }
            applyDest(vtDest, result, dest);
            return;
        case 0x18:
        case 0x19:
        case 0x1A:
        case 0x1B: // MULAbc
        {
            float bc = broadcast(vt, specialOp & 3);
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] * bc;
            applyFmacDestAcc(result, dest);
            return;
        }
        case 0x1C: // MULAq
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] * q;
            applyFmacDestAcc(result, dest);
            return;
        case 0x1D: // ABS
            for (int c = 0; c < 4; c++)
                result[c] = std::fabs(vs[c]);
            applyDest(vtDest, result, dest);
            return;
        case 0x1E: // MULAi
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] * i;
            applyFmacDestAcc(result, dest);
            return;
        case 0x1F: // CLIP
        {
            uint32_t wBits = 0u;
            std::memcpy(&wBits, &m_state.vf[ft][3], sizeof(wBits));
            const int32_t limit = (wBits & 0x7F800000u) != 0u ? static_cast<int32_t>(wBits & 0x7FFFFFFFu) : 0x007FFFFF;

            const auto exceedsClipPlane = [limit](float value, uint32_t signMask)
            {
                uint32_t bits = 0u;
                std::memcpy(&bits, &value, sizeof(bits));
                bits ^= signMask;
                int32_t orderedBits = 0;
                std::memcpy(&orderedBits, &bits, sizeof(orderedBits));
                return orderedBits > limit;
            };

            uint32_t flags = 0u;
            if (exceedsClipPlane(m_state.vf[fs][0], 0x00000000u))
                flags |= 0x01u;
            if (exceedsClipPlane(m_state.vf[fs][0], 0x80000000u))
                flags |= 0x02u;
            if (exceedsClipPlane(m_state.vf[fs][1], 0x00000000u))
                flags |= 0x04u;
            if (exceedsClipPlane(m_state.vf[fs][1], 0x80000000u))
                flags |= 0x08u;
            if (exceedsClipPlane(m_state.vf[fs][2], 0x00000000u))
                flags |= 0x10u;
            if (exceedsClipPlane(m_state.vf[fs][2], 0x80000000u))
                flags |= 0x20u;
            queueClip(flags);
            return;
        }
        case 0x20: // ADDAq
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] + q;
            applyFmacDestAcc(result, dest);
            return;
        case 0x21: // MADDAq
            for (int c = 0; c < 4; c++)
                result[c] = acc[c] + vs[c] * q;
            applyFmacDestAcc(result, dest);
            return;
        case 0x22: // ADDAi
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] + i;
            applyFmacDestAcc(result, dest);
            return;
        case 0x23: // MADDAi
            for (int c = 0; c < 4; c++)
                result[c] = acc[c] + vs[c] * i;
            applyFmacDestAcc(result, dest);
            return;
        case 0x24: // SUBAq
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] - q;
            applyFmacDestAcc(result, dest);
            return;
        case 0x25: // MSUBAq
            for (int c = 0; c < 4; c++)
                result[c] = acc[c] - vs[c] * q;
            applyFmacDestAcc(result, dest);
            return;
        case 0x26: // SUBAi
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] - i;
            applyFmacDestAcc(result, dest);
            return;
        case 0x27: // MSUBAi
            for (int c = 0; c < 4; c++)
                result[c] = acc[c] - vs[c] * i;
            applyFmacDestAcc(result, dest);
            return;
        case 0x28: // ADDA
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] + vt[c];
            applyFmacDestAcc(result, dest);
            return;
        case 0x29: // MADDA
            for (int c = 0; c < 4; c++)
                result[c] = acc[c] + vs[c] * vt[c];
            applyFmacDestAcc(result, dest);
            return;
        case 0x2A: // MULA
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] * vt[c];
            applyFmacDestAcc(result, dest);
            return;
        case 0x2C: // SUBA
            for (int c = 0; c < 4; c++)
                result[c] = vs[c] - vt[c];
            applyFmacDestAcc(result, dest);
            return;
        case 0x2D: // MSUBA
            for (int c = 0; c < 4; c++)
                result[c] = acc[c] - vs[c] * vt[c];
            applyFmacDestAcc(result, dest);
            return;
        case 0x2E: // OPMULA
            result[0] = vs[1] * vt[2];
            result[1] = vs[2] * vt[0];
            result[2] = vs[0] * vt[1];
            result[3] = 0.0f;
            applyFmacDestAcc(result, dest);
            return;
        case 0x2F:
        case 0x30: // NOP
            return;
        default:
            reportReservedInstruction(true, instr);
            return;
        }
    }

    case 0x30:
    case 0x31:
    case 0x32:
    case 0x33:
    default:
        reportReservedInstruction(true, instr);
        return;
    }
}
