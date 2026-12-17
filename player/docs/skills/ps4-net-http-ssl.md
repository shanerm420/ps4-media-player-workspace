---
name: ps4-net-http-ssl
description: Bring up networking, HTTPS, and a local HTTP server on PS4 in the order that works: sceNet/sceNetCtl, pool, sceSslInit, sceHttpInit with a real pool id, templates and range requests - plus the user agent the console's own browser sends and how to find the LAN address a sandboxed browser will accept.
---

# The network stack, in the order it must be brought up

## Initialisation

```c
sceNetInit(...);                      /* libSceNet */
sceNetCtlInit();                      /* libSceNetCtl — separate library, separate module */
int pool = sceNetPoolCreate("orbisbrowse", poolSize, 0);
int ssl  = sceSslInit(sslPoolSize);   /* bytes, not an id */
int http = sceHttpInit(pool, httpPoolSize);
```

- **`sceHttpInit` must be given the id `sceNetPoolCreate` returned.** A made-up
  or `-1` pool id returns a `0x8043…` code and every later HTTP call fails with a
  different error, which sends you looking in the wrong place.
- `sceSslInit(size_t poolSize)` takes bytes. It must succeed before any `https`
  template is created.
- Nothing in this stack works before the console has an address; poll
  `sceNetCtlGetInfo(14)` (IP address) rather than assuming the network is up
  because the app started.

## The console's address, for anything sandboxed

```c
sceNetCtlInit();
OrbisNetCtlInfo info;  /* memset first */
sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS /* 14 */, &info);
/* info.ip_address is a string; "0.0.0.0" means not connected yet */
```

A local daemon binds `0.0.0.0` and should be *reached* at this address, not at
`127.0.0.1`: the system browser is sandboxed and may refuse loopback. Log which
address was chosen.

## Template → connection → request → read

```c
int tmpl = sceHttpCreateTemplate(userAgent, 1 /* HTTP/1.1 */, 1 /* auto proxy */);
int conn = sceHttpCreateConnectionWithURL(tmpl, url, true /* keepalive */);
int req  = sceHttpCreateRequest(conn, ORBIS_METHOD_GET, path, 0);
sceHttpAddRequestHeader(req, "Range", "bytes=0-0", ORBIS_HTTP_ADDREQ_FLAG_ADD);
sceHttpSendRequest(req, NULL, 0);
sceHttpGetResponseContentLength(req, &len);
sceHttpReadData(req, buf, want);
```

Close in reverse order — `DeleteRequest`, `DeleteConnection`, `DeleteTemplate` —
or the pool leaks and a later job fails with no obvious cause.

## Range requests are the whole download engine

A multi-connection download is only faster if the server honours `Range`:

1. Probe once: `Range: bytes=0-0`, read `Content-Range` from the response headers.
   No `Content-Range` → single connection, and splitting the file will corrupt it.
2. Split only above a floor (this project uses 256 KB) and cap the segments.
3. Each segment is its own connection and its own request with its own `Range`.
4. A `206` is a range; a `200` to a ranged request means the server ignored it —
   treat the body as the whole file, not as the segment.

## The user agent decides what you get served

The console's own browser sends, on 8.00 and later:

```
Mozilla/5.0 (PlayStation; PlayStation 4/8.52) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/12.0 Safari/605.1.15
```

and from 10.00 the same with `Version/15.4`. Before 8.00 it was
`Mozilla/5.0 (PlayStation 4<ver> AppleWebKit/<ver> (KHTML, like Gecko)`.

Sending the browser's own string makes servers serve the modern page; a default
client string gets the legacy or mobile path. Set it on the template, once.

## Timeouts

Set connect and receive timeouts on the template (or the request). Without them a
dead mirror stalls a job forever and the UI shows a progress bar that never
moves. A timeout is an error code you can log, not a hang.

## What fails, and what it looks like

| symptom | cause |
|---|---|
| every call returns `0x8043…` | `sceHttpInit` got a bad pool id |
| `https` template creation fails | `sceSslInit` not called, or called with 0 |
| connect succeeds, read returns 0 forever | no timeout, dead peer |
| file corrupt after a "fast" download | server ignored `Range`; the 200 body was written as a segment |
| server serves a legacy page | user-agent is your client's, not the browser's |
| works for hours then every new request fails | ids leaked: templates/connections/requests not deleted |

## Boundary

Sockets belong to the foreground app. After a suspend the stack can be there and
still not carry traffic — treat the first failure after resume as "network needs
re-initialising", not as "the mirror is down". This project has not measured a
suspend/resume on hardware, so that line is **assumed**.

## Where this hands off

- **From:** `ps4-sdk-api-surface` — the network, SSL and HTTP entry points.
- **To:** `ps4-console-loop` — the first real response is the only proof the stack is up.
- **The join:** the init order skipped (`sceNet` → `sceNetCtl` → pool → `sceSslInit` → `sceHttpInit` with a real pool id), which fails at the first HTTPS request with a code that looks like a network fault.
- **Stop:** one 200 response with a real body. Then stop and record the user agent the console's own browser sends.
