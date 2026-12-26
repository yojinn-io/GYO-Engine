"""Makes five placeholder clips (assets/object_fps_pvp/audio/): putting a weapon away and taking one out, the trigger
pulled on an empty magazine, a player's death and picking something up. Synthesized here, the same bytes every run (a
fixed seed), 48 kHz stereo 16-bit as the game's other clips. Real recordings replace them file for file.

    python3 games/object_fps_pvp/sounds-src/placeholder_sounds.py
"""
import math
import random

from wav16 import RATE, write


def silence(seconds):
    return [0.0] * int(seconds * RATE)


def tick(rng, seconds, frequency, decay):
    # A short metallic tick: a decaying tone under a burst of noise.
    out = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        envelope = math.exp(-t * decay)
        out.append(envelope * (0.7 * math.sin(2 * math.pi * frequency * t) + 0.5 * rng.uniform(-1, 1)))
    return out


def rustle(rng, seconds, low, high, rising):
    # Noise through a one-pole band (low-pass minus a slower low-pass), its band sliding from low to high when rising
    # (high to low otherwise), swelling in and fading out.
    out = []
    fast = slow = 0.0
    count = int(seconds * RATE)
    for i in range(count):
        u = i / count
        cutoff = low + (high - low) * (u if rising else 1.0 - u)
        a = 1.0 - math.exp(-2 * math.pi * cutoff / RATE)
        b = 1.0 - math.exp(-2 * math.pi * cutoff * 0.25 / RATE)
        x = rng.uniform(-1, 1)
        fast += a * (x - fast)
        slow += b * (x - slow)
        envelope = math.sin(math.pi * u) ** 0.7
        out.append((fast - slow) * envelope)
    return out


def mix(base, other, at):
    # other added into base from sample `at` (base grows to hold it).
    start = int(at * RATE)
    if len(base) < start + len(other):
        base = base + [0.0] * (start + len(other) - len(base))
    for i, v in enumerate(other):
        base[start + i] += v
    return base


def weapon_holster(rng):
    # Cloth: a band of noise sliding down; at its end the weapon settles with a small tick.
    out = rustle(rng, 0.22, 900.0, 2500.0, rising=False)
    return mix(out, [0.6 * v for v in tick(rng, 0.04, 1800.0, 120.0)], 0.2)


def weapon_draw(rng):
    # Sliding out: a band of noise sliding up; then a latch, two ticks close together.
    out = rustle(rng, 0.2, 1200.0, 4000.0, rising=True)
    out = mix(out, tick(rng, 0.04, 2600.0, 140.0), 0.21)
    return mix(out, [0.8 * v for v in tick(rng, 0.05, 1900.0, 110.0)], 0.25)


def dry_fire(rng):
    # The hammer falling on nothing: one sharp, bright click.
    return tick(rng, 0.06, 2500.0, 90.0)


def player_death(rng):
    # A low tone falling from 220 Hz to 70 Hz and dying away; under it, the body's thud on the ground.
    seconds = 0.8
    out = []
    phase = 0.0
    for i in range(int(seconds * RATE)):
        t = i / RATE
        frequency = 70.0 + 150.0 * math.exp(-t * 4.0)
        phase += frequency / RATE
        out.append(0.8 * math.sin(2 * math.pi * phase) * math.exp(-t * 3.5))
    thud = []
    for i in range(int(0.25 * RATE)):
        t = i / RATE
        thud.append(math.exp(-t * 25.0) * (0.9 * math.sin(2 * math.pi * 60.0 * t) + 0.5 * rng.uniform(-1, 1)))
    return mix(out, thud, 0.35)


def item_pickup(rng):
    # Two short rustles, the second a little higher.
    out = rustle(rng, 0.08, 1500.0, 3000.0, rising=True)
    out = out + silence(0.03)
    return out + [0.8 * v for v in rustle(rng, 0.09, 2000.0, 3800.0, rising=True)]


def main():
    rng = random.Random(20261204)
    write("weapon_holster.wav", weapon_holster(rng))
    write("weapon_draw.wav", weapon_draw(rng))
    write("dry_fire.wav", dry_fire(rng))
    write("player_death.wav", player_death(rng))
    write("item_pickup.wav", item_pickup(rng))


if __name__ == "__main__":
    main()
