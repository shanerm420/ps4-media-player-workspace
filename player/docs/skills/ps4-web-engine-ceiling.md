---
name: ps4-web-engine-ceiling
description: Know what the PS4's own WebKit can render before choosing the markup and JavaScript for a console UI - the user-agent per firmware, the browser's module set, the absence of devtools, and how to get an error out of a page you cannot inspect.
---

# The engine is Sony's, and you cannot see inside it

A PS4 "browser app" is a local HTTP server plus the console's built-in WebKit.
You do not ship an engine, cannot debug one, and cannot upgrade it. Everything
below is about aiming at the engine that is actually there.

## What it is, by firmware

The browser's user agent, from psdevwiki's per-firmware table:

- **Up to 7.55:** `Mozilla/5.0 (PlayStation 4<ver> AppleWebKit/<ver> (KHTML, like Gecko)`
  — WebKit 536.26 (≈ Safari 6 era) through 601.2 (≈ Safari 9). **Old.**
- **8.00 – 9.60:** `Mozilla/5.0 (PlayStation; PlayStation 4/<ver>) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/12.0 Safari/605.1.15` — ≈ **Safari 12**.
- **10.00 and later:** the same shape with `Version/15.4` — ≈ **Safari 15.4**.

So the range you must satisfy is Safari 12 (2018) to Safari 15.4 (2022). Design
for the bottom of it.

## What you may rely on at Safari 12 level

Fine: flexbox, CSS grid, custom properties, `calc()`, `position: sticky`,
`object-fit`, `fetch`, `Promise`, async/await, ES modules, `IntersectionObserver`,
`localStorage`, `history.pushState`, Web Animations, `backdrop-filter` (use it
sparingly — it is a per-frame blur on a GPU that is already the constraint).

Do not reach for: `:has()`, container queries, `subgrid`, `aspect-ratio`,
`:is()`/`:where()` beyond the simplest cases, ES2022 class fields, top-level
await, `Array.prototype.at`, `structuredClone`. These land between Safari 14 and
16 and are exactly the features that look free on a desktop browser and produce a
blank page on the console.

**Contract:** every page must render something meaningful with JavaScript
throwing on its second line. Static shell first, scripted behaviour on top.

## What the browser process is made of

From the Internet Browser's own module list: `libSceNet`, `libSceSsl`,
`libSceSystemService` (which gives it `psno:`/`psns:` navigation),
`libSceSysCore`, `libSceWebKit2`, and from 3.55 onward
`libSceWebBrowserInjectedBundle`. Consequences:

- `https` works, with the console's certificate store.
- `psno:` and `psns:` URLs are store/navigation schemes, not your app's.
- There is a native↔JS bridge in the browser (`WebBrowserInjectedBundle`, exported
  as `WKBundleInitialize`), but it is the *browser's* bridge for Sony's own pages.
  Nothing published lets a homebrew page call into it. Assume your page is a
  plain web page with no native API.

## No devtools, no console

There is no inspector, no console you can open, and no way to read a JS exception
from the page. Build the diagnostics into the page:

1. The shell page reports its own state to the daemon:
   `fetch('/api/diag', {method:'POST', body: JSON.stringify({stage, error})})`.
2. `window.onerror` and `unhandledrejection` post the same way — a blank screen
   then has a cause in the log instead of being a blank screen.
3. The page renders a visible fallback banner when its first `fetch` fails, so a
   daemon that died shows as a message rather than as white.
4. Wrap up: one page that lists what the engine supports
   (`CSS.supports(...)`, `navigator.userAgent`) and posts the result. Run it once
   per firmware and you have measured the engine instead of assuming it.

## Boundaries

- Feature support above is **inferred from the user agent and release dates**,
  not measured on a console in this project. The UA strings are from psdevwiki's
  table; the "Safari 12 / 15.4" equivalence is the standard reading of
  `AppleWebKit/605.1.15` + `Version/12.0`.
- WebGL in the browser is the console's own path. A homebrew GL context (Piglet)
  is a different thing entirely — do not carry a result from one to the other.
- No browser engine port exists for PS4 homebrew. Shipping Chromium or WebKit
  yourself is out of scope, and no amount of work makes it in scope.

## Where this hands off

- **From:** `ps4-web-browser-dialog` — a page needs somewhere to render before its markup matters.
- **To:** `ui-screen-authoring` — choosing markup and scripts for this engine constrains the screen that hosts it.
- **The join:** markup chosen for a modern browser, rendered by a WebKit with no devtools, so the failure is invisible and the page is simply blank.
- **Stop:** one page rendering with no console errors visible in the log. Then stop and record the user agent per firmware.
