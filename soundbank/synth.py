"""Waves made from overtones: one cycle that repeats, and an opening before it.

The cycle holds whole-numbered overtones of the note, so it repeats exactly.
The openings run the same overtones backwards from the place where the cycle
starts; that is why there is no step and no beat at the join.
"""
import math

from exact import (D, RATE, TURN, UNIT, cosine_rise, from_db, nearest, power,
                   random_step, rms, rms_around_mean, sine, smoothstep)

SILENT = -60                # dB; an overtone at this level or below is left out
PEAK = 2040                 # the largest sample a wave may hold (12 bits, signed)
KNEE = 1700                 # openings above this are bent towards PEAK


# ---------------------------------------------------------------- the cycle

def band_of(hz):
    """Number of the third-octave band that holds a frequency; 0 is around 1 kHz."""
    return next(j for j in range(-39, 30) if band_edge(j) <= hz < band_edge(j+1))


def band_edge(j):
    return D(1000)*power(2, D(2*j-1)/6)


def bands(table):
    """Recipes name a band by its usual centre: 400, 500, 630, 800, 1000 ..."""
    return {nearest(3*math.log2(float(hz)/1000)): db for hz, db in table.items()}


def overtones(wave):
    """Strengths of all overtones, {number: amplitude}, and the random state.

    `levels` gives the first ones one by one, usually 32. `fill` gives the total
    level of a third-octave band above number 32, shared out at random.
    """
    period, rate, state = wave['period'], D(wave.get('rate', RATE)), wave['seed']
    # A component at half the sampling rate has only one value per half cycle, so
    # it is stored at half its amplitude.
    top = lambda h: 2*h == period
    strengths = {h: nearest(from_db(db)*65536/(2 if top(h) else 1))
                 for h, db in enumerate(wave['levels'], 1) if db > SILENT}
    members = {}
    for h in range(33, period//2+1):
        members.setdefault(band_of(rate/period*h), []).append(h)
    for band, db in bands(wave.get('fill', {})).items():
        shares = {}
        for h in members[band]:
            state = random_step(state)
            shares[h] = D(1)+D(state % 65536)/32768
        total = sum(shares.values())
        for h, share in shares.items():
            energy = power(10, D(db)/10)*share/total
            strengths[h] = nearest((energy*2).sqrt()*32768 if top(h) else energy.sqrt()*65536)
    return strengths, state


def carriers(wave, strengths):
    """The overtones as oscillators: [(number, amplitude, phase at the cycle's start)].

    Phases are random. `align` pulls them towards a common crest, `start` turns
    the cycle so that it begins at another place, `phases` sets some outright.
    All of them are in turns.
    """
    state, align = wave['seed'], D(wave.get('align', 0))
    start = nearest(D(wave.get('start', 0))*TURN)
    fixed = dict(wave.get('phases', []))
    result = []
    for h, amplitude in sorted(strengths.items()):
        state = random_step(state)
        if 2*h == wave['period']:
            phase = TURN//4
        else:
            phase = nearest(state*(1-align)+TURN//4*align)+start*h
        if h in fixed:
            phase = nearest(D(fixed[h])*TURN)
        result.append((h, amplitude, phase))
    return result


def make_cycle(parts, period):
    cycle = [sum(a*sine((i*h << 32)//period+phase) for h, a, phase in parts)//65536
             for i in range(period)]
    return normalized(cycle)


def normalized(cycle):
    level = rms(cycle)
    return [v*UNIT//level for v in cycle]


# ---------------------------------------------------------------- openings
#
# Each returns the samples before the cycle, on the same scale (rms 1.0 = UNIT).
# `length` is their number, and `seconds` turns a time into a number of words.

class Note:
    """What every opening needs to know about its wave."""

    def __init__(self, wave, cycle, parts, state):
        self.opening = wave['opening']
        self.rate = D(wave.get('rate', RATE))
        self.length = self.words(self.opening['ms'])
        self.cycle, self.parts, self.period, self.state = cycle, parts, len(cycle), state

    def words(self, ms):
        return nearest(D(ms)*self.rate/1000)

    def before(self, i):
        """The cycle run backwards: its value at word i of the opening."""
        return self.cycle[(i-self.length) % self.period]

    def shifted_parts(self):
        """The oscillators with their phases at the first word of the opening."""
        return [(h, a, p-(self.length*h << 32)//self.period) for h, a, p in self.parts]


def fade(note):
    """The cycle, with one more sine that fades out.

    `partial` is the overtone that is added; `hz` adds a sine of any pitch
    instead. `db` is the level of the first 20 ms against that of the cycle.
    """
    o, length = note.opening, note.length
    if 'partial' in o:
        h, _, phase = next(p for p in note.parts if p[0] == o['partial'])
        extra = [sine(((i-length)*h << 32)//note.period+phase) for i in range(length)]
    else:
        extra = [sine(nearest(D(i)*o['hz']/note.rate*TURN)+note.state) for i in range(length)]
    out = []
    for i in range(length):
        weight = (length-i)*UNIT//length
        out.append((note.before(i)+extra[i]*weight//(2*UNIT))*min(i+1, 8)//8)
    first = min(length, max(1, note.words(20)))
    scale = nearest(from_db(o['db'])*UNIT*UNIT/rms(out[:first]))
    for i in range(length):
        weight = UNIT if i < first else (length-i)*UNIT//max(1, length-first)
        out[i] = (out[i]*scale//UNIT*weight+note.before(i)*(UNIT-weight))//UNIT
    return out


def strike(note):
    """The cycle, with a short burst of overtones and noise on top.

    `strength` and `noise` are the sizes of the two, `rise` and `decay` their
    times in ms. `slope` makes higher overtones stronger (as the power of their
    number), `highest` keeps only that many of the top ones. `swell` lifts the
    cycle itself during the burst. With `dull`, the cycle starts out with its
    overtones above about that many Hz removed. With `db`, the first 20 ms are
    brought to that level against the cycle.
    """
    o, length, period, state = note.opening, note.length, note.period, note.state
    rise, decay = max(1, note.words(o['rise'])), max(1, note.words(o['decay']))
    strength, noise, swell = (nearest(D(o.get(k, 0))*UNIT) for k in ('strength', 'noise', 'swell'))
    phases = {h: p for h, _, p in note.parts}
    burst_parts = []
    for h in range(1, period//2+1):
        if D(h)/period > D('.46'):
            break
        state = random_step(state)
        phase = phases.get(h, state)-(length*h << 32)//period
        burst_parts.append((h, nearest(power(h, o.get('slope', 0))*65536), phase))
    burst = make_cycle(burst_parts[-o.get('highest', period):], period)
    span = min(period, max(8, length//5))
    dull = dulled(note, D(o['dull'])) if 'dull' in o else note.cycle
    out, last = [], 0
    for i in range(length):
        full = max(0, min(UNIT, (i-length+span)*UNIT//max(1, span-1)))
        value = (dull[(i-length) % period]*(UNIT-full)+note.before(i)*full)//UNIT
        fall = max(0, decay-i)*UNIT//decay
        fall = fall**3//UNIT**2
        value = value*(UNIT+swell*fall//UNIT)//UNIT
        value += burst[i % period]*strength//UNIT*fall//UNIT
        if noise and fall:
            # Differences of random numbers: a hiss with no rumble in it.
            state = random_step(state)
            value += ((state >> 11)-UNIT-last)*noise//UNIT*fall//UNIT
            last = (state >> 11)-UNIT
        out.append(value*smoothstep((i+1)*UNIT//rise)//UNIT)
    return to_level(out, o['db'], note, span) if 'db' in o else out


def dulled(note, hz):
    """The cycle after three moving averages over half a period of a frequency."""
    width = 2*max(1, nearest(note.rate/hz/2))+1

    def left(h):
        x = math.pi*h/note.period
        return abs(math.sin(width*x)/(width*math.sin(x)))**3
    return make_cycle([(h, nearest(a*D(left(h))*256), p) for h, a, p in note.parts], note.period)


def to_level(out, db, note, span):
    """Scale the first 20 ms to a level, fading back to no change at the join."""
    length = note.length
    first = min(length, max(1, note.words(20)))
    end = min(first, length-span)
    weights = [UNIT if i < end else (length-1-i)*UNIT//max(1, length-1-end) for i in range(length)]
    wanted = first*nearest(from_db(db)*UNIT)**2

    def scaled(scale):
        return [v*((UNIT-w)*UNIT+w*scale)//UNIT**2 for v, w in zip(out, weights)]
    low, high = 0, 64*UNIT
    while high-low > 1:
        middle = (low+high)//2
        if sum(v*v for v in scaled(middle)[:first]) < wanted:
            low = middle
        else:
            high = middle
    return scaled(high)


def pluck(note):
    """A bright mix of the note's overtones that gives way to the cycle.

    `levels` is the mix, `strength` its size and `until` its end in ms. `body`
    makes the cycle itself louder at first.
    """
    o, length, period = note.opening, note.length, note.period
    end = min(length, note.words(o['until']))
    phases = {h: p for h, _, p in note.parts}
    parts = [(h, nearest(from_db(db)*UNIT), phases.get(h, TURN//4))
             for h, db in enumerate(o['levels'], 1) if db > SILENT]
    bright = normalized([sum(a*sine(((i-length)*h << 32)//period+p) for h, a, p in parts)//UNIT
                         for i in range(period)])
    strength, body = nearest(D(o['strength'])*UNIT), nearest(D(o.get('body', 1))*UNIT)
    out = []
    for i in range(length):
        weight = max(0, end-i)**3*UNIT//max(1, end**3)
        lift = (UNIT-cosine_rise(i, max(1, length-1)))*cosine_rise(i-end, max(1, end//5))//UNIT
        base = note.before(i)*(UNIT+(body-UNIT)*lift//UNIT)//UNIT
        out.append((base*(UNIT-weight)+bright[i % period]*weight*strength//UNIT)//UNIT)
    return out


def colours(note):
    """An opening in steps, each with its own level and tone colour.

    A step is a row: its start in ms, its level in dB against the cycle, and its
    colour. That is a level for each of the third-octave `bands`, or without
    `bands` a centre of gravity in Hz: the cycle's overtones are tilted until
    they balance there. Only overtones sound, but with `breath` the bands above
    4 kHz are made of many close carriers, except in the steps listed in `clear`
    (counted from 1).
    """
    o = note.opening
    clear = o.get('clear', [])
    steps = [{'at': at, 'db': db, 'clear': number in clear, 'bands':
              bands(dict(zip(o['bands'], colour))) if 'bands' in o else tilted(note, D(colour[0]))}
             for number, (at, db, *colour) in enumerate(o['steps'], 1)]
    if 'bands' not in o:
        return in_steps(note, steps, blend=D('.35'))
    out = in_steps(note, steps, breath=o.get('breath', False))
    return steady_partials(note, out, steps, o['steady']) if 'steady' in o else out


def tilted(note, centre):
    """Band levels of the cycle after a tilt that puts its centre at a frequency."""
    hz = {h: note.rate*h/note.period for h, _, _ in note.parts}
    low, high = D(-12), D(12)
    for _ in range(48):
        tilt = (low+high)/2
        powers = {h: D(a)**2*power(hz[h]/centre, tilt) for h, a, _ in note.parts}
        total = sum(powers.values())
        if sum(hz[h]*p for h, p in powers.items())/total < centre:
            low = tilt
        else:
            high = tilt
    result = {}
    for h, p in powers.items():
        band = band_of(hz[h])
        result[band] = result.get(band, D(0))+p
    return {band: 10*(p/total).log10() for band, p in result.items()}


def step_carriers(note, steps, breath):
    """Oscillators for each band, and one overtone per band for clear steps."""
    increment = lambda hz: nearest(hz/note.rate*TURN)
    parts = note.shifted_parts()
    if not breath:
        groups = {}
        for h, a, phase in parts:
            hz = note.rate*h/note.period
            groups.setdefault(band_of(hz), []).append((increment(hz), a, phase))
        return groups, groups
    phases = {h: p for h, _, p in parts}
    state, spare = note.state, {}
    many, single = {}, {}
    all_clear = all(s['clear'] for s in steps)
    for band in sorted({b for s in steps for b in s['bands']}):
        low, high = band_edge(band), min(band_edge(band+1), note.rate/2-1)
        if high <= low:
            continue
        fundamental = note.rate/note.period
        h = max(1, nearest((low*high).sqrt()/fundamental))
        count = 1 if all_clear else max(1, min(18, nearest((high-low)*D(note.opening['ms'])/1000)))
        many[band] = []
        for k in range(count):
            state = random_step(state)
            hz = low+(high-low)*(D(k)+D(state)/TURN)/count
            state = phase = random_step(state)
            if all_clear or high <= 4000:
                hz = fundamental*h
                phase = phases.get(h, spare.setdefault(h, state))
            many[band].append((increment(hz), UNIT, phase))
        phase = phases.get(h, spare.setdefault(h, state))
        single[band] = [(increment(fundamental*h), UNIT, phase)]
    return many, single


def in_steps(note, steps, breath=False, blend=None):
    """Play the carriers with band levels that change from step to step.

    `blend` is the share of a step that crosses over into the next one; without
    it the crossover is an eighth of a millisecond.
    """
    length, rate = note.length, note.rate
    edges = [nearest(D(s['at'])/D(note.opening['ms'])*length) for s in steps]+[length]
    many, single = step_carriers(note, steps, breath)
    segments = []
    for index, s in enumerate(steps):
        a, b = edges[index:index+2]
        overlap = min(nearest(rate/8000), (b-a)//12)
        if blend:
            overlap = min(nearest((b-a)*blend), a if index else b-a,
                          length-b if index+1 < len(steps) else b-a)
        first, last = max(0, a-overlap), min(length, b+overlap)
        energy = {}
        for band, items in (single if s['clear'] else many).items():
            db = s['bands'].get(band, SILENT)
            if db <= SILENT:
                continue
            scale = (power(10, D(db)/10)/sum(D(x)*x for _, x, _ in items)).sqrt()
            for step, amplitude, phase in items:
                key = step, phase
                energy[key] = energy.get(key, 0)+nearest(amplitude*scale*UNIT)**2
        playing = [(step, math.isqrt(e), phase) for (step, phase), e in energy.items()]
        values = [sum(x*sine(i*step+phase) for step, x, phase in playing)//UNIT
                  for i in range(first, last)]
        inside = values[a-first:b-first]
        gain = nearest(from_db(s['db'])*UNIT*UNIT/rms_around_mean(inside))
        centre = 0 if blend else sum(inside)//len(inside)
        segments.append((a, b, first, last, [(v-centre)*gain//UNIT for v in values]))
    out = []
    for i in range(length):
        total = weight = 0
        for a, b, first, last, values in segments:
            if not first <= i < last:
                continue
            share = UNIT
            if first < a and i < a+(a-first):
                share = smoothstep((i-first)*UNIT//(2*(a-first)))
            if b < last and i > b-(last-b):
                share = min(share, smoothstep((last-i)*UNIT//(2*(last-b))))
            total += values[i-first]*share
            weight += share
        out.append(total//max(1, weight))
    level_steps(out, steps, edges, rate, blend)
    # Into the cycle over at least one period, or a quarter of the last step.
    fade_words = max(min(nearest(rate/8000), length//8), min(note.period, (length-edges[-2])//4))
    for i in range(length-fade_words, length):
        mix = smoothstep((i-length+fade_words)*UNIT//max(1, fade_words-1))
        out[i] = (out[i]*(UNIT-mix)+note.before(i)*mix)//UNIT
    for i in range(min(8, length)):
        out[i] = out[i]*(i+1)//8
    return out


def level_steps(out, steps, edges, rate, blend):
    """Bring every step to its level, now that the crossovers are in. Twice, because
    smoothing the gains between steps moves the levels a little."""
    for _ in range(2):
        gains = [nearest(from_db(s['db'])*UNIT*UNIT/rms_around_mean(out[a:b]))
                 for s, a, b in zip(steps, edges, edges[1:])]
        for index, gain in enumerate(gains):
            a, b = edges[index:index+2]
            span = max(1, nearest((b-a)*blend)) if blend else min(nearest(rate/4000), (b-a)//8)
            for i in range(a, b):
                now = gain
                if index and i-a < span:
                    mix = smoothstep((i-a+span)*UNIT//(2*span))
                    now = (gains[index-1]*(UNIT-mix)+gain*mix)//UNIT
                elif index+1 < len(steps) and b-i < span:
                    mix = smoothstep((i-b+span)*UNIT//(2*span))
                    now = (gain*(UNIT-mix)+gains[index+1]*mix)//UNIT
                out[i] = out[i]*now//UNIT


def steady_partials(note, out, steps, highest):
    """Hold the strong low overtones steady through an opening made of steps.

    A band can hold a carrier that is near an overtone but not on it; the two
    beat, and the note dips before the join. For each overtone up to `highest`
    (those within 20 dB of the strongest), its level in every step is kept but
    its phase is made the cycle's. Everything between the overtones stays.
    """
    period, length, span = note.period, note.length, 3*note.period

    def basis(h, i):
        k = (i-length)*h % period
        return sine((k << 32)//period+TURN//4), sine((k << 32)//period)

    def in_cycle(h):
        c = s = 0
        for i in range(period):
            x, y = basis(h, i+length)
            c += note.cycle[i]*x
            s += note.cycle[i]*y
        return 2*c/(period*UNIT), 2*s/(period*UNIT)
    size = lambda v: math.sqrt(v[0]*v[0]+v[1]*v[1])
    found = {h: in_cycle(h) for h in range(1, (period+1)//2)}
    floor = max(size(v) for v in found.values())*.1
    edges = [nearest(D(s['at'])/D(note.opening['ms'])*length) for s in steps]+[length]
    knots = [(a+b)//2 for a, b in zip(edges, edges[1:])]+[length]
    out = list(out)
    for h in [h for h, v in found.items() if size(v) >= floor and h <= highest]:
        level = size(found[h])
        xs, ys = zip(*(basis(h, i) for i in range(length+period)))

        def follow(values):
            """The overtone's two components at every word, averaged over `span`."""
            sum_x, sum_y = [0], [0]
            for v, x, y in zip(values+note.cycle, xs, ys):
                sum_x.append(sum_x[-1]+v*x)
                sum_y.append(sum_y[-1]+v*y)
            result = []
            for i in range(length):
                a = max(0, min(i-span//2, length+period-span))
                result.append((2*(sum_x[a+span]-sum_x[a])/(span*UNIT),
                               2*(sum_y[a+span]-sum_y[a])/(span*UNIT)))
            return result
        now = follow(out)
        levels = [math.sqrt(sum(c*c+s*s for c, s in now[a:b])/(b-a))
                  for a, b in zip(edges, edges[1:])]+[level]
        # No step may be weaker than both of its neighbourhoods.
        levels = [min(max(levels[:j+1]), max(levels[j:])) for j in range(len(levels))]
        wanted = []
        for i in range(length):
            j = next((j for j, k in enumerate(knots) if i < k), len(knots)-1)
            want = levels[0]
            if j:
                x = (i-knots[j-1])/(knots[j]-knots[j-1])
                x = x*x*(3-2*x)
                want = levels[j-1]*(1-x)+levels[j]*x
            wanted.append((want*found[h][0]/level, want*found[h][1]/level))
        for _ in range(3):              # the average leaves a small rest each time
            for i, ((want_x, want_y), (x, y)) in enumerate(zip(wanted, now)):
                change = ((want_x-x)*xs[i]+(want_y-y)*ys[i])/UNIT
                out[i] += math.floor(change*min(i+1, 8)/8+.5)
            now = follow(out)
    return out


def shaped(note):
    """The cycle with its overtones reshaped one by one, plus strikes of overtones.

    A row of `body` is an overtone and its gains, spread evenly over the opening
    and ending at 1. A strike adds a decaying carrier for each overtone; its rows give the
    [overtone, level in dB, delay in ms, end in ms], and overtones between two
    rows lie between them. `power` shapes the decay, `swell` fades the strike in,
    and `comb` is an extra level for overtones that divide by 4, by 2, or neither.
    `rise` fades in the whole opening, shaped by `rise_power`.
    """
    o, length, period = note.opening, note.length, note.period
    words = lambda ms: float(ms)*float(note.rate)/1000
    cos = [sine((k << 32)//period+TURN//4) for k in range(period)]
    sin = [sine((k << 32)//period) for k in range(period)]
    ease = lambda x: (lambda y: y*y*(3-2*y))(max(0., min(1., x)))
    out = [float(note.before(i)) for i in range(length)]
    for h, *gains in o['body']:
        c = 2*sum(v*cos[k*h % period] for k, v in enumerate(note.cycle))/(period*UNIT)
        s = 2*sum(v*sin[k*h % period] for k, v in enumerate(note.cycle))/(period*UNIT)
        gains = list(map(float, gains))+[1.]
        for i in range(length):
            at = i*(len(gains)-1)/length
            j = int(at)
            gain = gains[j]+(gains[j+1]-gains[j])*ease(at-j)-1
            k = (i-length)*h % period
            out[i] += gain*(c*cos[k]+s*sin[k])/UNIT
    for hit in o['strikes']:
        rows = hit['rows']

        def read(column, h):
            """A column's value for an overtone, straight against log frequency."""
            if h <= rows[0][0]:
                return float(rows[0][column])
            for a, b in zip(rows, rows[1:]):
                if h <= b[0]:
                    x = math.log(h/a[0])/math.log(b[0]/a[0])
                    return float(a[column])+(float(b[column])-float(a[column]))*x
        turn = 0.
        comb = list(map(float, hit.get('comb', (0, 0, 0))))
        for h in range(rows[0][0], min(rows[-1][0], (period-1)//2)+1):
            level = read(1, h)+comb[0 if h % 4 == 0 else 1 if h % 2 == 0 else 2]
            amplitude = 10**(level/20)*UNIT
            end = min(length, words(read(3, h)))
            # Phases that add up to the delay: neighbours are in step at that time.
            turn -= words(read(2, h))/period*(h if h == rows[0][0] else 1)
            phase = math.floor((turn % 1)*TURN)
            attack = max(1., words(hit.get('swell', 0)))
            for i in range(min(length, math.ceil(end))):
                gain = (1-i/end)**float(hit['power'])*ease(i/attack)
                out[i] += amplitude*gain*sine(((i*h % period) << 32)//period+phase+TURN//4)/UNIT
    rise = max(1., words(o['rise']))
    for i in range(min(length, math.ceil(rise))):
        out[i] *= ((1-math.cos(math.pi*i/rise))/2)**float(o.get('rise_power', 1))
    return [math.floor(v+.5) for v in out]


OPENINGS = dict(fade=fade, strike=strike, pluck=pluck, colours=colours, shaped=shaped)


# ---------------------------------------------------------------- whole waves

def bend(v):
    """A smooth limit for the loudest moments of an opening."""
    over = max(0, abs(v)-KNEE)
    room = PEAK-KNEE
    return v if not over else (1 if v > 0 else -1)*(KNEE+room*over//(room+over))


def harmonic_wave(wave):
    """Samples of a wave made of overtones, and the word its cycle starts at."""
    strengths, state = overtones(wave)
    parts = carriers(wave, strengths)
    cycle = make_cycle(parts, wave['period'])
    values, kind = cycle, None
    if 'opening' in wave:
        kind = wave['opening']['kind']
        values = OPENINGS[kind](Note(wave, cycle, parts, state))+cycle
    start = len(values)-len(cycle)
    amplitude = nearest(D(2048)*from_db(wave['level']))
    samples = [nearest(D(v)*amplitude/UNIT) for v in values]
    if kind == 'pluck':
        samples[:start] = map(bend, samples[:start])
    # Too loud to store: turn the whole wave down. `peak` turns it down less, or
    # not at all, and bends what is still too loud in the opening instead.
    peak = wave.get('peak', max(map(abs, samples)))
    if peak > PEAK:
        samples = [v*PEAK//peak for v in samples]
    if max(map(abs, samples[:start]), default=0) > PEAK and kind != 'shaped':
        samples[:start] = map(bend, samples[:start])
    if 1 not in strengths:
        # Without its first overtone the cycle would really repeat sooner. One
        # step in one sample keeps the period.
        samples[start] += 1 if samples[start] < PEAK-1 else -1
    if 'soft_start' in wave:
        rise = nearest(D(wave['soft_start'])*D(wave.get('rate', RATE))/1000)
        samples = [v*cosine_rise(i, rise)//UNIT if i < rise else v for i, v in enumerate(samples)]
    return samples, start
