"""Exact arithmetic shared by the builder, so that every machine makes the same bytes.

Levels and times are decimals, samples are whole numbers, and the oscillators
read one sine table that is worked out here rather than by the C library.
UNIT is 1.0 in fixed point. Phases are whole numbers: a full turn is 2^32.
"""
from decimal import ROUND_HALF_UP, Decimal, localcontext
from math import isqrt

D = Decimal
RATE = 84864                # samples a second that the chip plays
UNIT = 1 << 20
TURN = 1 << 32


def nearest(x):
    return int(D(x).to_integral_value(rounding=ROUND_HALF_UP))


def power(base, exponent):
    with localcontext() as context:
        context.prec = 50
        return D(base)**D(exponent)


def from_db(db):
    """The amplitude ratio for a level in decibels."""
    return power(10, D(db)/20)


def sine_table():
    """A quarter of a sine wave in 4096 steps, from the power series."""
    table = []
    with localcontext() as context:
        context.prec = 50
        pi = D('3.1415926535897932384626433832795028841971693993751')
        for i in range(4097):
            x = pi*i/8192
            term = total = x
            for k in range(1, 22):
                term *= -x*x/((2*k)*(2*k+1))
                total += term
            table.append(nearest(total*UNIT))
    return table


SINES = sine_table()


def sine(phase):
    quadrant, phase = divmod(phase & (TURN-1), TURN//4)
    if quadrant & 1:
        phase = TURN//4-phase
    i, rest = divmod(phase, 1 << 18)
    value = SINES[i]
    if i < 4096:
        value += (SINES[i+1]-value)*rest//(1 << 18)
    return -value if quadrant >= 2 else value


def random_step(state):
    """The next state of a small random generator: 32 bits, also used as a phase."""
    return (1664525*state+1013904223) & (TURN-1)


def smoothstep(x):
    """An S-shaped rise from 0 to UNIT."""
    x = max(0, min(UNIT, x))
    return x*x*(3*UNIT-2*x)//(UNIT*UNIT)


def cosine_rise(i, count):
    """A half-cosine rise from 0 at i = 0 to UNIT at i = count."""
    if i >= count:
        return UNIT
    if i <= 0:
        return 0
    return (UNIT-sine(TURN//4+(i << 31)//count))//2


def rms(values):
    """Effective level, never 0."""
    return max(1, isqrt(sum(v*v for v in values)//len(values)))


def rms_around_mean(values):
    mean = sum(values)//len(values)
    return rms([v-mean for v in values])
