# After the player: keep this one, then add a browser to the same package

Owner's instruction, 2026-11-27, recorded here so it is not lost and not acted on
early:

> when we finish perfecting the media player I want to work on preserving it as is
> and then taking the same package and adding a web browser to it. make these
> notes and keep them that way when we get done with this build we can start on
> that part of it.

Two separate jobs, in this order. Neither starts until the player is called
finished by the owner.

## 1. Preserve the player exactly as it is

The point is a known-good copy that cannot be changed by accident while the
browser work happens.

- Tag the tree at the last player build and archive the package with its MD5 and
  its `BUILD_ID` source hash next to it. The build id, never the MD5, is what
  proves which source the binary came from (packages are not byte-reproducible).
- Copy the tree to its own folder with its own `AGENTS.md` and manifest (rule
  G10): a new project inherits the rules and the evidence standard, not the
  old project's state.
- The player keeps its version line frozen. A bug found later is fixed in the
  player tree and the archive is re-cut; it is never fixed inside the browser
  tree.

## 2. Add a web browser to the same package

Same application, same home screen, one more place on the rail. Not a second
package, and not a separate launcher.

Two routes exist on this console and both have been written down in this
project's skills:

- **Hand the URL to the system Internet Browser.** Smallest possible change: a
  call that opens Sony's own browser on a URL. Fewest moving parts, and the
  rendering engine is the one the console already ships.
- **Host the page in an in-app browser dialog.** A caller-sized window inside
  our own frame, with the page's own process behind it. More control, more
  surface: the parameter block is fixed-size and its check value is derived from
  its own address, which is exactly the kind of thing that has to be verified on
  hardware rather than guessed.

Facts already established that shape the work:

- The console's WebKit is old and has no developer tools. What it renders is
  what a page gets; anything that has to be diagnosed has to be written into the
  page itself (visible text, a beacon, a request the server can read).
- Networking on this console needs its own bring-up order (net, netctl, pool,
  SSL, HTTP) - it is not a socket call away.
- The browser button is never a reason to weaken the pad scheme, the chrome or
  the Circle rule. Circle backs out of the page, then the section, then Home.

## What "done" means for the browser

- A page loads from a typed or remembered URL, over the console's own network,
  inside the package that already plays music.
- A page that fails to load says why on screen, in words - not a blank window.
- The media player's own screens, keys and frame budget are unchanged when the
  browser is not open, proven by the same benchmark and the same log lines.

## Not decided yet, and deliberately

Which of the two routes ships. That is a console question: whichever one runs a
real page at a real size on this firmware is the answer, and the first job is a
package that tries the smaller one and logs what the console says.
