# Built-in sound bank

`gloopy_soundbank.bin` is a 512 KB replacement for the Casio Loopy's sound ROM: 110
instruments for its sound chip. The core embeds it and uses it when no original file is
found. This folder is its source. The image is committed, so building the core does not
need any of what follows.

## Building it

Python 3.11 or newer with NumPy, and make. The bytes were checked with Python 3.12 and
NumPy 1.26.4; another NumPy may draw other random numbers for the string ensembles.

```sh
make            # build/gloopy_soundbank.bin, about 10 seconds on 16 cores
make check      # rebuild, and fail if the committed image is different
make image      # rebuild, and replace the committed image
```

## How it is organised

An instrument divides the keys into zones. Each zone plays two or four voices, and a
voice names a wave, a root key, a tuning curve and a loudness curve.

| Files | Contents |
| --- | --- |
| `recipes/instruments.toml` | The zones of every instrument |
| `recipes/waves.toml` | How every wave is made |
| `recipes/loudness.toml` | How the voices swell, die away and stop |
| `recipes/tuning.toml` | Detuning, vibrato and glides |
| `drums/` | The recorded drums, where they come from, and their licence |
| `build.py` | Reads the recipes, makes the waves, lays out the image |
| `synth.py` | Waves made from overtones, with their openings |
| `partials.py` | Guitars, struck tones and string ensembles |
| `curves.py` | Loudness and tuning curves, and the chip's own tables |
| `exact.py` | Arithmetic that gives the same result on every machine |

Everything is synthesized from the recipes except the drums. A wave is an opening that
plays once and a loop that repeats, and the loudness curve makes it die away. Waves,
curves and tunings are shared: search `instruments.toml` for a name before changing it.
`make` prints how much room is left; a longer wave may need a shorter one elsewhere.

## Example: changing a sound

Instrument 32 is a simple mallet. `instruments.toml` shows that keys 51 to 62 play the
wave `bright-mallet-51` with the loudness curve of the same name.

- Brighter: in `waves.toml`, its `levels` are the overtones in dB. The fourth is -15;
  make it -9.
- Longer: in `loudness.toml`, `held` falls to -16.25 dB in 115 ms and to silence in
  another 119. Double both times.

Run `make image` and rebuild the core. For a new wave, add an entry to `waves.toml` and
name it in a zone. Every entry has to be used, so remove what you replace.

## License

The finished file is released under CC0 1.0. The source in this folder is under the GPL v3, like
the rest of Gloopy.
