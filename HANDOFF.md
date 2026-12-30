# FOURmation 2.1, 1994-05-13 (The Major BBS 6 DOS) / fourmation-dos: HANDOFF (2026-12-23)

**Status: byte-identical.** `DPIFOUR.DLL` is TLINK's own output, 45,210 bytes, `cmp -s` exit 0. No post-link step.
SHA-256, built and released: `300a9abd5615b9c03d21d024576c5519411d4983229f54af61454983868c87de`.

    python3 build.py        # deletes obj/, ref/ and the DLL, rebuilds everything, compares; exit 0 = identical
    python3 compare.py      # whole file against a fresh extraction, then segment by segment

Archive (only read): `2 Modules/Games/FOURmation/FOURmation unknown (1994-05-13) DOS.zip`; the DLL stands in its inner
`DPIFOUR6.ZIP`. The archive's `DPIFOUR.MDF` says version 2.1, the screens say `v.210`.

| Seg | Content | Bytes | Data diff | Relocs | Reloc diff |
|---|---|---|---|---|---|
| 1 | start-up and Borland math library, code | 1,652 | 0 | 66 | 0 |
| 2 | DPIFOUR, code (56 functions) | 25,553 | 0 | 1,464 | 0 |
| 3 | DPIFOUR, data | 2,906 | 0 | 5 | 0 |
| 4 | math library, data | 128 | 0 | 0 | 0 |
| 5 | start-up, data | 154 | 0 | 0 | 0 |
| 6 | stack | 0 | 0 | 0 | 0 |

Header and NE tables: 0 of 512 bytes differ.

## Files

- `SRC/DPIFOUR.C`, `SRC/FOURMATN.H`, `SRC/DPIFOUR.DEF`: the game, in C, no inline assembly. The sources are UTF-8;
  `prepare.py` turns them into code page 437 for the compiler (box characters in strings).
- `SRC/LICENSE.H`: the activation check, included at the end of `DPIFOUR.C`. Its constants were read from the released
  DLL. **Do not publish or commit it.** The same goes for `DPIFOUR.DLL`, `ref/` and `obj/` (vendor files).
- `prepare.py` (staging), `dos.py` (DOSBox runner), `ne.py` (NE reader). `obj/` holds the last build and the link map.
- `analysis/`: `view.py` lists the original, `lift.py` turns it into pseudo-C, `fdiff.py` compares function by
  function. None of them shows the activation check.

The message numbers (`DPIFOUR.H`) come from the release's `DPIFOUR.MSG`, through the SDK's `BBSMSX`.

## Toolchain

All vendor tools, run in DOSBox Staging from the read-only kit `research/point-patches-fromtag/work/td/build/drive`;
`build.py` checks the hashes.

| | |
|---|---|
| Compiler | Borland C++ 3.1 `BCC.EXE` (`87c6dfbad817`), options of the SDK's `MAKDLL.CFG` (`prepare.py`, `CFG`) |
| Linker | TLINK 5.1 (`ab8b8b96c1bd`), `/Twd /s /n` |
| Start-up objects | Phar Lap 286 `C0PHDLL.OBJ` (`6a22aed8ab93`) and `FPDMY.OBJ` (`a06d4598b309`) |
| Libraries | Phar Lap `PHAPI.LIB` (`9a3858381611`); Borland `MATHH.LIB` (`fae02b7eb7b9`); Major BBS 6.2 `GALIMP.LIB` (`f2dbdf67b221`), `GSBLIMP.LIB` (`b2d1d7eba42b`) |
| SDK | The Major BBS 6.2 headers and `BBSMSX.EXE` (`dec916da1c16`) |

Flags: `-2 -P-c -d -mh! -h -Tt -O -DTSC_C -DPHARLAP -K -c -Ob -Oe -Os -k- -Ol -Op`, plus warning switches and `-g255`.
Other Borland versions were not tried. The three warnings (`atol` into an `int`) are expected.

## What is certain and what is not

The match proves code and data, not names, comments, layout or the split into files. All names of routines, variables
and fields are ours, except the message numbers. Three globals are never used (`spare_file`, `spare_option`,
`spare_game`): their size and place are certain, their types are guesses. The same goes for the `spare` fields.

Some spellings only follow the compiler: the `return;` at the end of `name_rank`, the double `prfmsg(GAMEDISP)` in
`list_games` and `show_games`, and the separate variables `i` and `row` in `drop_tile`.

## Found in the original, and kept (marked "Original:" in the source)

- `invite[n / 16] && (1 << n % 16)` has `&&` for `&`, so a challenge to any of 16 neighbouring channels counts.
- `set_rank`: scores from 100 up all end in the second branch; nobody gets beyond "Amateur".
- `start_game` clears the invitations of the channel whose number is that of the game.
- `ending[2]` and `tile[1]` are one byte short for the strings copied into them.
- `info_menu` tests for "x" twice. `show_info` and `tell_all` are never called.

Not done: the DLL was not run on a BBS. Nothing outside this directory was changed, apart from scratch files. Nothing
committed.
