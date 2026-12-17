# PS4 homebrew skills - thirty-nine procedures

## What these are

Thirty-eight skill files for building software for a jailbroken PlayStation 4 with
the OpenOrbis toolchain. Each one is a procedure, not a rule: a short document that
says what to do, in what order, and which failure you are likely to hit. They were
written against a real project (a browser shell and a media player) and most of
their numbers are measurements taken on a PS4 Pro running 12.52 with GoldHEN
v2.4b18.14, or from another project's console run, marked as such.

Where a skill and a project's own rules disagree, **the project's rules win**.

## Two tiers, and you are holding one of them

Thirty-nine skills are held at account level; thirty-nine playbooks are in this
tree; nineteen names are in both and **twenty exist only in the account**. That
is not a filing detail — seven of the fifteen are the entire procedure for
making a visualizer look, which is the most graphical job here. `ACCOUNT-SKILLS.md`
registers all thirty-nine with the tier that holds each, and `LOOK-BRIEF.md`
hands the look job over with its nine skills in load order. If you are reading a
checkout and a document names a skill you cannot find in `docs/skills/`, it is in
that table: account tier, not missing.

## Learning the trade, or looking up a job

Two different readers, two different doors, and they are not interchangeable.

- **Learning it.** Read [`TRADE.md`](TRADE.md). It is the spine: the whole trade in
  a paragraph, five abilities in dependency order, ten failures that produced the
  rules, five exercises, and a four-part exam someone else can administer. Start
  there and come back here when you need a procedure.
- **Looking it up.** Three playbooks carry most of the first week: `task-tiering`
  (how much this job deserves), `ps4-console-loop` (how anything reaches the
  console and comes back as evidence), and `hardware-test-log` (what you are
  allowed to say afterwards). Everything else is reachable from those three.

## How to use them

Drop them in `docs/skills/` at the root of your checkout:

    mkdir -p docs/skills
    unzip ps4-skills.zip

Then, before starting a job, read the skill that names it:

| Job | Skill |
|---|---|
| a system function you have never called | ps4-sdk-api-surface |
| showing a web page from an app | ps4-web-browser-dialog |
| building or shipping a .pkg | ps4-pkg-build |
| a build failure, a Corrupted Data install | ps4-pkg-build |
| anything on the console | ps4-console-loop |
| how much this task deserves, before anything else | task-tiering |
| what the person is actually picturing | intent-to-concept |
| deciding whether work is acceptable, good, exceptional or transcendent | quality-bar |
| whether anyone would actually want it | felt-experience |
| specifying a feature before any code | feature-spec |
| one token set for colour, type, space, motion | design-system |
| writing or shipping a theme | theme-authoring |
| you are mid-work and it is going wrong | self-correction |
| comparing base PS4 and PS4 Pro | cross-model-testing |
| composing a new screen | ui-screen-authoring |
| drawing a native screen | ps4-screen-render |
| judging whether a screen looks right | ps4-screen-critique, ps4-look-review |
| what a result lets you claim, and whether a label is backed by code | crossing-gate |
| whether every screen is one designed set | ui-set-consistency, ps4-state-matrix |
| setting a name as lettering | ps4-wordmark-lettering, logotype-hierarchy |
| building a visualizer look | LOOK-BRIEF.md, then art-fundamentals, vis-art-layers, look-lighting, exposure-values, motion-phrasing, ps4-visualizer-music |
| judging a look before it ships | ps4-look-review, photosensitive-safe, fullscreen-osd |
| a memory bug in drawing code | ps4-host-sanitize |
| a console test, and what it lets you claim | hardware-test-log |
| something is wrong and the cause is unknown | ps4-fault-triage |
| getting back to a previous package | package-rollback |
| publishing a release without overclaiming | release-checklist |
| ending a round | round-closeout |
| proving every control on every screen works | control-walk |
| dialogs, on-screen keyboard, notifications | ps4-dialogs-ime |
| networking, HTTPS, downloads | ps4-net-http-ssl |
| what the console's browser can render | ps4-web-engine-ceiling |
| where to write files, how to log | ps4-fs-paths |
| controller input | ps4-pad-input |
| installing packages, home-screen entries | ps4-app-install-tiles |
| video and audio playback | ps4-audio-video-decode |
| GPU work through Piglet | ps4-gpu-piglet |
| PS4 Linux kernels | ps4-linux-build |
| handing work to another agent | agent-brief |

The set is one system, not a pile: `docs/SKILLS-COVERAGE.md` holds the six
segments, the order a round loads them, the hand-offs between them, and the four
questions a new skill has to pass to be admitted here at all.

## How to read one

Every skill marks what it knows: a claim that was run on hardware is stated as
measured, with the firmware and the figure; anything borrowed from another
project says so; anything unproven says `assumed`. Trust the first, check the
second, and do not quote the third as fact.

## Contents

    docs/skills/*.md    thirty-nine skill files, YAML frontmatter with name and description
    all-skills.md       generated: the same set in one file, in load order (`make skills`)
    README.md           this file
    ../TRADE.md         the teaching artefact: spine, lessons, museum, exam
    ../REBUILD.md       from nothing to a gated package, and what proves it

`all-skills.md` is generated, never edited. `make check` fails when it is stale,
when a playbook is missing its *Where this hands off* section, or when the count
moves without these documents moving (`tools/check-skills.py`).
