#!/usr/bin/env python3
"""Build the sound bank: synthesize every wave, then lay out the image.

The image is 512 KB. It holds the chip's own tables, then for each instrument a
map from keys to zones, for each zone its voices, and each voice names a tuning
curve, a loudness curve and a wave. Samples fill the rest.
"""
from concurrent.futures import ProcessPoolExecutor
import hashlib
from pathlib import Path
import struct
import tomllib
import wave as wavefile

from curves import PITCH, RAMPS, VOLUME, loudness, tuning
from exact import D, from_db, nearest
from partials import ensemble, partial_wave, two_voices
from synth import PEAK, harmonic_wave

HERE = Path(__file__).resolve().parent
SIZE = 0x80000
RAMPS_AT, VOLUME_AT, PITCH_AT = 0x1000, 0x1400, 0x1600
INSTRUMENTS_AT, INSTRUMENTS = 0x2200, 110
KEYMAPS_AT = 0x3da0
VOICES_AT = 0x4800
TUNING_AT, LOUDNESS_AT = 0x7000, 0x7a80         # or later, if the tables before need it
LOWEST_KEY, HIGHEST_KEY = 36, 96


def recipe(name):
    with open(HERE/'recipes'/f'{name}.toml', 'rb') as file:
        return tomllib.load(file, parse_float=D)


# ---------------------------------------------------------------- waves

def recording(wave):
    with wavefile.open(str(HERE/'drums'/wave['file'])) as file:
        assert (file.getnchannels(), file.getsampwidth()) == (1, 2), 'mono, 16 bits'
        count = file.getnframes()
        samples = list(struct.unpack(f'<{count}h', file.readframes(count)))
    assert max(map(abs, samples)) <= PEAK
    # A drum that ends loops on its last sample, which has to be silence.
    start = wave.get('loop_from', count-1)
    assert 'loop_from' in wave or samples[-1] == 0
    return samples, start


KINDS = {'overtones': harmonic_wave, 'recording': recording, 'partials': partial_wave,
         'ensemble': lambda w: partial_wave(dict(w, partials=ensemble(w))),
         'two voices': two_voices}


def make_wave(item):
    name, wave = item
    try:
        samples, start = KINDS[wave.get('kind', 'overtones')](wave)
        if 'trim' in wave:              # the last fine adjustment, in dB
            gain = from_db(wave['trim'])
            samples = [nearest(D(v)*gain) for v in samples]
        assert max(map(abs, samples)) <= PEAK, 'too loud'
    except Exception as error:
        raise SystemExit(f'wave {name}: {type(error).__name__}: {error}')
    return name, (samples, start)


# ---------------------------------------------------------------- instruments

def read_zones(instrument):
    """[(lowest key, highest key, voices)], where a voice is [wave, root, tuning, loudness]."""
    zones = []
    for keys, side, *voice in instrument['zones']:
        low, _, high = keys.partition('-')
        low, high = int(low), int(high or low)
        if not zones or zones[-1][0] != low:
            assert low == (zones[-1][1]+1 if zones else LOWEST_KEY), (instrument['name'], keys)
            zones.append((low, high, []))
        # Voices are played in pairs, left before right.
        zones[-1][2].extend([voice]*2 if side == 'both' else [voice])
    assert zones[-1][1] == HIGHEST_KEY and len(zones) <= 16
    assert {len(voices) for _, _, voices in zones} in ({2}, {4}), instrument['name']
    return zones


def keymap(zones):
    """The zone number of every key, two keys to a byte."""
    table = bytearray(32)
    for number, (low, high, _) in enumerate(zones):
        for key in range(low, high+1):
            table[(key-LOWEST_KEY)//2] |= number << (key-LOWEST_KEY & 1)*4
    return bytes(table)


# ---------------------------------------------------------------- layout

def round_up(n):
    return (n+31)//32*32


def fill_gaps(gaps, waves):
    """Choose waves that fill the space between the tables: {name: address}.

    For each gap, largest first, find the set of waves with the largest total
    that fits. `reachable` has a bit set for every total that can be made.
    """
    addresses = {}
    for start, end in sorted(gaps, key=lambda g: g[1]-g[0], reverse=True):
        capacity = (end-start)//2
        reachable, history = 1, []
        for name, (samples, _) in waves.items():
            if name not in addresses and len(samples) <= capacity:
                history.append((name, len(samples), reachable))
                reachable |= reachable << len(samples) & (2 << capacity)-1
        total, chosen = reachable.bit_length()-1, []
        for name, size, before in reversed(history):
            if not before >> total & 1:
                chosen.append((name, size))
                total -= size
        for name, size in reversed(chosen):
            addresses[name] = start
            start += size*2
    return addresses


def main():
    instruments = [dict(i, zones=read_zones(i)) for i in recipe('instruments')['instrument']]
    recipes, tunings, curves = recipe('waves'), recipe('tuning'), recipe('loudness')
    assert [i['number'] for i in instruments] == list(range(INSTRUMENTS))
    voices = [v for i in instruments for _, _, zone in i['zones'] for v in zone]
    for column, table in ((0, recipes), (2, tunings), (3, curves)):
        used = {v[column] for v in voices}
        assert used == set(table), ('unknown or unused', sorted(used ^ set(table)))

    rom = bytearray(SIZE)

    def put(at, data):
        if at+len(data) > SIZE:
            raise SystemExit(f'the waves are {(at+len(data)-SIZE)//2} words too long')
        rom[at:at+len(data)] = data

    put(RAMPS_AT, b''.join(struct.pack('<HBB', a, b-1, c) for a, b, c in RAMPS))
    put(VOLUME_AT, struct.pack('<256H', *VOLUME))
    put(PITCH_AT, struct.pack('<1536H', *PITCH))

    # Where each table goes. A sample entry is a wave with a root key.
    entries = list(dict.fromkeys((v[0], v[1]) for v in voices))
    keymaps = list(dict.fromkeys(keymap(i['zones']) for i in instruments))
    voices_end = VOICES_AT+len(voices)*6
    tuning_at = max(TUNING_AT, round_up(voices_end))
    loudness_at = max(LOUDNESS_AT, round_up(tuning_at+len(tunings)*32))
    entries_at = round_up(loudness_at+len(curves)*64)
    samples_at = round_up(entries_at+len(entries)*10)
    tables = VOICES_AT, tuning_at, loudness_at, entries_at, 0
    put(0, struct.pack('<5H', *(at//32 for at in tables)))
    put(KEYMAPS_AT, b''.join(keymaps))
    put(tuning_at, b''.join(map(tuning, tunings.values())))
    put(loudness_at, b''.join(map(loudness, curves.values())))

    # Samples: 12 bits in the upper part of a word, with silence in the middle.
    with ProcessPoolExecutor() as workers:
        whole = [item for item in recipes.items() if item[1].get('kind') != 'part']
        waves = dict(workers.map(make_wave, whole, chunksize=4))
    gaps = [(10, RAMPS_AT), (INSTRUMENTS_AT+INSTRUMENTS*4, KEYMAPS_AT),
            (KEYMAPS_AT+len(keymaps)*32, VOICES_AT), (voices_end, tuning_at),
            (tuning_at+len(tunings)*32, loudness_at), (entries_at+len(entries)*10, samples_at)]
    addresses, free_at, places = fill_gaps(gaps, waves), samples_at, {}
    for name, (samples, start) in waves.items():
        if name not in addresses:
            addresses[name] = free_at
            free_at += len(samples)*2
        put(addresses[name], struct.pack(f'<{len(samples)}H', *((v+2048) << 4 for v in samples)))
        first = addresses[name]//2
        places[name] = first, first+len(samples)-1, first+start
    for name, wave in recipes.items():
        if wave.get('kind') == 'part':  # the same samples, entered later
            first, last, start = places[wave['of']]
            places[name] = first+wave['from'], last, start
    for number, (name, root) in enumerate(entries):
        put(entries_at+number*10,
            bytes([root-48])+b''.join(at.to_bytes(3, 'little') for at in places[name]))

    number_of = [{name: i for i, name in enumerate(table)} for table in (tunings, curves)]
    entry_of = {entry: i for i, entry in enumerate(entries)}
    at = VOICES_AT
    for instrument in instruments:
        zones = instrument['zones']
        four = len(zones[0][2]) == 4
        put(INSTRUMENTS_AT+instrument['number']*4,
            struct.pack('<HBB', (at-VOICES_AT)//2, keymaps.index(keymap(zones)), 16 if four else 0))
        for _, _, zone in zones:
            for wave, root, tune, curve in zone:
                put(at, struct.pack('<HHH', number_of[0][tune], number_of[1][curve],
                                    entry_of[wave, root]))
                at += 6

    (HERE/'build').mkdir(exist_ok=True)
    (HERE/'build/gloopy_soundbank.bin').write_bytes(rom)
    print(f'build/gloopy_soundbank.bin: {len(waves)} waves, {(SIZE-free_at)//2} words free')
    print(hashlib.sha256(rom).hexdigest())


if __name__ == '__main__':
    main()
