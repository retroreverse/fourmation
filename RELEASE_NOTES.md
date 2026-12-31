# Release Notes — FOURmation 2.1 (1994-05-13) — Worldgroup 3.x NT Port (`DPIFOUR.DLL`)

## What's Fixed / New in This Release

- **New Worldgroup 3.x NT Port:** Added a native 32-bit Worldgroup 3.x NT build of `DPIFOUR.DLL` (40,960 bytes, exporting `_init__dpifour`) using Borland C++ 5.0 (`BCC32` + `TLINK32`) along with `nt/build.py`, `nt/BUILD.BAT`, `nt/DPIFOUR.DEF`, `nt/DPIFOUR.H`, and `nt/wg3_compat.c`.
- **Freshly Compiled Message Catalog:** Built `DPIFOUR.MCV` (19,305 bytes) from the original `DPIFOUR.MSG` using `WGSMSX.EXE`.
- **Unified Single-Source Tree:** Minimal `#ifdef GCWINNT` guards in `SRC/FOURMATN.H` and `SRC/DPIFOUR.C` keep the original MajorBBS 6 DOS `DPIFOUR.DLL` (45,210 bytes) 100% byte-identical (`cmp -s` exit 0).

## DOS vs NT Behavioral & Compatibility Choices

- **256-Line+ Safety:** Uses `usroff()` / `uacoff()` (and `usroff(n)->usrcls` in place of the DOS `user[n].class` field) on Worldgroup 3.x NT instead of direct `user[]` array indexing, and expands `player.invite[]` to 64 words (up to 1,024 channels) on NT.
- **Btrieve / DFA Compatibility:** `nt/wg3_compat.c` maps legacy DOS Btrieve calls (`opnbtv`, `setbtv`, `acqbtv`, `updbtv`, `insbtv`, `qeqbtv`, `ahibtv`, `qprbtv`, `gcrbtv`, `clsbtv`) to Worldgroup 3.x DFA APIs (`dfaOpen`, `dfaSetBlk`, `dfaAcqEQ`, `dfaUpdate`, `dfaInsert`, `dfaQueryEQ`, `dfaAcqHI`, `dfaQueryPR`, `dfaAbsRec`, `dfaClose`).
- **Exact On-Disk Record Layout:** `struct stats` uses `#pragma pack(push, 1)` with 16-bit `BTVINT` (`short`) fields on NT so the on-disk record remains exactly 42 bytes (`0x2A`, `userid[30]` at `+0x00`, six 16-bit fields at `+0x1E..+0x28`), matching the original `DPIFOUR.VIR` / `DPIFOUR.DAT` Btrieve layout without conversion.
- **Message Handle & CP437 ANSI Art:** Uses `HMCVFILE` for `catalog` on Worldgroup 3.x NT, and `nt/build.py` stages `SRC/` in CP437 so the box-drawing characters in `ansi_board()` match the DOS release byte-for-byte.
- **Activation Check Preserved:** `valid_code()` in `SRC/LICENSE.H` is preserved verbatim from the original 1994-05-13 release.

## Built-vs-Copied Asset Manifest (`fourmation-nt-port-nt.zip`)

### Built from Source
| File | Size (bytes) | Origin |
|---|---:|---|
| `DPIFOUR.DLL` | 40,960 | Freshly compiled from `SRC/DPIFOUR.C` + `nt/wg3_compat.c` (Borland C++ 5.0 `BCC32` + `TLINK32`) |
| `DPIFOUR.MCV` | 19,305 | Freshly compiled from `DPIFOUR.MSG` via `WGSMSX.EXE` |

### Copied Unaltered from Original `FOURmation unknown (1994-05-13) DOS.zip` (`DPIFOUR6.ZIP`)
| File | Size (bytes) | Purpose |
|---|---:|---|
| `DPIFOUR.MDF` | 313 | Worldgroup / MajorBBS module definition file |
| `DPIFOUR.MSG` | 26,113 | Message & configuration catalog source |
| `DPIFOUR.VIR` | 2,560 | Virgin Btrieve statistics database template (`DPIFOUR.DAT`, 42-byte records) |
| `DPIFOUR.TXT` | 7,059 | Original sysop documentation |
| `DPIFOURU.DOC` | 3,804 | Online user manual / help text |

### Documentation
| File | Purpose |
|---|---|
| `RELEASE_NOTES.md` | This changelog, compatibility notes, manifest, and install guide |

## Sysop Installation

1. Back up any existing `DPIFOUR.*` files in your Worldgroup server directory.
2. Unzip `fourmation-nt-port-nt.zip` into your Worldgroup 3.x NT server directory (do not overwrite an existing `DPIFOUR.DAT` if upgrading an active installation; on a fresh install, copy `DPIFOUR.VIR` to `DPIFOUR.DAT` if required by your setup).
3. Run Worldgroup Configuration (`WGSETUP` / `CNF`) to verify module options and activation code (`CODE`), then add FOURmation to your menu tree and restart the BBS.
4. To reproduce the original unmodified DOS 2.1 (1994-05-13) shipping binary, check out the frozen `byte-exact-2.1` tag in this Git repository.
