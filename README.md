# STS Chat System (Reverse-Engineered) — Portable C Scaffold

## Overview

- Goal: Produce a portable C reimplementation of the original DOS/4GW (LE) binary, suitable for building a Linux binary with generic ports. Copy protection and hardware checks are intentionally omitted or stubbed.
- This scaffold codifies behaviors inferred from reverse engineering (via Ghidra) and provides clean, testable C functions for LPSTR handling, UI validation, and session helpers.

## Design Notes

- DOSBox-style linear mapping: for seg:off addresses, linear = (seg << 4) + off. Recorded in Ghidra beads for cross-tool correlation.
- LPSTR = length-prefixed string: first byte is the length; following bytes are content.
- Hardware/protection: Abstracted out; provide hooks for future emulation.

## Build

```sh
cd src
make
./sts-linux
```

## Files

- src/include/sts.h: Common types, structs, and function prototypes.
- src/include/ports.h: Generic ports abstraction and stdio backend declarations.
- src/lpstr.c: LPSTR utilities (contains-decimal-equal, copy-to-buffer, build-with-padding).
- src/ui_validation.c: UI validation logic (record/session checks) reconstructed as portable code.
- src/session.c: Session helpers (init, render counter) with portable stubs for alerts/draw.
- src/ports_stdio.c: stdio backend implementing the generic ports interface.
- src/main.c: Tiny harness demonstrating functionality.
- src/Makefile: Build configuration.

## Notes

- This is an evolving scaffold; functions will be expanded as more behaviors are documented.
- Where offsets were observed (e.g., +0xf8, +0x32, +0x152), they are represented as named fields in structs.
- Ports: All user-visible I/O should route through the ports abstraction; default backend is stdio. Future backends can implement TCP sockets or pseudo-TTY devices for Linux.

### Ports usage

- Select backend via environment variable:

```sh
export STS_PORT=stdio
# or
export STS_PORT=tcp://127.0.0.1:2323
# or
export STS_PORT=telnet://127.0.0.1:23
# or (legacy protocol alias; defaults to port 1978)
export STS_PORT=ddial://127.0.0.1
export STS_PORT=ddial://127.0.0.1:1978

```

- Shorthand without a scheme is supported and defaults to telnet:

```sh
export STS_PORT=localhost:1982  # treated as telnet://localhost:1982
```

- If unset or invalid, the scaffold falls back to stdio.

### Client mode and startup commands

- Enable client bridge mode (suppresses demos and bridges stdin <-> port):

```sh
export STS_CLIENT=1
```

- Auto-send initialization commands right after connect (split by ';' or newlines):

```sh
export STS_INIT='PROTOCOL ON;LOGIN user;PASSWORD secret'
```

- Special tokens in STS_INIT:
  - `<CR>`, `<LF>`, `\r`, or `\n` send an empty line (bare CRLF). Useful to trigger DDial banners or prompts.

- Local interactive commands (not sent to remote):
  - `/quit` or `/exit` — cleanly exit the client
  - `/connect <spec>` — reconnect to a new endpoint (e.g., `localhost:1982`, `telnet://host:port`, `ddial://host[:port]`, or `stdio`)
  - `/reconnect` — reconnect to the last endpoint
  - `/file <path>` — send the contents of a local file line-by-line
  - `/links` — list loaded link endpoints; `/link <index>` — connect by index
  - `/loadlinks <path>` — load endpoints from a file

- Optional protocol auto-replies:

```sh
export STS_PROTOCOL=1   # enable simple auto-replies (e.g., PING -> PONG)
```

You can also toggle at runtime: `/proto on` or `/proto off`.

### Connection retry / wait

If your target isn’t up yet, you can tell the client to wait and retry connecting:

```sh
export STS_WAIT=1           # enable retry loop (default interval 1000ms)
export STS_RETRY_MS=2000    # override retry interval in milliseconds
export STS_RETRY_MAX=0      # 0 = infinite retries; otherwise a positive attempt count
```

These settings also apply to `/connect` and `/reconnect`.

### Sending files

- Use `/file <path>` in client mode to send a local text file line-by-line to the remote. Each line is sent as a separate message (with CRLF for telnet backends).
- Optional delay between lines:

```sh
export STS_FILE_DELAY_MS=50   # 50ms between lines
```

This can help avoid flooding remote services that expect pacing.

### Loading endpoints from a file

- Set `STS_LINKS=/path/to/links.txt` to auto-load at startup, or use `/loadlinks <path>` during the session.
- File format accepts either of the following per line (comments with `#` or `;` are ignored):
  - `host port [label]`  → treated as `telnet://host:port`
  - `spec [label]`       → `spec` can be `telnet://...`, `ddial://...`, or `host:port`
- Then use `/links` to list and `/link <index>` to connect.

### Telnet EOL and poke knobs (legacy interop)

Some legacy DDial endpoints behave oddly around Telnet NVT end-of-line and first-byte timing. You can tweak framing:

```sh
export STS_EOL=crlf    # default
# or: crnul | cr | crcr
export STS_POKE=off    # default
# or: nul | nop

Optional delay before poke:

```sh
export STS_POKE_DELAY_MS=100  # milliseconds before sending NUL/NOP
```

This helps with endpoints that only process a CR when a subsequent byte arrives shortly after.

These modify the Telnet backend’s outbound framing and add an optional follow-up byte (NUL or Telnet NOP) to “unstick” lines.

### Charset conversion (CP437 ↔ UTF‑8)

Some legacy systems speak OEM CP437 (box‑drawing, smileys). Enable transparent conversion in the Telnet backend:

```sh
export STS_CHARSET=cp437   # converts incoming CP437 -> UTF‑8 and outgoing UTF‑8 -> CP437
```

Default is UTF‑8 passthrough when unset. Conversion uses iconv (usually provided by glibc on Linux). If your platform needs it, link with `-liconv`.

### Filter system/broadcast lines

Suppress noisy server notices/broadcasts on receive using a simple heuristic:

```sh
export STS_FILTER_SYSTEM=1
```

This hides lines that look like server/system notices (e.g., starting with `***`, `Broadcast`, `[SYS]`, `SERVER:`). Disable or omit the variable to show everything.

### Allow-all mode

To bypass application-level validation checks and allow all operations:

```sh
export STS_ALLOW_ALL=1
```

This forces `ui_is_action_allowed_for_record` and `ui_is_action_allowed_for_session` to return true.

### Multi-port round‑robin connect

You can provide a comma‑separated list of endpoints to try sequentially. On failures and `/reconnect`, the client advances to the next spec automatically.

```sh
export STS_PORT_LIST="telnet://host:3333,telnet://host:3334,telnet://host:9000,telnet://host:9001"
export STS_WAIT=1          # optional: keep trying
export STS_RETRY_MS=2000   # retry interval when cycling
./sts-linux
```

If `STS_PORT` is unset, the first entry in `STS_PORT_LIST` becomes the initial target.

## BBS Server Mode

The STS binary can also run as a multi-protocol BBS (Bulletin Board System) server:

```sh
export STS_BBS_SERVER=1
export STS_BBS_PORT=8888
export STS_DEFAULT_PROTOCOL=telnet
./sts-linux
```

This starts a BBS server on port 8888 accepting telnet connections. Users can connect with:

```sh
telnet localhost 8888
```

Available BBS commands include:
- `/H` - Help and command reference
- `/TIME`, `/DATE` - Time and date information
- `/WHO` - List online users
- `/STATS` - System statistics
- `/FORTUNE`, `/JOKE` - Entertainment
- `/FILES` - File listings
- `/CHAT`, `/MSG` - Communication features
- And many more...

The BBS server supports multiple concurrent connections and provides a complete user experience with channel-based architecture.
