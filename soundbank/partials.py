"""Waves given as separate partials: guitars, struck tones and string ensembles.

A partial is a sine with a whole number of cycles in the loop, so the loop
repeats exactly. The opening is the same sum run backwards from the loop, each
partial with its own loudness curve. Nothing is clipped or bent.
"""
import math

import numpy as np

from exact import D, TURN, UNIT, cosine_rise, from_db, nearest, rms, sine
from synth import PEAK


def smooth(x):
    x = np.clip(x, 0., 1.)
    return x*x*(3-2*x)


def curve(times, gains, words):
    """Amplitude before the loop, smooth between points; "off" is silence."""
    amplitude = [0. if g == 'off' else 10**(float(g)/20) for g in gains]
    at = np.arange(-words, 0)
    out = np.full(words, amplitude[-1])
    out[at <= times[0]] = amplitude[0]
    for a, b, x, y in zip(times, times[1:], amplitude, amplitude[1:]):
        inside = (at > a) & (at <= b)
        out[inside] = x+(y-x)*smooth((at[inside]-a)/(b-a))
    return out


def partial_wave(wave):
    """Sum the rows [cycles in the loop, level, phase, curve].

    Levels are in sample steps and phases in 1/65536 turn at the loop's start.
    A curve lists gains in dB at `times`, which are words before the loop; the
    last one is the gain in the loop itself, and "off" there means that the
    partial sounds in the opening only. `rise` words fade the wave in;
    `slow_rise` = [cycles, words] does it more slowly below that many cycles.
    """
    n, words = wave['loop'], wave.get('opening', 0)
    times = [*wave.get('times', []), 0]
    cos = np.array([sine((i << 32)//n+TURN//4)/UNIT for i in range(n)])
    sin = np.array([sine((i << 32)//n)/UNIT for i in range(n)])
    total = np.zeros(words+n)
    below, slow = wave.get('slow_rise', [0, 0])
    for cycles, level, phase, *gains in wave['partials']:
        angle = 2*math.pi*phase/65536
        c, s = float(level)*math.cos(angle), float(level)*math.sin(angle)
        turn = np.arange(-words, n)*cycles % n
        values = c*cos[turn]-s*sin[turn]
        if words:
            rise = slow if cycles < below else wave['rise']
            fade_in = np.ones(words)
            fade_in[:rise] = smooth(np.arange(min(rise, words))/rise)
            values[:words] *= curve(times, *gains, words)*fade_in
        if gains:
            last = gains[0][-1]
            values[words:] *= 0. if last == 'off' else 10**(float(last)/20)
        total += values
    samples = [math.floor(v+.5) for v in total]
    assert max(map(abs, samples)) <= PEAK, 'the partials add up to too much'
    return samples, words


# ---------------------------------------------------------------- ensembles

def ensemble(wave):
    """The partials of a group of strings playing one note, for partial_wave.

    Every player is slightly out of tune with the others and drifts, so an
    overtone of a group is not one line but a cluster, and it swells and fades
    as the players go in and out of step. Each overtone has a row:
    [level in dB, movement, offset in cents, spread in cents]. Movement is how
    much its loudness varies (standard deviation over mean, up to about 0.54).
    `cycles` is the number of cycles of the note in the loop.

    The clusters are drawn at random. Of `draws` tries for each overtone the
    `keep` best go on, and the one to use is chosen so that the total loudness,
    averaged over `steady` words, stays level while the overtones move. Then
    phases are changed, never loudness, until the peaks are no more than `crest`
    dB above the average.
    """
    n, cycles, overtones = wave['loop'], wave['cycles'], wave['overtones']
    grid = 512                          # points in the loop at which loudness is compared
    rng = np.random.default_rng(wave['seed'])
    powers, draws = [], []
    for number, (level, movement, offset, spread) in enumerate(overtones, 1):
        level, movement, offset, spread = map(float, (level, movement, offset, spread))
        centre = number*cycles
        spread = max(spread, 1200*np.log2(1+1/centre)*.6)
        lines = np.arange(int(centre*2**((offset-2.6*spread)/1200)),
                          int(centre*2**((offset+2.6*spread)/1200))+2)
        lines = lines[lines < n//2]
        weight = np.exp(-.5*((1200*np.log2(lines/centre)-offset)/spread)**2)
        middle = int(np.argmin(abs(lines-centre*2**(offset/1200))))
        turn = np.exp(2j*np.pi*np.outer(lines-centre, np.arange(grid))/grid)
        # A steadier overtone has one leading line in its cluster.
        if movement > .45:
            lead = 0
        elif movement < .3:
            lead = np.sqrt(max(0, 1/(2*movement**2)-1))
        else:
            lead = (.52-movement)*6
        tries = []
        for _ in range(wave['draws']):
            line = rng.normal(size=len(lines))+1j*rng.normal(size=len(lines))
            line *= np.sqrt(weight/2)
            line /= np.sqrt((abs(line)**2).sum())
            line[middle] += lead*np.exp(2j*np.pi*rng.random())
            line /= np.sqrt((abs(line)**2).sum())
            loudness = abs(line@turn)
            moves = loudness.std()/loudness.mean()
            gaps = np.mean(loudness < .2*loudness.mean())
            tries.append((abs(moves-movement)*4+gaps*6, len(tries), line, loudness**2))
        tries.sort(key=lambda t: t[:2])
        gain = 10**(level/20)
        powers.append(np.stack([t[3]*gain*gain for t in tries[:wave['keep']]]))
        draws.append((lines, [t[2]*gain for t in tries[:wave['keep']]]))

    window = np.zeros(grid)
    held = round(grid*wave['steady']/n)
    window[:held] = 1/held
    window = np.fft.fft(window)
    powers = [np.fft.ifft(np.fft.fft(p, axis=-1)*window, axis=-1).real for p in powers]
    pick = [0]*len(powers)
    total = sum(p[0] for p in powers)
    for _ in range(4):
        for i, power in enumerate(powers):
            rest = total-power[pick[i]]
            sums = rest+power
            ratio = np.maximum(sums, 1e-9)/sums.mean(axis=-1, keepdims=True)
            uneven = np.max(abs(10*np.log10(ratio)), axis=-1)
            pick[i] = int(np.argmin(uneven+.002*np.arange(len(power))))
            total = rest+power[pick[i]]
    spectrum = np.zeros(n//2+1, complex)
    for (lines, tries), chosen in zip(draws, pick):
        spectrum[lines] += tries[chosen]

    spans = [slice(lines[0], lines[-1]+1) for lines, _ in draws]
    spectrum = lower_crest(spectrum, spans, n, 10**(float(wave['crest'])/20))
    scale = wave['peak']/abs(np.fft.irfft(spectrum, n)*n/2).max()
    return [[int(k), round(float(abs(spectrum[k])*scale), 2),
             int(round(np.angle(spectrum[k])/(2*np.pi)*65536)) % 65536]
            for k in np.nonzero(abs(spectrum)*scale > .3)[0]]


def lower_crest(spectrum, spans, n, limit):
    """Clip the wave, take over the phases that result, keep every cluster's loudness."""
    def cluster(values, span):
        alone = np.zeros(n, complex)
        alone[span] = values
        return np.fft.ifft(alone)*n
    loudness = [abs(cluster(spectrum[span], span)) for span in spans]
    for _ in range(120):
        values = np.fft.irfft(spectrum, n)*n/2
        level = values.std()
        if abs(values).max()/level <= limit:
            break
        clipped = np.fft.rfft(np.clip(values, -limit*level*.93, limit*level*.93))*2/n
        changed = np.zeros_like(spectrum)
        for span, wanted in zip(spans, loudness):
            alone = cluster(spectrum[span]+2.5*(clipped[span]-spectrum[span]), span)
            alone = wanted*alone/np.maximum(abs(alone), 1e-9)
            changed[span] += (np.fft.fft(alone)/n)[span]
        spectrum = changed
    return spectrum


# ---------------------------------------------------------------- two voices

def two_voices(wave):
    """Two slightly different notes in one loop, each with its own slow vibrato.

    `cycles`, `vibrato_cycles`, `vibrato_depth`, `phases` and `delays` have one
    value for each voice; depths and phases are in turns, delays in words. Each
    voice enters after its delay and takes `rise` words to do it.
    """
    n, words = wave['loop'], wave['opening']
    strengths = [nearest(from_db(db)*65536) for db in wave['levels']]
    turns = lambda name: [nearest(D(t)*TURN) for t in wave[name]]
    voices = list(zip(wave['cycles'], wave['vibrato_cycles'], turns('phases'),
                      turns('vibrato_depth'), wave['delays']))

    def voice(i, cycles, vibrato, phase, depth):
        base = (i*cycles << 32)//n+sine((i*vibrato << 32)//n+phase)*depth//UNIT
        return sum(a*sine((base+phase)*h) for h, a in enumerate(strengths, 1))//65536
    loop = [sum(voice(i, *v[:4]) for v in voices) for i in range(n)]
    opening = [sum(voice(i-words, *v[:4])*cosine_rise(i-v[4], wave['rise'])//UNIT for v in voices)
               for i in range(words)]
    scale = nearest(D(2048)*from_db(wave['level']))
    level = rms(loop)
    return [nearest(D(v)*scale/level) for v in opening+loop], words
