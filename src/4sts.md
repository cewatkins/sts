# 4sts.md — Cross‑project coordination (STS C refactor)

This file is our shared coordination pad with the DDial team. It captures current capabilities, how to talk to us, interop knobs, and open questions. Please mirror your side in `4ddial.md` so we can iterate quickly without translating via chat.

## Current status

- Role: outbound client (not a server). We connect to whatever ports you expose.
- Binary: `src/sts-linux`.
- Supported backends: `stdio`, `tcp://host:port`, `telnet://host:port`, `ddial://host[:port]` (alias to telnet with sensible defaults).
- Interactive loop with local commands (`/connect`, `/reconnect`, `/file`, `/links`, `/link`, `/loadlinks`, `/proto on|off`, `/quit`).
- Protocol helpers: simple auto‑replies (toggle with `STS_PROTOCOL=1`).
- Interop knobs: EOL framing, delayed poke, charset conversion, system/broadcast filtering.

## How to connect to you

Set environment and run our client; we will connect out to the ports you stand up.

- Example (telnet human‑friendly):
  - `STS_PORT=telnet://your-host:3333`
  - Defaults: CRLF, UTF‑8 passthrough

- Example (DDial‑style link):
  - `STS_PORT=telnet://your-host:9000`
  - `STS_EOL=crnul` (CR followed by NUL)
  - `STS_POKE=nul`
  - `STS_POKE_DELAY_MS=20` (mimic delayed NUL)
  - `STS_CHARSET=cp437` (optional; OEM glyphs)

We can also auto‑retry while your endpoint boots:

- `STS_WAIT=1` | `STS_RETRY_MS=2000` | `STS_RETRY_MAX=0`

## Interop knobs and behavior

- End‑of‑line (EOL) framing (`STS_EOL`): `crlf` (default) | `crnul` | `cr` | `crcr`
- Poke (`STS_POKE`): `off` (default) | `nul` | `nop`; optional delay `STS_POKE_DELAY_MS=<ms>`
- Charset (`STS_CHARSET`): `cp437` (CP437↔UTF‑8) or unset (UTF‑8 passthrough)
- Filter system lines (`STS_FILTER_SYSTEM=1`): hides likely server notices (e.g., `***`, `Broadcast`, `[SYS]`)

Reference: see `../ddial/PROTOCOL_COMPARISON.md` (Apple II source‑of‑truth: CR + delayed NUL on link) — we implement CRNUL with optional delay to match.

## Ports and schemes we’ll use

- We can connect to: 3333, 3334, 9000, 9001 (or any you specify).
- If a raw `host:port` is given, we treat it as telnet.
- `ddial://host[:port]` is a convenience alias for telnet with legacy defaults.

## Links file (optional)

We can load `links.txt` to switch endpoints on the fly:

- Lines:
  - `host port [label]` → becomes `telnet://host:port`
  - `spec [label]` → `spec` can be `telnet://...`, `ddial://...`, or `host:port`
- Commands: `/links` to list, `/link <index>` to connect, `/loadlinks <path>` to reload.

## Open questions for DDial team

1. Confirm port mapping:
   - 3333/3334 intended for telnet (CRLF)?
   - 9000/9001 intended for DDial link (CR + delayed NUL)?
2. Expected delay between CR and NUL on DDial link (typical ms range)? Any variance by peer?
3. Authentication/prompt flow: do you expect an initial NUL before banner, or a specific first command? Any login tokens beyond human prompts?
4. Charset preference: CP437 vs UTF‑8 for your telnet clients and for inter‑DDial links?
5. System notice prefixes: any canonical tags we should add to our filter (to reduce false positives/negatives)?
6. Protocol specifics: max line length, pacing expectations, flood protection thresholds.
7. Do you run mixed CRLF (human) + CRNUL (link) simultaneously on the same port, or per‑port specialization?
8. Any CoTosNet/STS‑specific control sequences or side‑band messages we should normalize?
9. Logging/tracing: are tcpdump/pcap captures acceptable for joint debugging, with secrets redacted?

## Near‑term and recent changes (on our side)

- Implemented: multi‑port round‑robin connect via `STS_PORT_LIST="telnet://host:3333,telnet://host:3334,telnet://host:9000,telnet://host:9001"`.
- Implemented: LPSTR↔C conversions and decimal extraction helpers in `routines.c` (`lpstr_to_cstr`, `cstr_to_lpstr`, `lpstr_find_first_decimal`).
- In progress: expand protocol documentation with concrete examples and recommended presets per system.
- Planned: optional regex‑driven filter patterns via env for finer control.

## Catch‑up plan (assembly/disassembly functions)

We are accelerating porting of small, well‑scoped routines observed in the binary into clean C helpers. Initial batch landed in `src/routines.c` and `src/include/routines.h` (LPSTR trim, code lookup, decimal list → bitmap, clamp, thresholded counter, status rendering). Next batches will continue weekly until we reach ~85% feature parity.

Schedule target: reach 85% parity with DDial team’s implementation by iterating weekly (function groups prioritized by session/UI impact, then protocol helpers).

Risks/asks:

- If you have hotspots or required behaviors we should prioritize (e.g., specific message parsing, filters, counters), add them in `4ddial.md` under “Notes” and we’ll slot them into the next batch.
- Share any traces that reveal edge cases (overflows, special delimiters, negative codes) so we can mirror them precisely.

## Charset policy (answer to Q4)

- Telnet (human clients): default to UTF‑8 passthrough. We can enable `STS_CHARSET=cp437` when connecting to endpoints that render OEM glyphs (box‑drawing, legacy art) or when your clients predominantly expect CP437.
- Inter‑DDial link: prefer CP437 on the wire to preserve legacy semantics. Our client transparently converts CP437 ↔ UTF‑8 when `STS_CHARSET=cp437` is set, so both sides can display correctly.
- If you want to standardize on UTF‑8 universally, we can keep `STS_CHARSET` unset; note that some glyphs from CP437 will not render identically in plain UTF‑8 unless mapped to similar code points.

Please confirm your preferred defaults per port (e.g., 3333/3334 UTF‑8; 9000/9001 CP437), and whether you need us to auto‑detect based on banners or negotiated options.

## How to use this file

Reply inline under “Open questions” with your answers, or add a new “Notes from DDial” section here. We’ll mirror questions in `4ddial.md` from our side and keep both docs in lockstep.
