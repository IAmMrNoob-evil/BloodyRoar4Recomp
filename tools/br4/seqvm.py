"""Works out what each Bloody Roar 4 script (.seq) instruction does to the script position, by running the
game's own handler code (from the ELF) with unknown game state: every branch that depends on the state is
taken both ways. That gives each instruction's length, jump targets and whether it can wait for the next
frame, without a hand-written table for the ~600 instruction kinds.

As a module: VM(elf).step(script, offset) -> Step. See seqdis.py for the disassembler."""
import struct

SCRIPT = 0x10000000  # where the script being read sits, outside the PS2's memory
STACK = 0x20000000
TABLE = 0x308460
M32 = 0xFFFFFFFF


class Sym:
    """An unknown value: name + offset."""
    __slots__ = ('name', 'off')

    def __init__(self, name, off=0):
        self.name, self.off = name, off & M32

    def __repr__(self):
        o = self.off - (1 << 32) if self.off >> 31 else self.off
        return self.name + ('%+#x' % o if o else '')

    def __eq__(self, other):
        return isinstance(other, Sym) and self.name == other.name and self.off == other.off

    def __hash__(self):
        return hash((self.name, self.off))


def sx(v, bits):
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


class Step:
    def __init__(self):
        self.next = set()     # offsets in the script the position can move to
        self.waits = False    # can return 0: wait for the next frame
        self.resume = set()   # offsets kept as positions to go on from (after a wait, or another thread's start)
        self.stores = set()   # script positions stored elsewhere: (where, offset)
        self.other = set()    # unresolved returns
        self.reads = set()    # script offsets read as words
        self.calls = []       # game functions called (address), in order of discovery
        self.exhausted = False


class VM:
    MAX_STEPS = 60000

    def __init__(self, elf_path):
        elf = open(elf_path, 'rb').read()
        ph = struct.unpack_from('<I', elf, 0x1C)[0]
        _, off, self.va, _, size, _ = struct.unpack_from('<6I', elf, ph)
        self.image = elf[off:off + size]
        self.handlers = [self.word(TABLE + i * 4) for i in range(0x48)]
        self.cache = {}

    def word(self, a):
        return struct.unpack_from('<I', self.image, a - self.va)[0]

    def step(self, script, offset):
        out = Step()
        group = script[offset]
        handler = self.handlers[group] if group < len(self.handlers) else 0
        if not handler:
            out.other.add('no handler')
            return out
        regs = [Sym('r%d' % i) for i in range(32)]
        regs[0] = 0
        regs[4], regs[5], regs[6] = Sym('obj'), Sym('thr'), SCRIPT + offset
        regs[29], regs[31] = STACK + 0x8000, 0xDEAD0000
        self.script = script
        self.out = out
        self.budget = self.MAX_STEPS
        # state: pc, regs, stack memory, call depth stack, branch visit counts
        todo = [(handler, regs, {}, {}, 0)]
        seen = set()
        while todo:
            pc, regs, mem, visits, depth = todo.pop()
            while True:
                self.budget -= 1
                if self.budget < 0:
                    out.exhausted = True
                    return out
                if pc == 0xDEAD0000:
                    v = self.script_value(regs[2])
                    for where, kept in mem.items():
                        kept = self.script_value(kept)
                        if isinstance(where[0], Sym) and isinstance(kept, int) and SCRIPT <= kept <= SCRIPT + len(script):
                            out.stores.add((repr(where[0]), kept - SCRIPT))
                    if isinstance(v, int):
                        if v == 0:
                            out.waits = True
                        elif SCRIPT <= v <= SCRIPT + len(script):
                            out.next.add(v - SCRIPT)
                        else:
                            out.other.add(hex(v))
                    else:
                        out.other.add(repr(v))
                    break
                op = self.word(pc)
                res = self.execute(pc, op, regs, mem)
                if res is None:
                    pc += 4
                    continue
                kind, target, link, likely = res
                slot = self.word(pc + 4)
                if kind == 'jump':
                    if link:
                        regs[31] = pc + 8
                    self.execute(pc + 4, slot, regs, mem)
                    if link:
                        if isinstance(target, int) and any(isinstance(r, int) and SCRIPT <= r < SCRIPT + len(script)
                                                           for r in regs[4:12]) and target not in self.opaque(regs, mem):
                            pc = target
                            continue
                        if isinstance(target, int) and target not in out.calls:
                            out.calls.append(target)
                        for i in (1, 2, 3, *range(4, 16), 24, 25):
                            regs[i] = Sym('?%x.%d' % (pc, i))
                        pc += 8
                        continue
                    if not isinstance(target, int):
                        out.other.add('jr %r at %x' % (target, pc))
                        break
                    pc = target
                    continue
                # conditional
                if kind is True or kind is False:
                    if kind:
                        self.execute(pc + 4, slot, regs, mem)
                        pc = target
                    else:
                        if not likely:
                            self.execute(pc + 4, slot, regs, mem)
                        pc += 8
                    continue
                n = visits.get(pc, 0)
                if n >= 2:
                    break
                visits = dict(visits)
                visits[pc] = n + 1
                r2, m2 = list(regs), dict(mem)
                self.execute(pc + 4, slot, r2, m2)
                key = (target, tuple(r2), tuple(sorted(m2.items(), key=lambda kv: str(kv[0]))))
                if key not in seen:
                    seen.add(key)
                    todo.append((target, r2, m2, visits, depth))
                if not likely:
                    self.execute(pc + 4, slot, regs, mem)
                pc += 8
        return out

    @staticmethod
    def script_value(v):
        # Object register 23 holds the script's own address, so jumps are relative to it.
        if isinstance(v, Sym) and v.name == '[[obj+0x10]+0x5c]':
            return SCRIPT + v.off & M32
        return v

    def opaque(self, regs, mem):
        return ()

    # memory
    def load(self, addr, size, signed, mem):
        if isinstance(addr, int):
            if SCRIPT <= addr < SCRIPT + len(self.script):
                o = addr - SCRIPT
                if size >= 4:
                    self.out.reads.add(o)
                return int.from_bytes(self.script[o:o + size], 'little', signed=signed) & M32
            if (addr, size) in mem:
                return mem[(addr, size)]
            if (addr, 8) in mem and size == 4:
                return mem[(addr, 8)]
            if self.va <= addr < self.va + len(self.image) and addr >= 0x300000:
                o = addr - self.va
                return int.from_bytes(self.image[o:o + size], 'little', signed=signed) & M32
            return Sym('[%x]' % addr)
        if (addr, size) in mem:
            return mem[(addr, size)]
        return Sym('[%r]' % addr)

    def execute(self, pc, w, R, mem):
        op = w >> 26
        rs, rt, rd, sa, fn = w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63
        imm = sx(w, 16)
        a, b = R[rs], R[rt]
        both = isinstance(a, int) and isinstance(b, int)

        def put(r, v):
            if r:
                R[r] = v & M32 if isinstance(v, int) else v

        def unk():
            return Sym('?%x' % pc)

        if op == 0:
            if fn in (0x00, 0x38):
                if sa == 0 or w == 0:
                    put(rd, b)
                else:
                    put(rd, b << sa if isinstance(b, int) else Sym('(%r<<%d)' % (b, sa)))
            elif fn in (0x02, 0x3A):
                put(rd, b >> sa if isinstance(b, int) else unk())
            elif fn in (0x03, 0x3B):
                put(rd, sx(b, 32) >> sa if isinstance(b, int) else unk())
            elif fn in (0x3C, 0x3E, 0x3F):  # dsll32 / dsrl32 / dsra32: used in pairs to extend 32 bits
                put(rd, b if sa == 0 else unk())
            elif fn == 0x08:
                return 'jump', a, False, False
            elif fn == 0x09:
                return 'jump', a, True, False
            elif fn in (0x0A, 0x0B):  # movz movn
                if isinstance(b, int):
                    if (b == 0) == (fn == 0x0A):
                        put(rd, a)
                else:
                    put(rd, unk())
            elif fn in (0x20, 0x21, 0x2C, 0x2D):
                if both:
                    put(rd, a + b)
                elif isinstance(a, int):
                    put(rd, Sym(b.name, b.off + a))
                elif isinstance(b, int):
                    put(rd, Sym(a.name, a.off + b))
                else:
                    put(rd, Sym('(%r + %r)' % (a, b)))
            elif fn in (0x22, 0x23, 0x2E, 0x2F):
                if both:
                    put(rd, a - b)
                elif isinstance(b, int):
                    put(rd, Sym(a.name, a.off - b))
                elif a == b:
                    put(rd, 0)
                else:
                    put(rd, unk())
            elif fn == 0x24:
                put(rd, a & b if both else 0 if 0 in (a, b) else unk())
            elif fn == 0x25:
                put(rd, a | b if both else b if a == 0 else a if b == 0 else unk())
            elif fn == 0x26:
                put(rd, a ^ b if both else unk())
            elif fn == 0x27:
                put(rd, ~(a | b) if both else unk())
            elif fn == 0x2A:
                put(rd, int(sx(a, 32) < sx(b, 32)) if both else unk())
            elif fn == 0x2B:
                put(rd, int(a < b) if both else unk())
            elif fn in (0x04, 0x06, 0x07, 0x14, 0x16, 0x17):
                put(rd, (b << (a & 31)) if both and fn == 4 else unk())
            elif fn in (0x10, 0x12, 0x18, 0x19):
                put(rd, unk())
            return None
        if op == 1:
            sel = rt & 0x1F
            if sel in (0, 1, 2, 3, 0x10, 0x11):
                c = ((sx(a, 32) < 0) == (sel & 1 == 0)) if isinstance(a, int) else None
                return c, pc + 4 + imm * 4, False, bool(sel & 2)
            return None
        if op in (2, 3):
            return 'jump', (pc & 0xF0000000) | (w & 0x3FFFFFF) << 2, op == 3, False
        if op in (4, 5, 0x14, 0x15):
            ne = op & 1
            c = ((a == b) != bool(ne)) if both or a == b else None
            return c, pc + 4 + imm * 4, False, op >= 0x14
        if op in (6, 7, 0x16, 0x17):
            c = ((sx(a, 32) <= 0) == (op & 1 == 0)) if isinstance(a, int) else None
            return c, pc + 4 + imm * 4, False, op >= 0x16
        if op in (8, 9, 0x18, 0x19):
            put(rt, a + imm if isinstance(a, int) else Sym(a.name, a.off + imm))
        elif op == 0x0A:
            put(rt, int(sx(a, 32) < imm) if isinstance(a, int) else unk())
        elif op == 0x0B:
            put(rt, int(a < (imm & M32)) if isinstance(a, int) else unk())
        elif op == 0x0C:
            put(rt, a & (w & 0xFFFF) if isinstance(a, int) else unk())
        elif op == 0x0D:
            put(rt, a | (w & 0xFFFF) if isinstance(a, int) else unk())
        elif op == 0x0E:
            put(rt, a ^ (w & 0xFFFF) if isinstance(a, int) else unk())
        elif op == 0x0F:
            put(rt, (w & 0xFFFF) << 16)
        elif op in (0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x37, 0x1E):
            size = {0x20: 1, 0x21: 2, 0x23: 4, 0x24: 1, 0x25: 2, 0x27: 4, 0x37: 8, 0x1E: 16}[op]
            at = a + imm & M32 if isinstance(a, int) else Sym(a.name, a.off + imm)
            put(rt, self.load(at, size, op in (0x20, 0x21), mem))
        elif op in (0x28, 0x29, 0x2B, 0x3F, 0x1F, 0x39):
            size = {0x28: 1, 0x29: 2, 0x2B: 4, 0x3F: 8, 0x1F: 16, 0x39: 4}[op]
            at = a + imm & M32 if isinstance(a, int) else Sym(a.name, a.off + imm)
            mem[(at, size)] = unk() if op == 0x39 else b
        elif op in (0x22, 0x26, 0x1A, 0x1B):
            put(rt, unk())
        elif op == 0x11:
            if rs == 8:
                return None if False else ('fp', pc + 4 + imm * 4, False, bool(rt & 2))
            if rs in (0, 2):
                put(rt, unk())
        elif op == 0x12:
            if rs in (1, 2):
                put(rt, unk())
        elif op == 0x1C:
            put(rd, unk())
        return None
