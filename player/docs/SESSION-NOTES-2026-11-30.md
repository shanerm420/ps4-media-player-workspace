# Session notes — 2026-11-30

Pick-up document. Everything below is measured or explicitly labelled as a guess.
Full detail lives in `docs/API-TYPES-2026-11-30.md`, `docs/LEDGER.md`, and the raw
console logs in `files/probe-bgm-2026-11-30/`. The end-to-end picture — power-on,
secure boot, `orbis_audiod`, ShellCore, LncService, GNM, audio, media, suspend,
and every named blank — is `docs/CHAIN-2026-11-30.md`.

---

## 1. Where the BGM question stands — no console trip is pending

v1.11 was run three times on 2026-11-30 — a control with no music, music started
after our title launched, and music already playing before launch. Outcome:

- **The `/common_temp` result was misread on the day and is corrected here.**
  `mkdir` returned rc=0, which means the directory **did not exist** and we
  created it. The system player was live and playing in run C, so if we shared
  its view the directory would have been there and `mkdir` would have failed.
  What we measured is *namespace separation* — our own path, not the service's —
  so **explanation A is untested, not dead**, and the earlier note saying
  otherwise was wrong.
- **Explanation B is still the leading one.** Every initialiser variant returns
  `0x812F0003`, the client's *default* branch: the round trip to `mediaplayer` /
  `mediaplayer2` never comes back in a shape the client understands. **Background
  audio through the system service is unavailable to a fake-signed title on
  12.52** — measured across eleven runs — with the caveat that the *reason* is
  not fully separated (see the two open items below).
- **What we do have:** `DisableMusicPlayer` returns 0 and the playback bit
  clears ~2 s later when music predates our launch (three runs: v1.06 t=02,
  v1.08 t=01, v1.11-C t=02), and `ReenableMusicPlayer` brings the bit back in
  ~1 s (v1.06 and v1.08 polled; v1.11 sampled once at 0 ms). Music started *after*
  launch is untouched (two runs: v1.05, v1.11-B). **Caveat that stays:** no run
  has held music playing with **no call** for 8 s, so "our call stopped it" is an
  inference from call-then-change, not a controlled attribution.
- **The control did its job.** With nothing playing, the same code path prints
  "CLEARED the playback bit after 0 s" and returns `rc=0`. A success code and a
  "cleared" line are not evidence of action on their own — the trap v1.05 fell
  into, now reproducible on demand.

**Ruled 2026-11-30, and not to be raised again:** the gofile link holding the
console's decrypted firmware does not need deleting. PS4 firmware is publicly
obtainable by unpacking any official update package, so a copy of a firmware
module is not sensitive material. The no-SDK-material rule is unaffected — that
rule is about Sony's licensed SDK and keys, not about firmware — and the local
dump still stays out of the repository so the repo does not carry Sony binaries.

**Three corrections to our own record**, from reading these logs and then
auditing them with six agents:

1. The `/common_temp` reading above — the important one, and the only place where
   a conclusion was contradicted by our own log line.
2. The `WB_GARLIC` variant never really ran: `MapDirectMemory` returned
   `0x8002000D`, so the fallback reused the onion pool. That code is
   `SCE_KERNEL_ERROR_EACCES` — *permission denied*, not ENOMEM (`0x8002000C`) —
   which is the right answer for mapping GPU-write-only memory from a title, so
   garlic direct memory is not mappable from a game at all and the variable
   closes. (That test ran in
   v1.11 only — v1.09 and v1.10 were built and never run, so there are no logs
   for them.)
3. "All three initialisers FATAL" was wrong: plain `Initialize` has never been
   called. Two of three.

All three are corrected here and in `docs/API-TYPES-2026-11-30.md` and the ledger.

If you ever want the matrix closed for completeness: plain
`sceMusicPlayerServiceInitialize` at 2 MiB is the one entry point never tried. It
is a long shot — the default-branch reading says it would return the same code.

---

## 2. Where the project stands

Goal under test: **background audio** — our audio surviving into a running game.
The PS4 suspends our title, so the only legitimate route is handing playback to
the **system** music service. That route is closed by measurement **for a `gd`-category fake-signed title on 12.52** — the service never initialises (§1).

**But the premise in that paragraph was never tested, and the owner was right to
push on it (third pass, 2026-11-30).** "The PS4 suspends our title" is true, but it
is not the whole mechanism: the console's audio API has a **separate
background-music submix** — `SCE_AUDIO_OUT_PORT_TYPE_BGM`, type 1, port 8, one per
process, with its own volume and its own quick-menu slider. **Our player has never
opened it.** `src/audio_out_orbis.c` opens `ORBIS_AUDIO_OUT_PORT_TYPE_MAIN` at lines
73 and 82, and `AcquireBgmCpuBudget` appears nowhere in this tree. So the honest
statement of what eleven runs measured is "the *system* player could not be driven",
not "our audio cannot survive" — the survival question was never asked in the form
the hardware offers it. Detail and sources in `docs/API-TYPES-2026-11-30.md`,
"Third pass — the port we never opened".
Whether the cause is the signature or the app category is not separated, and no
licensed title has been observed importing the service.

### Measured, repeated, safe to rely on

- **`0x0035C000` / `0x0035C001` are flags, not an error.** Bit 0 of
  `sceShellCoreUtilIsBgmPlaying` and `sceSystemServiceIsBgmPlaying` is the
  playback flag. Confirmed by the user starting music.
- **`IsBgmCpuBudgetAcquired`** reads `0x00000001` only while music plays;
  `0x80020000` when silent.
- **`DisableMusicPlayer` works, and is conditional on launch order** —
  confirmed three times:

  | when music started | runs | result |
  |---|---|---|
  | before our title launched | 3 | bit clears in ~1–2 s |
  | after our title launched | 2 | no effect across 8 s |

  `ReenableMusicPlayer` restores it in ~1 s (v1.06, v1.08 — polled).
- **`0x812F0003` = `SCE_MUSIC_PLAYER_SERVICE_ERROR_FATAL`** (CE-38878-4).
  `0x812F0004` (INVALID_PARAMETER) and `0x812F0107` (PROHIBITED) have **never**
  been returned — our arguments are fine and we are not being told "forbidden".
- **All three modules load** (`0xDD`, `0xE6`, `0xF8` = 0).
- **Two of the three initialisers FATAL** (`Initialize3` at 2 MiB and 16 MiB,
  `Initialize2` at 16 MiB), with static `.bss` and mapped kernel direct memory;
  plain `Initialize` has never been called, and `WB_GARLIC` never really ran
  (`MapDirectMemory` returned `0x8002000D` = `SCE_KERNEL_ERROR_EACCES`,
  permission denied, so the onion pool was reused).
- **Our filesystem view is separate from the service's.** A title can `mkdir`
  `/common_temp/music_player_service` and write in it — but `mkdir` returned 0
  while the system player was live, so that directory did not exist in the
  player's view. Corollary: nothing here shows the service's state directory is
  reachable by us.
- **Imports are correct**: the built `eboot.bin` carries `WypjBw-l+pE`,
  `xT55MQDY9lg`, `sY8beqtqGv0` — matching shadPS4's NID table.
- **`SetUsbStorageDeviceInfo` returns `0x812F0001` (NOT_INITIALIZED)** — it
  must be called *after* init, so it cannot be the missing precondition.
- **The USB API works from homebrew**: PNY stick, `vid=0x154B pid=0x007A`,
  serial `AA00000000003580`, product `USB 2.0 FD`.
- **Ruled out by measurement:** missing module, wrong entry point (two of the
  three tried), silence, wrong NID, pool size, pool provenance, call order,
  device identity.
- **Not ruled out, and previously recorded as ruled out by mistake:** an
  unwritable *service* state directory (the v1.11 `mkdir` result reopened this,
  see §1).

### Still open (ranked by value)

1. **The next step, and the only one (settled 2026-11-30, third pass): `v1.12`
   tests the audio PORT, not the music service.** Four arms in one package, one
   trip. This supersedes the six-arm list from the second pass — those arms all
   kept asking the same service that has answered eleven times.

   | arm | what it calls | tone | what an answer means |
   |---|---|---|---|
   | **A — BGM alone** | `sceAudioOutOpen(uid, BGM, ...)` and play | 440 Hz | does audio on the background sub-mix survive a game? |
   | **B — BGM + lease** | `sceShellCoreUtilAcquireBgmCpuBudget()` then BGM port | 660 Hz | is a Vita-style ownership lease the missing piece? |
   | **C — MAIN (control)** | `sceAudioOutOpen(uid, MAIN, ...)` and play | 880 Hz | what our player does today; must die if A lives |
   | **D — launch Sony's player** | `sceSystemServiceLaunchApp("CUSA02012", ...)` | silent | can homebrew hand playback to the system player at all? (also MANIFEST Q16) |

   The three audio arms loop 30 s each so a game can be started at any point; the
   launch arm runs last because it takes the audio away. Sources, and what each
   arm does *not* prove: `docs/API-TYPES-2026-11-30.md`, "Third pass".
2. **Signature vs. category/authority** — every run is a `gd` fake-signed title,
   so "the fake signature is to blame" is inference. Related and free: does any
   retail game import the service (item 3).

   **New, and cheap to test (2026-11-30):** `gd` means *Game Digital Application*,
   which is why the quick menu gives our app the game menu and a trophy tab we do
   not ship. The PS4 format also has non-game categories — `gde` (Video Service
   Native App), `gdk` (Video Service Web App, e.g. Amazon Instant Video), `gdc`
   (Non-Game Big App) — and the package header has a `NON_GAME` flag. **Corrected the same day from other people's packages: this has already been
   done.** flatz built a fake-signed package with `CATEGORY gde`, installed it and
   ran it in 2018 — stock Sony tools refuse the value ("unexpected Category"), so
   patched tools were used — and `Navinas3460/Stremio-PS4` ships a `gde` package
   today. Amazon Instant Video is dumped as `gdk`. So signing as a game is the
   default, not the rule.

   **The bigger lead, and it is not the music service:** `gde`/`gdk` are MINI_APP
   to the launcher, and a homebrew project (PS4PackageLink) states the mini-app
   category lets its build "coexist with a running game on supported setups" — an
   app that is *running while a game runs*, which is background execution, which is
   the actual goal, reached without the music service at all. It is a developer
   claim, not a measurement, and mini apps get far less memory than games, so a
   video player may not fit. Two tests in one trip: the probe stamped `gde` (does
   the music service answer?), and a small `gde` build of the player (does it
   launch, and does it stay alive over a game?).
3. **Does any retail game import the service?** Free (a file, not a trip): if a
   game's `eboot.bin` imports `libSceMusicPlayerService`, the service is
   available to licensed titles and our block is the fake signature. If no game
   ever imports it, it is system-only. Public sources checked on 2026-11-30 show
   **no** such import in ps4libdoc, shadPS4, fpPS4, Kyty or the published
   per-title inventories — absence of evidence, not a finding.
4. **PS4 Pro** — every run says `neo mode 0`. Never measured on a Pro.
5. **Firmware spread** — only 12.52 measured; public NID data stops at 9.00.
6. **Spotify as BGM source** — all launch-order evidence used USB Music Player.

---

## 3. Packages

| package | MD5 | build id | purpose |
|---|---|---|---|
| `PROBE-bgm-v1.11.pkg` | `cffa6e994696d2e100aebff0e61506da` | `v1.11-493ad1edcd21` | **already run 3× on 2026-11-30** (control + both orders) — answer in §1, no rerun needed |
| `PROBE-bgm-v1.12.pkg` | `60b301fd49a2aab9c061c6a18926f41d` | `v1.12-51ece6b719ea` | **built, not yet run** — the port probe: BGM / BGM+lease / MAIN control / launch Sony's player. Built 2026-11-30, gate 27/27, CATEGORY `gd` |
| `Ultimate-Media-Player-v192.pkg` | — | — | the actual player |

Older probes: `incoming2/artifacts/`. Every probe uses its own title id
(`BREW00204_00-PROBEBGM`) so a probe answer never costs a player package.

## 4. Evidence

- `files/probe-bgm-2026-11-30/v1.00.log` … `v1.11-C-music-before-launch.log` —
  console logs, verbatim. The v1.11 set is `v1.11-A-control.log`,
  `v1.11-B-music-after-launch.log`, `v1.11-C-music-before-launch.log`.
- `docs/API-TYPES-2026-11-30.md` — the full researched record, capability table,
  and the module analysis.
- `docs/LEDGER.md` — one row per attempt, including withdrawn claims.
- `docs/CHAIN-2026-11-30.md` — the chain from wall socket to picture, stage by
  stage, with sources and the eight ranked blanks; the audio stage explains why
  v1.12 asks about the port and not the service.

## 5. Build and verify

```sh
cd incoming2/files/ps4-media-player/probe-bgm
env -i HOME="$HOME" PATH=/usr/local/bin:/usr/bin:/bin make        # builds + gates (27 checks)
cd .. && make check-self                                          # manifest gate (30 checks)
```

Toolchain self-bootstraps with `tools/bootstrap-toolchain.sh` (OpenOrbis v0.5.4).

## 6. Rules that stay in force

- No Sony SDK material, keys, or leaked files. The `.sprx` in `incoming2/dump/`
  came from the user's own console over GoldHEN FTP and is analysed locally —
  it is **not** committed. It does not need deleting: the owner ruled on
  2026-11-30 that firmware is public material, and this rule is about Sony's
  licensed SDK and keys, which we still do not touch.
- Every console attempt gets a ledger row in the same turn.
- Never weaken a gate to make something pass.
- Probe packages log a `before:` line ahead of every risky call, so a crash
  localises itself to one call.
