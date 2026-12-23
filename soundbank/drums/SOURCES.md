# Drum recordings

Mono, 16 bits, with samples from -2040 to 2040 because the chip plays 12 bits. The
file's sampling rate is the speed at which the drum was made to sound; the root key in
`recipes/instruments.toml` is what sets it in the bank. A drum ends in silence, except
the cymbal, which goes back to `loop_from` in `recipes/waves.toml`.

The recordings are from Big Rusty Drums by Karoryfer Samples, dedicated to the public
domain with CC0 1.0 (`LICENSE-BigRustyDrums.txt`). They were trimmed, mixed to mono,
filtered and resampled.

| File | Sound | Made from |
| --- | --- | --- |
| `kick.wav` | Kick | `kick_24_kick_kick_k_vl12_rr1`, `kick_24_kick_oh_k_vl12_rr1` |
| `snare.wav` | Snare with a short room tail | `snare_14_center_top_sn_center_vl8_rr1`, `snare_14_center_oh_sn_center_vl8_rr1`, synthesized reverb |
| `low-snare.wav` | The same snare for lower keys | as above |
| `rimshot.wav` | Short sharp knock | `snare_14_rimshot_top_sn_rims_vl5_rr1` |
| `closed-hat.wav` | Closed hi-hat | `hihat_14_tc_cl_ht_tc_vl6_rr1` |
| `open-hat.wav` | Open hi-hat, like a brush | `hihat_14_open_cl_ht_open_vl5_rr1` without its ringing, synthesized noise |
| `soft-hat.wav` | Soft hat, like a shaker | `hihat_14_tc_cl_ht_tc_vl6_rr1`, `hihat_14_chik_cl_ht_chik_vl4_rr1` |
| `cymbal.wav` | Main cymbal, with a looped tail | `china_18_cn_cl_cn_vl4`, `crash_17_cr_cl_cr_vl4`, synthesized tail |
| `cowbell.wav` | Cowbell | `ride_22_bl_cl_rd_bl_vl3_rr1`, two synthesized partials |
| `crash.wav` | Drum machine crash | synthesized |
| `tom.wav`, `high-tom.wav` | Drum machine toms | synthesized |
