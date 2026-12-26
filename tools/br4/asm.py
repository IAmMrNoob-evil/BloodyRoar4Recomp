"""Prints a game function's PS2 instructions from the runner's comments. usage: asm.py ADDR [FROM TO]"""
import glob, re, sys, os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'PS2Recomp', 'ps2xRuntime', 'src', 'runner')
a = int(sys.argv[1], 16)
lo, hi = (int(x, 16) for x in sys.argv[2:4]) if len(sys.argv) > 3 else (0, 1 << 32)
f = glob.glob(os.path.join(root, '*_0x%x.cpp' % a))
last = None
for line in open(f[0], encoding='utf-8'):
    m = re.search(r'// 0x([0-9a-f]+): 0x[0-9a-f]+\s+(.*)', line)
    if m:
        pc = int(m[1], 16)
        if pc != last and lo <= pc <= hi:
            t = re.sub(r'\s+', ' ', m[2]).replace(' (Delay Slot)', ' ;ds').strip()
            b = re.search(r'\. \+ 4 \+ \((-?0x[0-9A-F]+) << 2\)', t)
            if b:
                t = t.replace(b[0], '%x' % (pc + 4 + int(b[1], 16) * 4))
            print('%x %s' % (pc, t))
        last = pc
