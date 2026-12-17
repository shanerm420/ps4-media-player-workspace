# How other media players lay out their screens (research, 2026-11-26)

Six parallel research passes: Sony's PS4 Media Player and the Xbox player, tvOS
apps, the Kodi/Jellyfin/Emby family, desktop library managers, the streaming TV
apps, and the published 10-foot-UI guidelines. Sources at the end. Nothing here
is a measurement of our build; the last section compares the evidence to our
actual numbers.

## The six families, side by side

| Family | Navigation | Home screen | Library | Now playing |
|---|---|---|---|---|
| **Sony PS4 Media Player** | none documented; the flow is *source → content* | source list | flat list (their `002List` shot) | its own screen |
| **Xbox Media Player** | device/server, then Music / Videos / Pictures / Playlists, then sort | device list | folder thumbnails, no duration or size until opened | its own screen |
| **Plex on console** | **left rail** for sources + **top tabs** (Recommended, Library, Collections, Playlists) | recommendation **rows**: Continue Watching, Recently Added | filtering and sort at the top of the tab | row entry resumes |
| **Apple TV app / Infuse** | sidebar or top tab bar | featured area, then **shelves**; Infuse's home is configurable Favorites icons + Lists rows | grid or list | **Continue Watching / Up Next** row |
| **Kodi / Jellyfin / Emby** | **vertical left menu** (Kodi), configurable sections | selected library's **In progress** + **Recently added** poster groups | skin-defined list or wall | inline |
| **Desktop (MusicBee, MediaMonkey, foobar2000)** | left tree / Navigator | tabbed workspace with panels | **table**: name, artist, duration; A–Z jump bar | transport strip at the bottom, or its own panel |
| **Netflix / Disney+ / Max** | top shortcuts (Netflix), left utility menu (Max) | large featured area + rows; a peek of the next card | rows | "My Netflix" / Continue Watching |

Two family-wide agreements:

1. **Nobody fills a home screen with a logo.** Every player with a home screen
   puts content there: a hero, then rows of things you own or were watching. The
   branding appears as a small mark, or as row-level tiles (Disney), never as the
   central object.
2. **Navigation sits beside the results, not above them.** Left rail for
   categories (Plex console, Kodi, MusicBee, MediaMonkey); top tabs only for
   sub-sections inside a category (Plex).

## The numbers the guidelines actually give

| Thing | Evidence | Ours |
|---|---|---|
| Text-safe margin, 1920×1080 | BBC HD delivery: 90% safe = **96 px** sides, 54 px top/bottom. Android TV / Fire TV: ~5% inset, about 96 / 54 | `SAFE_X` = **96** ✓ |
| Minimum body text at 10 ft | Fire TV: 14sp ≈ **28 px** at 1080p. Apple tvOS: **23 pt** minimum, 29 pt default | body **26 px**, caption 22, label 18, micro 14 |
| Card row density | Google TV: 1–5 visible cards, 20 dp gaps; 3–4 readable cards is a practical start | one object (the emblem) |
| Vertical rhythm | Android: 12-col grid, 20 dp gutters; Apple two-column: **≥100 pt** between rows | 40 px title-to-counts, 176 px card offset |
| Focus | scale 1.025–1.1, outline or glow; never ambiguous from 10 ft | active pill + accent bar |
| Contrast | 4.5:1 body, 3:1 large text | unmeasured |

## Verdict on our home screen

Our layout is a **left rail + a title block + one object + one card**. Against
the evidence that is two-thirds of the way to a console player: the rail is
right (Plex, Kodi, Xbox all agree), the margins are right, and the card at the
bottom is the right idea. What is missing is the thing every family puts on
home: **content, in rows**. A logo in the middle is the one pattern no player
uses, and it is the reason the screen reads as a title page rather than a
player.

The type ramp is also 2–8 px under the published floors at the sizes used for
secondary information, which is consistent with the owner's "everything looks
off": the words are quieter than the room they sit in.

## Ranked proposals

1. **Continue row replaces the emblem as the centre of home.** One row of three
   cards — last track, last video, newest photo — under the counts, 64 px gaps,
   cards 380×200. Needs the three `config.ini` keys (the CONTINUE strip decision,
   still waiting on the owner). The emblem shrinks to the corner mark it already
   is on other screens, and can sit as a faint watermark behind the row if the
   room still feels empty.
2. **Raise the ramp to the published floor**: body 26 → 28, caption 22 → 24,
   label 18 → 20, micro 14 → 16. Cheap; risks re-flow on the music list.
3. **A second row for "Library"**: Music / Videos / Pictures as three tiles with
   their counts, giving home a shelf structure even with nothing played yet —
   this is the fallback that works before proposal 1 has data.
4. **Related margins**: relate the title block to the stage (40 px) to the card
   offset (176 px) through one rhythm step, so the screen stops reading top-heavy.
5. **Genre/format chips** under the counts (MP3, 1080p, JPG) as the desktop
   players' metadata columns do — only if a row lands and the screen still feels
   empty.

## Sources

Sony: manuals.playstation.net PS4 music operation; blog.playstation.com 2015
launch post (shots 001Home, 002List). Xbox: windowscentral.com streaming guide;
vidaextra.com review. Plex: support.plex.tv "Navigating the Big Screen Apps".
Apple: support.apple.com tvOS home; developer.apple.com HIG Layout / Typography /
Focus; WWDC24 10207. Infuse: support.firecore.com Favorites & Lists, Library.
Kodi: kodi.wiki Basic controls, Skinning Manual. Jellyfin: jellyfin.org web
config; github.com/jellyfin/jellyfin-web recentlyAdded.ts. Emby:
support.emby.media Home Screen prefs. Desktop: wiki.videolan.org Quick Start and
Playlist; mpc-hc.org; musicbee.fandom.com Anatomy and Layout; foobar2000.org
screenshots; mediamonkey.com wiki Filelisting / Now Playing. Streaming:
about.netflix.com 2025 TV experience; netflix.com tudum guide; medium.com Disney
Streaming UX enhancements; press.wbd.com Max navigation menu; help.hbomax.com.
Numbers: downloads.bbc.co.uk TechnicalDeliveryStandards; developer.android.com TV
layouts, cards, focus-system; developer.amazon.com Fire TV guidelines;
smashingmagazine.com designing TV; bbc.co.uk GEL interactive TV.

## What v147 built from it (2026-11-26)

Proposals 1 and 2 are built, in the order the numbers put them.

**The Continue row** is the top of the stage: three cards, **380x200 px, 64 px
apart**, for the last track, the last video and the last picture. The app writes
the three paths into `config.ini` (`[last] track / video / photo`) as it plays,
with a position for audio and video, so the row survives a restart and a rescan.
A card whose file has gone is drawn as its own empty state rather than offering
the wrong file.

**The Library row** is the bottom of the stage: Music, Videos, Pictures with
their counts, on the same three columns and the same 200 px height, 44 px below
the Continue row. That is proposal 4's rhythm step made concrete: the title block
sits 34 px above the CONTINUE label, the two rows are 44 apart, and the shelf
ends 110 px above the foot, so the screen reads down one line instead of hanging
from the title.

**The type ramp** carries proposal 2: body 26 -> **28**, caption 22 -> **24**,
label 18 -> **20**, micro 14 -> **16**. HEAD 34, H2 44 and H1 60 are unchanged,
so the ramp keeps its shape and only its floor moved. The music list was
re-rendered at both canvases after the change: eight rows, the same breaks, no
re-flow at 1080 and no new collision at 540.

**What was not done, and why.** The format chips (proposal 5) are not there: with
two full rows the screen is not empty, which was the condition the research put
on them. The 96 px side margin is unchanged - it already matched BBC and Android.

**The rail** keeps its pattern and gains the one row it was missing. The walk was
six places against seven labels, so MUSIC could not be reached from home and the
row labelled PICTURES opened the drive browser. FILES is now its own place, the
browser's name, and the walk and the labels share one table.

## The v148 pass: bubbles, and less air (2026-11-26)

The owner read the v147 home as too empty and asked for a bubble on the rail
that changes colour with the section, bigger cards, and button accents.

**The rail bubble.** The focused place is now a capsule: its own accent as the
edge, the same accent sunk 18% into the room as the fill, a lit top edge and a
chevron. Because the accent is the section's, the bubble is green on MUSIC, blue
on VIDEOS, amber on PICTURES, violet on ARCHIVE. On home, while the stage has
focus, the bubble is still drawn with a quiet ring (alpha 80), so the rail never
loses its colour and the current place stays legible.

**Filling the stage.** The cards grew from 380x200 to 392x270 (Continue) and
392x210 (Library), on 48 px gaps across all 1272 px of stage width, so the
gutters are the only air left and the rows run from the title line to 22 px above
the key line. A hairline closes the title block; there is one inside every card
under its text and one inside every tile above its format chips.

**The small things that tie it together.** A 01/02/03 numeral in the corner of
each Continue card; a pill on each card (`RESUME` or `OPEN`) in the card's own
accent; format chips under each tile's count (MP3 FLAC WAV / MP4 MOV / JPG PNG);
`LAST PLAYED` and `THIS CONSOLE` as the two right-hand labels; and one key line
under the shelves in the ui_token shape (X OPEN, SQ THEME, OPT SETTINGS). Every
one of those is a colour or a rule that comes from the same palette, which is the
point: the details should look like they were designed as a set.

## The v149 pass: the name becomes a masthead (2026-11-26)

The v147 home set the app's name as a 60 px headline inside the stage, which read
as a poster, not an app. The owner asked for it at the top left, at a size that
makes sense, and for the space to go to the content.

`app_header()` now runs on all five screens: a 4x40 bar mark at x=96, the
wordmark at HEAD size on one line, `MEDIA SUITE` at the right end of the band
(stopping short of the PS4 emblem, which keeps its corner), and a hairline across
96..1824 at y=126. The stage still starts at 152, so the band is 30..126 and every
screen begins its own title below it.

Home's kicker and H1 are gone. The stage opens with CONTINUE at its top, the
Continue cards grew from 392x270 to 392x330, the Library tiles from 392x210 to
392x292, and each tile's hairline and format chips moved to its foot. Each
Continue card also gained a metadata line - the artist or album for a track, the
kind for a video or a picture - which is the detail that makes a card read as a
record rather than a label.

## The v150 pass: the name in raised steel, and three outside opinions

The owner asked for the wordmark to be bold, three-dimensional and themed to the
app icon, and asked for other AIs to be consulted before it was handed back.
Three independent research passes ran in parallel; this is what came back, and
what was decided.

**1. TV legibility guidance.** Broadcast and platform guidance does not ban
embossed type for a logo, but does warn that edging and shadows blur small type,
that the letter face must carry the shape, and that a logo's contrast should be
measured against the background directly behind it - 3:1 for large text is the
floor and 4.5:1 is the margin. It could not find a published pixel recipe for
shadows at 1080p, and suggested 1-2 px offset with 2-4 px blur as a *starting
point*, checked from the sofa. *Adopted:* the face is near-white (over 4.5:1
against the room), the depth is a separate accent, one compact shadow pair only,
a single 1 px rim light, and every offset is in design units so the extrusion is
6 px at 1080 and 3 px at 540 rather than a 1 px feature shrinking to half.
*Rejected:* a third shadow and an outline pass - their warning about stacking
edge treatments at similar offsets is exactly what makes 3D type muddy.

**2. What media apps actually do.** Plex, Netflix, Kodi and Disney+ all keep
their own mark flat, small, and subordinate to the section title; Apple TV,
Infuse and VLC show no persistent wordmark at all. *Adopted:* the band still ends
at the same hairline, the wordmark sits at the 96 px margin, and the section
titles below stay at H1 (60 px) so the content still leads. *Rejected:* "keep it
flat" - the owner asked for raised and bold, and this is a homebrew app whose
icon is already a metal plate with embossed letters; a flat mark would contradict
the icon it is supposed to match.

**3. How to draw it without shaders.** Offset copies of one glyph mask, back to
front: extrusion steps, a short colour ramp (dark at the back, lighter toward the
face), one shadow behind and a 1 px rim on the light side; keep the stack small,
measure complementary details in output pixels, and bake a fixed wordmark into a
texture when its per-frame blit count matters. *Adopted:* the offset stack and
the colour ramp, 12 passes (2 shadow, 6 extrusion, 1 highlight, 2 face, 1
under-rim), which is about 190 glyph blits per frame on the five screens that
carry the header. *Not yet adopted:* baking to a texture - it needs a render
target the software renderer may not support here, and the cost has not been
measured on the console, so it is the next step if the log says it matters.

**The result.** `raised()` draws ULTIMATE tracked in the icon's LED blue above
PS4 MEDIA PLAYER in raised steel, with a blue light bar under it and the band
hairline at y=140. Judged at 2x zoom at both 1080 and 540: the extrusion reads as
depth at both sizes, the rim light survives at 540, and the face alone still
carries the word if the depth is ignored - which is the test the legibility
guidance asked for.

## The v151 pass: lettering craft, not type set in caps

Four research passes ran for this one, and between them they found two things
wrong with v150 that I could not see by looking.

**1. Construction and spacing.** The craft rule is that a wordmark is fixed
lettering: its spacing is tuned for that exact string, and the negative spaces
are what get balanced, not the measured gaps. Display caps want roughly 0 to
+0.02 em tracking, tighter than body; the diagonal and open pairs (P-S, S-4,
L-A, Y-E) are the ones that need closing, while M-E is straight to straight and
needs nothing. **Adopted:** a 16-value per-pair table for `PS4 MEDIA PLAYER`,
replacing uniform tracking.

**2. Weight.** Real bold is a heavier *drawing*, and the standard failure of
faking it is uniform thickening that clogs counters and doubles every edge. A
usable approximation on a glyph mask is a dilation. **Adopted:** horizontal
offsets only (`BRAND_BOLD`), because that adds weight to vertical stems - which
is where bold lives - and leaves horizontals light, the way a bold cut does.
What v150 had was two copies at one offset: the doubled image the references
warn about.

**3. The testing method.** Judge the mark at its real pixel size, then squint,
blur, and thumbnail it; if it survives only when zoomed, it does not survive.
**Adopted:** every check below is done on the rendered frame at 1080 and at 540,
at 1x and at 2x, never on a large master.

**4. Building it in code.** A fixed string wants a per-pair kern lookup rather
than a font-wide system, and a real steel face wants a mask buffer: rasterise
the glyphs once, paint a vertical ramp clipped by the mask, and take
`M & ~M_up` for the top bevel. That is the one thing held back - it needs a bake
step and a texture, and the current path draws straight to the renderer.

### The measurement that tuned it

The render is thresholded at 150/255, the word band is scanned column by column,
letters are grouped by runs of covered columns, and the empty runs between them
are the gaps. v150 measured:

```
P-S 3   S-4 2   [space 18]   M-E 8  E-D 7  D-I 5  I-A 5   [space 17]
P-L 5   L-A 1   A-Y 1   Y-E 4   E-R 7
```

`L-A` and `A-Y` at 1 px are letters touching at 60 px type - a real fault. v151
after three tuning passes:

```
P-S 3   S-4 3   [space 18]   M-E 6  E-D 5  D-I 5  I-A 5   [space 17]
P-L 5   L-A 3   A-Y 3   Y-E 6   E-R 6
```

Diagonals sit at 3, straight pairs at 5-6, the two word spaces at 17-18. That
is the rhythm: tighter where the shapes nest, even where they do not.

**Also changed:** the cast shadows were 10 px away at 160/80 alpha, which reads
as a sticker hovering over the plate; they are now 2 px and 5 px at 110/60, so
the word sits on the surface.

**Held back, deliberately:** a true five-stop steel ramp in the letter face and
one custom-drawn numeral `4`. Both need the mask buffer above; both are the next
craft step, not something this version claims.

## The v152 pass: which line leads

The owner's line was "the ultimate is not emphasized enough in the design scheme".
That is a hierarchy question, and hierarchy has numbers.

**What the research says.** 1.0-1.2x between two lines reads as two competing
brands; about 1.5x is a clear hierarchy; 2x or more is emphatic, and the large
line is the mark. Emphasis is carried by size first, weight second, tracking
third, colour last - and using all four at once shouts. A descriptor under a
larger name takes roughly 0.4-0.5x the lead size, open tracking (about +0.06 em),
and a quieter colour that still clears 4.5:1. The tracking inversion matters:
large type wants to be set tight, small caps want to be set open, and inverting
that is how a lockup goes soft.

**What v151 had.** It was inverted. `ULTIMATE` was a 20 px letterspaced caption
above a 60 px `PS4 MEDIA PLAYER` - a 0.33x relationship, in the wrong direction,
which is exactly the "name under its own descriptor" failure this research names.

**What v152 is.** `ULTIMATE` at 60 px, raised steel, dilated, tracking +4;
`PS4 MEDIA PLAYER` at 24 px, ice blue `{128,170,214}`, tracking +7. That is 2.5x,
0.4x for the descriptor, both levers pulling the same way. The LED bar sits under
the descriptor at y=116 and the band hairline closes at 140; the block starts at
y=14 so it is optically centered rather than hugging the top edge.

**The two checks that decide it.** Cover the descriptor: the lead line alone must
still say whose app it is. Cover the lead: if the descriptor alone reads as a
logo, the hierarchy is not doing its job.

## The masthead on the last two screens, v153

Archive and Files were the last screens still drawn by the pre-redesign plaque
chrome. Putting the lockup on them was not a matter of calling `app_header()` in
the old draw functions: both were authored at absolute 1920 coordinates with
helpers (`label_at`, `text_ds`, `slab`, `rail_row`) that the redesigned layer had
already replaced, so neither could scale to the 960x540 floor. They were rebuilt
instead as `ui_app_archive()` and `ui_app_files()`, on the same `begin()` /
`ui_shell()` / `app_header()` / `spine()` skeleton as the other four screens.
The old code, and the eleven helpers only it used, was deleted.

**The one layout decision that mattered.** The archive's four chapters used to
live on the left, in the column the rail occupies. In the new shell that column
is the app's own navigation - HOME through SETTINGS - so the chapters moved into
the stage as four tabs, each with its number, its name and what it holds. A page
whose navigation takes the app's navigation away is a page the rail cannot
escape from; the tabs keep both, and Up/Down still walk them.

**Prose needs a measure that is measured.** The chapter bodies wrap against the
face's real advances at 1120 design units, with 1.4 leading rather than 1.5, so
the longest chapter (THE ARCHIVE, nine lines) still clears the key line at the
bottom of the stage without scrolling. A page that has to scroll was not edited -
the old rule, kept.

## What the PS4 homebrew field has already built (survey, 2026-11-26)

The earlier sections compare commercial players. This one asks the narrower
question the owner asked: what has *this platform's own homebrew* already done,
so we are not inventing a convention that already exists or contradicting one
that works.

| project | stack | what its UI settled on |
|---|---|---|
| **GMCA** (Plex/Jellyfin/Emby/Stremio client, also on PS4) | native | Home mirrors the server: Continue Watching first, then hubs. Libraries in a **sidebar**. **Per-server accent colour** - Plex amber, Jellyfin cyan, Emby green, Stremio violet. |
| **Stremio PS4** | C++17, Piglet GLES2, precompiled "swordfish" shaders | Screens: sign-in, home, search, library, settings, details, player. Ships `docs/DESIGN.md` with **theme tokens and shared components** - a design system, on the console. |
| **Moonlight PS4 1.4** | native | "Side panel, a clear selection, actual button images, text that has room to breathe." Its own notes admit the overlays use a fixed dark palette that does not follow the theme, and that host checks cover 1080/720/480 while appearance and cost on the console are still unvalidated. |
| **omarchy-ps4 (fpkg UI prototype)** | native | "The wide console composition: one large workflow area on the left and truthful system-check cards on the right. **There is no persistent footer bar.** D-pad moves focus, Cross confirms, Circle returns, Options opens Appearance." |
| **PS4 IPTV Player** | SDL2 + `libSceAvPlayer` | SDL2 UI, pad-only navigation, system keyboard with a drawn fallback, favourites that persist under `/data`. |
| **PS4 Player / PS4 Player 3D** (Lapy) | Unity | The plain counter-example: a Unity scene with a file list, no shell. |
| **ItemzFlow** | native | Home-menu replacement: cover art, custom themes - the closest thing to a first-party look on the platform. |
| **libsceutil** | liborbisrender + **ImGui** | The default path most homebrew takes: ImGui's stock widgets. |

**The convergence, which is worth stating plainly.** Four independent PS4
projects arrived at the same three things we did: a **left rail** for places, a
**selection state that is a filled shape** rather than an underline, and a
**per-section accent colour** (GMCA even maps accent to source). Nobody puts a
logo in the middle of home. That is now four species of evidence for the v147
decision - the commercial families, the published 10-foot guidance, four
homebrew projects, and the owner's own read.

**Where we differ, deliberately.** (1) We keep a **persistent foot line**;
omarchy's prototype drops it, and so do the streaming apps - but those hide the
controller, and this app's whole surface is a DualShock, so the key line earns
its 40 px. (2) We set the product name as **raised steel lettering**; every
other project uses flat type or a downloaded image, and no guideline forbids an
embossed logo, only an illegible one. (3) We have an **Archive** screen: a
documentation page inside the player. No other project in this table documents
itself on the console, which is why it had no precedent to borrow a layout from
and became four tabs in the stage.

**What the survey changes.** Nothing in the shell. One thing in the review
habit: GMCA's per-source accent, Moonlight's admission that its overlays drifted
off the theme, and our own six versions of Archive and Files on old chrome are
the same failure at three scales - a theme that is applied screen by screen
drifts. That is now a playbook (`docs/skills/ui-set-consistency.md`) rather than
a resolution.
