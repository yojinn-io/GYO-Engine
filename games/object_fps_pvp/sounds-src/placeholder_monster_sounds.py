"""Makes a monster's six placeholder clips (assets/object_fps_pvp/audio/monster_*.wav): its breath, its growl, its scream,
its panting, its sniffing and its step. Synthesized here, the same bytes every run (a fixed seed), 48 kHz stereo 16-bit
as the game's other clips. Real recordings replace them file for file. What they are for is to be told apart with the
eyes closed: low and slow (calm), low and rough (wary), high and long (it is after you), fast (still is), short and
broken (it looks for you).

    python3 games/object_fps_pvp/sounds-src/placeholder_monster_sounds.py
"""
import math
import random

from wav16 import RATE, write


def silence(seconds):
    return [0.0] * int(seconds * RATE)


def air(rng, seconds, low, high, swell):
    # Air through a throat: noise in a band whose middle goes from low to high, swelling to its loudest at swell (0 to 1).
    out = []
    first = fast = slow = 0.0
    count = int(seconds * RATE)
    for i in range(count):
        u = i / count
        cutoff = low + (high - low) * u
        # Twice, or too much of a hiss is left over the band.
        a = 1.0 - math.exp(-2 * math.pi * cutoff / RATE)
        first += a * (rng.uniform(-1, 1) - first)
        fast += a * (first - fast)
        slow += (1.0 - math.exp(-2 * math.pi * cutoff * 0.3 / RATE)) * (fast - slow)
        envelope = math.sin(0.5 * math.pi * (u / swell if u < swell else (1.0 - u) / (1.0 - swell)))
        out.append((fast - slow) * envelope)
    return out


def voice(rng, seconds, pitch, rough, envelope):
    # A throat's tone: a saw at pitch(u) with a second one a little off, its loudness beaten rough times a second.
    out = []
    phase = other = 0.0
    smooth = 0.0
    count = int(seconds * RATE)
    for i in range(count):
        u = i / count
        frequency = pitch(u)
        phase += frequency / RATE
        other += frequency * 1.013 / RATE
        tone = (phase % 1.0) + (other % 1.0) - 1.0
        beat = 0.65 + 0.35 * math.sin(2 * math.pi * rough * i / RATE)
        # The edges of the saw taken off, less the higher it is.
        smooth += (1.0 - math.exp(-2 * math.pi * frequency * 6.0 / RATE)) * (tone + 0.15 * rng.uniform(-1, 1) - smooth)
        out.append(smooth * beat * envelope(u))
    return out


def added(a, b):
    longest = max(len(a), len(b))
    a, b = a + [0.0] * (longest - len(a)), b + [0.0] * (longest - len(b))
    return [x + y for x, y in zip(a, b)]


def breath(rng):
    # Out, low and long, with a little of the throat in it.
    out = air(rng, 1.3, 500.0, 260.0, 0.3)
    low = voice(rng, 1.3, lambda u: 62.0 - 12.0 * u, 11.0, lambda u: 0.12 * math.sin(math.pi * u))
    return added(out, low)


def growl(rng):
    # Low and rough, rising a little as it goes on: a question.
    return voice(rng, 0.9, lambda u: 70.0 + 35.0 * u, 27.0, lambda u: min(1.0, u * 8.0) * (1.0 - u) ** 0.5)


def scream(rng):
    # Up at once, held, and breaking down.
    tone = voice(rng, 1.2, lambda u: 380.0 + 620.0 * min(1.0, u * 6.0) - 450.0 * max(0.0, u - 0.55), 43.0,
                 lambda u: min(1.0, u * 20.0) * (1.0 - u) ** 0.6)
    return added(tone, [0.8 * v for v in air(rng, 1.2, 3500.0, 1800.0, 0.15)])


def pant(rng):
    # In and out, fast.
    return air(rng, 0.16, 900.0, 1500.0, 0.6) + silence(0.05) + [1.4 * v for v in air(rng, 0.24, 1000.0, 500.0, 0.25)]


def sniff(rng):
    # In through the nose, twice, the second time shorter.
    return air(rng, 0.12, 2200.0, 4200.0, 0.7) + silence(0.09) + [0.8 * v for v in air(rng, 0.08, 2600.0, 4600.0, 0.7)]


def step(rng):
    # Something heavy set down: a thud, and grit under it.
    out = []
    for i in range(int(0.22 * RATE)):
        t = i / RATE
        out.append(math.exp(-t * 26.0) * math.sin(2 * math.pi * (48.0 + 45.0 * math.exp(-t * 40.0)) * t) + 0.25 * math.exp(-t * 45.0) * rng.uniform(-1, 1))
    return out


def main():
    rng = random.Random(20261230)
    for name, make in (("breath", breath), ("growl", growl), ("scream", scream), ("pant", pant), ("sniff", sniff), ("step", step)):
        write(f"monster_{name}.wav", make(rng))


if __name__ == "__main__":
    main()
