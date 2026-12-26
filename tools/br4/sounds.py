"""Saves the game's music, voices and sound effects as WAV.
usage: python -I tools/br4/sounds.py [music] [voices] [effects] [OUT folder, default extracted/sounds]
Without music, voices or effects it saves all three."""
import array
import multiprocessing
import os
import struct
import sys
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fpk  # noqa: E402

GAME = os.path.join(HERE, '..', '..', 'game')
FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))
# For each shift and byte the two samples in it, low half first.
HALVES = [[(((b & 15 ^ 8) - 8) * 4096 >> s, ((b >> 4 ^ 8) - 8) * 4096 >> s) for b in range(256)] for s in range(16)]


def adpcm(data):
    """The PS2's packed sound: 16 bytes hold 28 samples, each worked out from the two before it."""
    out = array.array('h')
    a = b = 0
    for at in range(0, len(data) - 15, 16):
        c1, c2 = FILTERS[min(data[at] >> 4, 4)]
        halves = HALVES[data[at] & 15]
        block = []
        for byte in data[at + 2:at + 16]:
            for value in halves[byte]:
                value += (a * c1 + b * c2 + 32) >> 6
                if value > 32767:
                    value = 32767
                elif value < -32768:
                    value = -32768
                b, a = a, value
                block.append(value)
        out.extend(block)
    return out


def save(path, samples, rate, channels=1):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, 'wb') as out:
        out.setnchannels(channels)
        out.setsampwidth(2)
        out.setframerate(rate)
        out.writeframes(samples.tobytes())


def part(pack, start, size):
    with open(pack, 'rb') as f:
        f.seek(start)
        return f.read(size)


def song(job):
    path, pack, start, size, _ = job
    # Left and right take turns, 512 bytes each.
    data = part(pack, start, size)
    data = data[:len(data) // 1024 * 1024]
    both = array.array('h', bytes(len(data)))
    for side in (0, 1):
        both[side::2] = array.array('h', b''.join(data[i:i + 512] for i in range(side * 512, len(data), 1024)))
    save(path, both, 48000, 2)
    return len(both) / 2 / 48000


def voice(job):
    path, pack, start, size, rate = job
    samples = adpcm(part(pack, start, size) if isinstance(pack, str) else pack)
    save(path, samples, rate)
    return len(samples) / rate


def table(cfg, magic, counts, places):
    """The list of a pack: (number the game uses, start, size, pitch) for each sound in it."""
    at = cfg.find(magic)
    first = struct.unpack_from('<I', cfg, at + places)[0]
    for number in range(struct.unpack_from('<H', cfg, at + counts)[0]):
        entry = struct.unpack_from('<I', cfg, at + first + 4 * number)[0]
        if entry != 0xFFFFFFFF:
            start, size, _, pitch = struct.unpack_from('<4I', cfg, at + entry)
            yield number, start, size, (pitch & 0xFFFF ^ 0x8000) - 0x8000


def banks():
    """Every sound settings file (.cfg) with its sounds (.wfp)."""
    found = {}
    for base, _, files in os.walk(os.path.join(GAME, 'FPACK')):
        for archive in files:
            if archive.upper().endswith('.FPK'):
                with open(os.path.join(base, archive), 'rb') as f:
                    data = f.read()
                for name, offset, packed, size in fpk.entries(data):
                    if name.endswith(('.cfg', '.wfp')) and name not in found:
                        found[name] = fpk.decompress(data[offset:offset + packed], size)
    return {name[:-4]: (found[name], found.get(name[:-4] + '.wfp', b'')) for name in sorted(found) if name.endswith('.cfg')}


def effects(name, cfg, sounds, out):
    head = cfg.find(b'IECSsreV')
    if head < 0:
        return
    data = cfg.find(b'IECSdaeH', head)
    body, = struct.unpack_from('<I', cfg, data + 16)
    at = head + struct.unpack_from('<I', cfg, data + 32)[0]
    places = struct.unpack_from('<%dI' % (struct.unpack_from('<I', cfg, at + 12)[0] + 1), cfg, at + 16)
    list_ = [struct.unpack_from('<IH', cfg, at + p) for p in places if p != 0xFFFFFFFF]
    ends = sorted({start for start, _ in list_} | {min(body, len(sounds))})
    for number, (start, rate) in enumerate(list_):
        end = next((e for e in ends if e > start), start)
        yield os.path.join(out, 'effects', name, '%02d.wav' % number), sounds[start:end], 0, 0, rate


def main():
    kinds = [a for a in sys.argv[1:] if a in ('music', 'voices', 'effects')] or ['music', 'voices', 'effects']
    rest = [a for a in sys.argv[1:] if a not in ('music', 'voices', 'effects')]
    out = os.path.abspath(rest[0] if rest else os.path.join(HERE, '..', '..', 'extracted', 'sounds'))
    every = banks()
    # Half of the processor, so the PC stays usable.
    with multiprocessing.Pool(max(1, (os.cpu_count() or 2) // 2)) as pool:
        for kind in kinds:
            jobs, work = [], voice
            if kind == 'music':
                pack, work = os.path.join(GAME, 'STR', 'BGM', '3000.PFP'), song
                jobs = [(os.path.join(out, 'music', '%02d.wav' % n), pack, start, size, 0)
                        for n, start, size, _ in table(every['cmn/3000'][0], b'_MCP', 0x14, 0x10)]
            elif kind == 'voices':
                for which in ('3000', '3100'):
                    pack = os.path.join(GAME, 'STR', which + '.AFP')
                    # The pitch is in hundredths of a semitone, from 48000 samples a second.
                    jobs += [(os.path.join(out, 'voices_' + which, '%03d.wav' % n), pack, start, size, round(48000 * 2 ** (pitch / 1200)))
                             for n, start, size, pitch in table(every['cmn/' + which][0], b'CPDA', 0x2C, 0x28)]
            else:
                for name, (cfg, sounds) in every.items():
                    jobs += effects(name, cfg, sounds, out)
            seconds = sum(pool.imap_unordered(work, jobs, 4 if work is voice else 1))
            print('%-8s %5d files, %d minutes' % (kind, len(jobs), round(seconds / 60)), flush=True)
    print('in', out)


if __name__ == '__main__':
    main()
