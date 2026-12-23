# Notices and attribution

Gloopy is a Casio Loopy libretro core.

## License and modification notice

Gloopy is free software, licensed under the **GNU General Public License, version 3**
(see `LICENSE` for the full text).

Gloopy is a **modified version of LoopyMSE**. LoopyMSE is licensed under the GPL v3, so
Gloopy is too — the license carries forward, and any further distribution of this code must
also be GPL v3 and ship its complete corresponding source.

The modifications described in `docs/ARCHITECTURE.md` were made in **2026** and are distributed under
the GPL v3. **No copyright is claimed over them.**

This program is distributed in the hope that it will be useful, but **WITHOUT ANY
WARRANTY**; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with this program.
If not, see <https://www.gnu.org/licenses/>.

## LoopyMSE

Gloopy is a fork of **[LoopyMSE](https://github.com/LoopyMSE/LoopyMSE)**, the Casio
Loopy emulator by **PSI**, **kasami** and **partlyhuman**.

The emulation core in `src/` — the SH-2 interpreter, the VDP, the uPD937 sound synth, the
cartridge and peripheral emulation, and the reverse engineering that made all of it
possible — originates in that project and remains their work. This fork exists to adapt
that emulator to libretro and to run it well on low-power handhelds; it is **not** a
rewrite, and the hard problems were solved upstream.

Licensed under the GNU General Public License v3. See `LICENSE`.

### Relationship to upstream

This is an independent hard fork. Changes made here are **not** submitted back to LoopyMSE.
Please do not report problems with this core to the LoopyMSE project: bugs and behavior here
may not exist upstream, and upstream is not responsible for them.

## Built-in BIOS and sound BIOS

`bios/gloopy_bios.bin` and `soundbank/gloopy_soundbank.bin` were made for this project to stand
in for the console's BIOS and sound BIOS. They contain no code or samples from Casio's. They were
made in two separate steps: one side studied the originals and wrote down how they behave and
sound, and the other built the replacements from that description without access to the originals.
Their source is in `bios/` and `soundbank/`.

The two `.bin` files are released under **CC0 1.0** (see `licenses/CC0-1.0.txt`), so any emulator may
include them, with no conditions. Their source is distributed under the GPL v3, like the rest of Gloopy.

I would appreciate it if you would provide them unmodified, but if you do modify them, please change
the file names to avoid confusion.

Some of the drum sounds are made from samples in
**[Big Rusty Drums](https://github.com/sfzinstruments/karoryfer.big-rusty-drums)** by Karoryfer
Samples, released under CC0 1.0. The rest are synthesized. The drum samples were prepared by the first
side; none of Casio's samples were used.

## Test ROMs

The test ROMs in `tools/loopy-lab/` and their documents are original programs written for this
project; they contain no LoopyMSE code, no BIOS code and no game data. No copyright is claimed
over them, and they may be used, shared and modified freely.

## libretro API header

`libretro-common/include/libretro.h` is used under this license:

> Copyright (C) 2010-2020 The RetroArch team
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of this software
> and associated documentation files (the "Software"), to deal in the Software without
> restriction, including without limitation the rights to use, copy, modify, merge, publish,
> distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the
> Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or
> substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
> BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
> NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
> DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

## Windows build

The Windows core is linked with the mingw-w64 runtime and winpthreads. Their notices are in
`licenses/mingw-w64.txt`, and come with the Windows download.

## AI disclosure

Gloopy was ported to libretro and updated with the help of Claude Code. The built-in BIOS and sound
BIOS were made with the help of Claude Code and ChatGPT (Codex). During development, actual Casio
Loopy hardware values were measured and matched whenever possible.

## Casio Loopy

"Casio" and "Loopy" are trademarks of their respective owners. This project is not
affiliated with, endorsed by, or connected to Casio. No Casio BIOS or game data is distributed
with this core.
