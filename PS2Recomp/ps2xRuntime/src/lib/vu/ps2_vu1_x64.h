#ifndef PS2_VU1_X64_H
#define PS2_VU1_X64_H

#include <cstdint>
#include <cstring>

// A minimal x86-64 assembler for the VU1 recompiler. It only knows the instruction forms the recompiler needs:
// 32-bit integer operations and AVX instructions on 128-bit registers.
namespace vu1x64
{
    enum Gpr : uint8_t
    {
        RAX,
        RCX,
        RDX,
        RBX,
        RSP,
        RBP,
        RSI,
        RDI,
        R8,
        R9,
        R10,
        R11,
        R12,
        R13,
        R14,
        R15
    };

    enum Condition : uint8_t
    {
        CondE = 4,
        CondNE = 5,
        CondL = 12,
        CondGE = 13,
        CondLE = 14,
        CondG = 15
    };

    // A register or a memory location [base + index + disp].
    struct Operand
    {
        enum Kind : uint8_t
        {
            Register,
            Memory
        };
        Kind kind = Register;
        uint8_t reg = 0;
        int8_t index = -1;
        int32_t disp = 0;
    };

    inline Operand reg(int number) { return {Operand::Register, static_cast<uint8_t>(number)}; }
    inline Operand mem(int base, int32_t disp = 0, int index = -1)
    {
        return {Operand::Memory, static_cast<uint8_t>(base), static_cast<int8_t>(index), disp};
    }

    class Assembler
    {
    public:
        void setRange(uint8_t *begin, uint8_t *end)
        {
            m_at = begin;
            m_end = end;
        }
        uint8_t *at() const { return m_at; }
        void setAt(uint8_t *at) { m_at = at; }
        size_t room() const { return static_cast<size_t>(m_end - m_at); }

        void byte(uint32_t value) { *m_at++ = static_cast<uint8_t>(value); }
        void dword(uint32_t value)
        {
            std::memcpy(m_at, &value, sizeof(value));
            m_at += sizeof(value);
        }
        void align(uint32_t alignment, uint8_t fill)
        {
            while ((reinterpret_cast<uintptr_t>(m_at) & (alignment - 1u)) != 0u)
                byte(fill);
        }

        // ---- Integer instructions (32-bit unless stated otherwise) ----
        void mov(int dst, const Operand &src) { op(dst, src, 0x8B); }
        void store(const Operand &dst, int src) { op(src, dst, 0x89); }
        void movImm(int dst, uint32_t value)
        {
            if (value == 0u)
            {
                alu(0x33, dst, reg(dst)); // xor
                return;
            }
            if (dst >= 8)
                byte(0x41);
            byte(0xB8 + (dst & 7));
            dword(value);
        }
        void storeImm(const Operand &dst, uint32_t value)
        {
            op(0, dst, 0xC7);
            dword(value);
        }
        void mov64(int dst, const Operand &src) { op(dst, src, 0x8B, true); }
        void alu(uint8_t opcode, int dst, const Operand &src) { op(dst, src, opcode); }
        void and_(int dst, const Operand &src) { alu(0x23, dst, src); }
        void or_(int dst, const Operand &src) { alu(0x0B, dst, src); }
        void cmp(int dst, const Operand &src) { alu(0x3B, dst, src); }
        void aluImm(int extension, int dst, int32_t value)
        {
            const bool small = value >= -128 && value <= 127;
            op(extension, reg(dst), small ? 0x83 : 0x81);
            if (small)
                byte(static_cast<uint32_t>(value));
            else
                dword(static_cast<uint32_t>(value));
        }
        void addImm(int dst, int32_t value) { aluImm(0, dst, value); }
        void orImm(int dst, int32_t value) { aluImm(1, dst, value); }
        void andImm(int dst, int32_t value) { aluImm(4, dst, value); }
        void cmpImm(int dst, int32_t value) { aluImm(7, dst, value); }
        void testImm(int dst, uint32_t value)
        {
            op(0, reg(dst), 0xF7);
            dword(value);
        }
        void shlImm(int dst, uint32_t count)
        {
            op(4, reg(dst), 0xC1);
            byte(count);
        }
        void movsx16(int dst, const Operand &src) { op(dst, src, 0x0FBF); }
        void movzx16(int dst, const Operand &src) { op(dst, src, 0x0FB7); }
        void cmp16(int left, int right)
        {
            byte(0x66);
            op(left, reg(right), 0x3B);
        }
        // Sets a register to 0 or 1. The low byte is written before the rest is cleared, so this only works for RAX-RDX.
        void setcc(Condition condition, int dst)
        {
            byte(0x0F);
            byte(0x90 + condition);
            byte(0xC0 | dst);
            byte(0x0F);
            byte(0xB6);
            byte(0xC0 | (dst << 3) | dst);
        }
        void addRsp(int32_t value)
        {
            byte(0x48);
            byte(0x81);
            byte(0xC4);
            dword(static_cast<uint32_t>(value));
        }
        void ret() { byte(0xC3); }
        void callReg(int target) { op(2, reg(target), 0xFF); }
        void movImm64(int dst, uint64_t value)
        {
            byte(dst >= 8 ? 0x49 : 0x48);
            byte(0xB8 + (dst & 7));
            std::memcpy(m_at, &value, sizeof(value));
            m_at += sizeof(value);
        }

        // ---- AVX instructions ----
        enum Prefix : uint8_t
        {
            None = 0,
            P66 = 1,
            PF3 = 2,
            PF2 = 3
        };
        enum Map : uint8_t
        {
            M0F = 1,
            M0F38 = 2,
            M0F3A = 3
        };

        void vex(Prefix prefix, Map map, uint8_t opcode, int dst, int first, const Operand &second)
        {
            const bool r = (dst & 8) != 0;
            const bool x = second.kind == Operand::Memory && second.index >= 8;
            const bool b = (second.reg & 8) != 0;
            const uint32_t vvvv = (~static_cast<uint32_t>(first) & 15u) << 3;
            if (!x && !b && map == M0F)
            {
                byte(0xC5);
                byte((r ? 0u : 0x80u) | vvvv | prefix);
            }
            else
            {
                byte(0xC4);
                byte((r ? 0u : 0x80u) | (x ? 0u : 0x40u) | (b ? 0u : 0x20u) | map);
                byte(vvvv | prefix);
            }
            byte(opcode);
            modrm(dst, second);
        }
        void vexImm(Prefix prefix, Map map, uint8_t opcode, int dst, int first, const Operand &second, uint32_t immediate)
        {
            vex(prefix, map, opcode, dst, first, second);
            byte(immediate);
        }
        void loadVector(int dst, const Operand &src) { vex(None, M0F, 0x10, dst, 0, src); }
        void storeVector(const Operand &dst, int src) { vex(None, M0F, 0x11, src, 0, dst); }
        void storeScalar(const Operand &dst, int src) { vex(PF3, M0F, 0x11, src, 0, dst); }
        void broadcast(int dst, const Operand &src) { vex(P66, M0F38, 0x18, dst, 0, src); }
        void addps(int dst, int a, const Operand &b) { vex(None, M0F, 0x58, dst, a, b); }
        void mulps(int dst, int a, const Operand &b) { vex(None, M0F, 0x59, dst, a, b); }
        void subps(int dst, int a, const Operand &b) { vex(None, M0F, 0x5C, dst, a, b); }
        void minps(int dst, int a, const Operand &b) { vex(None, M0F, 0x5D, dst, a, b); }
        void maxps(int dst, int a, const Operand &b) { vex(None, M0F, 0x5F, dst, a, b); }
        void divss(int dst, int a, const Operand &b) { vex(PF3, M0F, 0x5E, dst, a, b); }
        void sqrtss(int dst, int a, const Operand &b) { vex(PF3, M0F, 0x51, dst, a, b); }
        void andps(int dst, int a, const Operand &b) { vex(None, M0F, 0x54, dst, a, b); }
        void orps(int dst, int a, const Operand &b) { vex(None, M0F, 0x56, dst, a, b); }
        void xorps(int dst, int a, const Operand &b) { vex(None, M0F, 0x57, dst, a, b); }
        void cmpps(int dst, int a, const Operand &b, uint32_t predicate) { vexImm(None, M0F, 0xC2, dst, a, b, predicate); }
        void shufps(int dst, int a, const Operand &b, uint32_t lanes) { vexImm(None, M0F, 0xC6, dst, a, b, lanes); }
        void unpcklps(int dst, int a, const Operand &b) { vex(None, M0F, 0x14, dst, a, b); }
        void unpckhps(int dst, int a, const Operand &b) { vex(None, M0F, 0x15, dst, a, b); }
        void blendps(int dst, int a, const Operand &b, uint32_t lanesFromB) { vexImm(P66, M0F3A, 0x0C, dst, a, b, lanesFromB); }
        void cvtdq2ps(int dst, const Operand &src) { vex(None, M0F, 0x5B, dst, 0, src); }
        void cvttps2dq(int dst, const Operand &src) { vex(PF3, M0F, 0x5B, dst, 0, src); }
        void pminsd(int dst, int a, const Operand &b) { vex(P66, M0F38, 0x39, dst, a, b); }
        void pminud(int dst, int a, const Operand &b) { vex(P66, M0F38, 0x3B, dst, a, b); }
        void pmaxsd(int dst, int a, const Operand &b) { vex(P66, M0F38, 0x3D, dst, a, b); }
        void pcmpgtd(int dst, int a, const Operand &b) { vex(P66, M0F, 0x66, dst, a, b); }
        void pxor(int dst, int a, const Operand &b) { vex(P66, M0F, 0xEF, dst, a, b); }
        void movmskps(int dstGpr, int src) { vex(None, M0F, 0x50, dstGpr, 0, reg(src)); }
        void movdToVector(int dst, int srcGpr) { vex(P66, M0F, 0x6E, dst, 0, reg(srcGpr)); }
        void pshufd(int dst, const Operand &src, uint32_t lanes) { vexImm(P66, M0F, 0x70, dst, 0, src, lanes); }

    private:

        // A legacy instruction. Opcodes above 0xFF carry the 0F escape in their high byte.
        void op(int regField, const Operand &operand, uint32_t opcode, bool wide = false)
        {
            uint32_t rex = 0u;
            if (wide)
                rex |= 8u;
            if ((regField & 8) != 0)
                rex |= 4u;
            if (operand.kind == Operand::Memory && operand.index >= 8)
                rex |= 2u;
            if ((operand.reg & 8) != 0)
                rex |= 1u;
            if (rex != 0u)
                byte(0x40u | rex);
            if (opcode > 0xFFu)
                byte(opcode >> 8);
            byte(opcode);
            modrm(regField, operand);
        }

        void modrm(int regField, const Operand &operand)
        {
            const uint32_t field = static_cast<uint32_t>(regField & 7) << 3;
            if (operand.kind == Operand::Register)
            {
                byte(0xC0u | field | (operand.reg & 7u));
                return;
            }
            const uint32_t base = operand.reg & 7u;
            const bool sib = operand.index >= 0 || base == 4u;
            const uint32_t mod = operand.disp == 0 && base != 5u ? 0u : (operand.disp >= -128 && operand.disp <= 127 ? 1u : 2u);
            byte((mod << 6) | field | (sib ? 4u : base));
            if (sib)
                byte((operand.index >= 0 ? static_cast<uint32_t>(operand.index & 7) << 3 : 0x20u) | base);
            if (mod == 1u)
                byte(static_cast<uint32_t>(operand.disp));
            else if (mod == 2u)
                dword(static_cast<uint32_t>(operand.disp));
        }

        uint8_t *m_at = nullptr;
        uint8_t *m_end = nullptr;
    };
}

#endif
