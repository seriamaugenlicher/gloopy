"""Loudness and tuning curves, in the form the chip's sequencer reads."""
import struct

from exact import D, RATE, nearest, power


# ---------------------------------------------------------------- the chip's tables

PITCH = [nearest(2048*power(2, D(i)/384)) for i in range(1536)]
VOLUME = [0]+[nearest(32767*power(10, D(i-255)/80)) for i in range(1, 256)]


def ramp_table():
    """256 ramp speeds: (step, samples per step, pitch bend scale)."""
    middle = [(104, 2, 5), (108, 1, 2), (113, 3, 5), (118, 3, 4), (124, 1, 1),
              (129, 4, 3), (134, 5, 3), (138, 2, 1), (143, 5, 2), (148, 3, 1)]
    table = [(0, 1, 64)]
    for i in range(1, 256):
        if i < 100:
            step, samples = 1, nearest(256*power(10, -D(i-1)/50))
        elif i < 149:
            step, samples = next(row[1:] for row in middle if i <= row[0])
        elif i < 255:
            step, samples = nearest(power(10, D(i-1)/50)/256), 1
        else:
            step, samples = 32767, 1
        table.append((step, samples, 128+(i-127)//2))
    return table


RAMPS = ramp_table()


# ---------------------------------------------------------------- loudness
#
# A curve is 32 steps of two bytes: a ramp speed, with bit 7 set to go down, and
# a volume. The first 16 are played while the key is held. Letting go at step n
# continues at step 16+n.

INSTANT, DOWN = 127, 128        # the fastest ramp takes 0.8 ms from silence to full
HOLD = DOWN                     # going down at speed 0 stays where it is
NOW = INSTANT | DOWN            # going down to a higher level jumps there in one sample
TICK = D(384000)/RATE           # waits are counted in these; ms


def volume(db):
    """Volume number for a level in dB; 0 is the loudest, in steps of a quarter."""
    return 0 if db == 'off' else 255+nearest(D(db)*4)


def speed(rate):
    """Steps and samples of one of the 128 ramp speeds."""
    if rate == INSTANT:
        return 511, 1
    step, samples, _ = RAMPS[rate*2+2]
    return min(step, 511), samples


def ramp_ms(start, end, rate):
    step, samples = speed(rate)
    return D(-(-abs(end-start)//step)*samples)*1000/RATE


def ramp_for(start, end, ms):
    """The ramp that comes closest to a duration."""
    down = end < start
    if ms == 0:
        return INSTANT
    rate = min(range(1 if down else 0, 128), key=lambda r: abs(ramp_ms(start, end, r)-D(ms)))
    return rate | (DOWN if down else 0)


def fall_for(ms):
    """The ramp that goes from full volume to nothing in a duration."""
    if ms == 0:
        return INSTANT

    def distance(rate):
        step, samples = speed(rate)
        return abs(D(VOLUME[255]*samples)*1000/(step*RATE)/D(ms)-1)
    return min(range(1, 128), key=distance)


def loudness(curve):
    """Compile a curve of the recipes.

    `held` lists the stages. [level, ms] is a ramp to a level, and ms can be
    "now"; ["wait", ms] is a delay before the sound; ["hold"] stays for as long
    as the key is down; ["repeat"] starts again at the first stage.

    `released` has an entry for every stage, and more after them if needed. A
    release starts at the entry of the stage it interrupts and runs on through
    those after it. [level, ms] is again a ramp, but ms is the time from full
    volume to silence, because the level at that moment is not known; ["hold"]
    stays. An entry can end in "up" or "down": the ramp then jumps to its level at
    once if that lies the other way. Without it, the direction is the one from
    the level of the stage, or the direction of the stage if they are equal.

    With `ignore_release` letting go changes nothing. With `one_shot` the sound
    stays at the level of its only stage until the recording ends.
    """
    steps = [(HOLD, 0)]*32
    level, levels = 0, []
    for i, (kind, *ms) in enumerate(curve['held']):
        if kind == 'wait':
            steps[i] = nearest(D(ms[0])/TICK)//2-1, 0
        elif kind == 'repeat':
            steps[i] = 0, 0
        elif kind == 'hold':
            steps[i] = HOLD, level
        else:
            before, level = level, volume(kind)
            ramp = NOW if ms[0] == 'now' else ramp_for(VOLUME[before], VOLUME[level], ms[0])
            steps[i] = ramp, level
        levels.append(0 if kind in ('wait', 'repeat') else level)
    for i, (kind, *ms) in enumerate(curve.get('released', [])):
        before = levels[i] if i < len(levels) else steps[15+i][1]
        rising = i < len(levels) and not steps[i][0] & DOWN
        if kind == 'hold':
            steps[16+i] = HOLD, before
            continue
        level = volume(kind)
        up = level > before or level == before > 0 and rising
        if len(ms) > 1:
            up = ms[1] == 'up'
        steps[16+i] = fall_for(ms[0]) | (0 if up else DOWN), level
    if curve.get('one_shot'):
        steps[1:16] = [(HOLD, levels[0])]*15
    if curve.get('one_shot') or curve.get('ignore_release'):
        steps[16:] = steps[:16]
    return bytes(value for step in steps for value in step)


# ---------------------------------------------------------------- tuning

CENTS, PITCH_TICK = D('3.125'), D('8.192')      # units of the chip; the second in ms


def tuning(curve):
    """Eight pairs: a starting offset with a delay, then up to six moves.

    `cents` is the offset and `wait` the delay in ms. `moves` lists [cents, ms]:
    go to that offset in that time. `repeat` is the move to go back to at the
    end, counted from 1; without it the last offset stays.
    """
    sign = lambda n: 4096 if n < 0 else 0
    offset = nearest(D(curve['cents'])/CENTS)
    pairs = [(abs(offset) | sign(offset), nearest(D(curve.get('wait', 0))/PITCH_TICK))]
    for cents, ms in curve.get('moves', []):
        end = nearest(D(cents)/CENTS)
        ticks = nearest(D(ms)/PITCH_TICK)
        distance = end-offset
        # The slope is in sixteenths of a unit for each tick, rounded up.
        pairs.append((-(-abs(distance)*16//ticks) | sign(distance), abs(distance)))
        offset = end
    pairs.append((8192 | curve['repeat'] if 'repeat' in curve else 0, 0))
    pairs += [(0, 0)]*(8-len(pairs))
    return b''.join(struct.pack('<HH', *pair) for pair in pairs)
