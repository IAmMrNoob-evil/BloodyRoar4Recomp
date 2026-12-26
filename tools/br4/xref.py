"""Finds the game code that uses an address (lui + addiu/ori/load/store pairs, jal, and words in data).
usage: xref.py HEXADDR..."""
import struct, sys
elf = open('game/SLUS_207.95', 'rb').read()
ph = struct.unpack_from('<I', elf, 0x1c)[0]
_, off, va, _, fs, _ = struct.unpack_from('<6I', elf, ph)
words = struct.unpack_from('<%dI' % (fs // 4), elf, off)
CODE_END = 0x2FF000
for arg in sys.argv[1:]:
    want = int(arg, 16)
    out = []
    high = {}
    for i, w in enumerate(words):
        at = va + i * 4
        if w == want:
            out.append('%x:data' % at)
        if at >= CODE_END:
            continue
        op = w >> 26
        rs, rt, imm = (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        if op == 3 and ((w & 0x3FFFFFF) << 2) == want:
            out.append('%x:jal' % at)
        elif op == 15:
            high[rt] = (imm << 16, i)
        elif rs in high and i - high[rs][1] < 40 and op in (9, 13, 32, 33, 35, 36, 37, 40, 41, 43, 49, 55, 57, 63):
            if (high[rs][0] + (imm if op == 13 else simm)) & 0xFFFFFFFF == want:
                out.append('%x:%s' % (at, {9: 'addr', 13: 'addr'}.get(op, 'load/store')))
    print(arg, ' '.join(out[:40]))
