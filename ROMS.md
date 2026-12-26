# Casio Loopy ROMs

No games are included with Gloopy, and this page does not link to any. It lists the checksums of
good dumps, so you can check your own files.

## Known good dumps (big-endian)

These follow the 2024 No-Intro release (the big-endian Casio Loopy set). They are
the preferred files: one `.bin` per game, in the console's own byte order. Gloopy is tested with
exactly these. File names don't matter.

Almost all Loopy homebrew and fan translations are big-endian.

| Game | Size | CRC32 | MD5 |
| --- | --- | --- | --- |
| Anime Land | 2,097,152 bytes | `3FD9713B` | `c6779a2f73e376cfb145da1a11d950b9` |
| Chakrakun no Omajinai Paradise | 2,097,152 bytes | `955C56EA` | `385335631a4598759e632943e605c223` |
| Dream Change - Kogane-chan no Fashion Party | 2,097,152 bytes | `0FB0A794` | `c96e79c1b0bf0f373d1eadf891492d17` |
| HARIHARI Seal Paradise | 2,097,152 bytes | `B82AC7F3` | `089d4a712481c961403c7610dc8f1659` |
| Little Romance | 3,145,728 bytes | `550616F0` | `d0aef4a5f80ffe48eff3552a43f6d65e` |
| Loopy Town no Oheya ga Hoshii! | 3,145,728 bytes | `352B4AE6` | `a9cc97fbb3df6fe41643aac805012c4d` |
| Lupiton no Wonder Palette | 2,097,152 bytes | `F4662E66` | `8b6ea836b9d46c800821a7a1fb69056d` |
| Magical Shop | 1,048,576 bytes | `CCC6BD77` | `ffe5823fe99622755743ba9e4bfcf4bd` |
| Nigaoe Artist | 2,097,152 bytes | `EF1B33F3` | `759f03468e16bad8144ccc755edb68eb` |
| Pasocom Collection | 2,097,152 bytes | `FE3BE881` | `115360632fca4047348ddd3008fcb18b` |
| Wanwan Aijou Monogatari | 2,097,152 bytes | `10C5F568` | `fb86fc827b7fcd1fc457294523465377` |

Every game except *Magical Shop* also carries a checksum in its own cartridge header, and all of
these files match theirs. The *Magical Shop* dump has no header, which is expected. A version with a
header added (CRC32 `6C65F59F`) works too.

## Little-endian dumps

The same games also circulate as little-endian files, with every pair of bytes swapped. Gloopy
1.4.1 and later recognizes these and swaps them back as they load, so they play the same. Older
versions of Gloopy crash at startup with them.

If you have a choice, use the big-endian files above. Other emulators and flash carts may not
accept little-endian ones.

| Game | CRC32 (little-endian) |
| --- | --- |
| Anime Land | `665CD0A2` |
| Chakrakun no Omajinai Paradise | `35539985` |
| Dream Change - Kogane-chan no Fashion Party | `0B850185` |
| HARIHARI Seal Paradise | `39A417D6` |
| Little Romance | `EC55C3B4` |
| Loopy Town no Oheya ga Hoshii! | `03B4DF2C` |
| Lupiton no Wonder Palette | `338A5AF7` |
| Magical Shop | `5764591F` |
| Nigaoe Artist | `63D59881` |
| Pasocom Collection | `9CD4D282` |
| Wanwan Aijou Monogatari | `291AB2BC` |

## Dumps that don't work

Some older sets have *Little Romance* and *Loopy Town no Oheya ga Hoshii!* as two files each,
`IC104.bin` and `IC105.bin`. Gloopy needs the whole game in one file, so neither half will run.

- **Loopy Town no Oheya ga Hoshii!**: the two files (CRC32 `BAE71D45` and `E0514D03`) are good.
  Joined in order, `IC104.bin` first, they make the little-endian file in the table above.
- **Little Romance**: `IC104.bin` with CRC32 `947A96C3` is a bad dump. Its second half repeats its
  first, so part of the game is missing, and joining the files does not fix it. Use a different
  dump.
