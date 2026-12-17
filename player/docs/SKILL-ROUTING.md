# Which skill applies to which job

Written 2026-11-27 because the owner's question was not "are there skills" but
"are you looking them up when the task calls for one". A library nobody queries
is a library nobody has. `tools/skills-for.py` is the query: give it a task in
plain words and it returns the skills that answer it, best first.

```
python3 tools/skills-for.py "the package will not install"
python3 tools/skills-for.py --next          # the skills for the current next action
python3 tools/skills-for.py --audit         # the table below, tested against the router
```

`make check` runs the audit. A row here is a claim that a task routes to those
skills, and the router has to agree - so the table cannot drift away from the
index it describes. `tools/preflight.py` prints the routed skills for the next
action on every run, which is the point: the lookup happens before the work, not
after somebody remembers the library exists.

| task | skills the router must return |
|---|---|
| build and hand over a package | `ps4-pkg-build`, `build-proof`, `definition-of-done` |
| read a console log or decide the console has a fault | `ps4-console-loop`, `record-before-repair` |
| work out why something failed | `decision-making`, `root-cause-map`, `record-before-repair` |
| record a failure or retract a claim | `record-before-repair`, `follow-the-rules` |
| write, amend or retire a skill | `adapting-skills` |
| write a brief for another agent | `agent-brief` |
| build or rebuild a visualizer look | `vis-art-layers`, `art-fundamentals`, `look-lighting`, `exposure-values`, `motion-phrasing` |
| accept or reject a visualizer look | `ps4-look-review` |
| critique a screen | `ps4-screen-critique` |
| find a memory bug before the console sees it | `ps4-host-sanitize` |
| keep flashing inside the seizure limit | `photosensitive-safe` |
| put work on the GPU | `ps4-gpu-piglet` |
| find a directory the console will let us write | `ps4-fs-paths` |
| bring up networking or HTTPS | `ps4-net-http-ssl` |
| show system UI or the on-screen keyboard | `ps4-dialogs-ime` |
| play video or sound with the hardware decoder | `ps4-audio-video-decode` |
| prove every button on every screen works | `control-walk` |

## What the audit enforces

1. Every skill named in a row exists in the register or in `docs/skills/`.
2. The router returns each named skill for that task - a row the router does not
   reproduce is a false claim about the library and fails `make check`.
3. Every row matches at least one skill, so no task type is route-less.
