# Protocols and Interop — DDial, CoTosNet/STS, Telnet

This document records practical differences between legacy DDial, CoTosNet/STS, and modern Telnet clients/servers, and shows how to configure the STS C client for maximum compatibility.

## Summary

- DDial (Apple II origin): link EOL is CR followed by a delayed NUL (CRNUL). Human terminals generally expect CRLF.
- Modern telnet: CRLF for human clients; NUL is typically ignored or consumed depending on stack.
- Charset: legacy systems often use CP437 (OEM). Modern terminals use UTF‑8.
- Our client supports both families: configurable EOL, optional delayed poke, and optional CP437↔UTF‑8 conversion.

## Line discipline and EOL

- DDial link (source‑of‑truth per Apple II binary):
  - Emits CR (0x0D), followed shortly by NUL (0x00).
  - The delay is meaningful; some peers process CR only once a subsequent byte arrives.
  - See `ddial/PROTOCOL_COMPARISON.md` for evidence and trace strategy.

- Telnet (human):
  - CRLF (0x0D 0x0A) expected by most terminal stacks.

### STS client knobs

- `STS_EOL`: `crlf` (default) | `crnul` | `cr` | `crcr`
- `STS_POKE`: `off` (default) | `nul` | `nop`
- `STS_POKE_DELAY_MS`: integer milliseconds (optional, typical 10–50ms for legacy pacing)

Recommended presets:

- Human telnet:
  - `STS_EOL=crlf`
  - `STS_POKE=off`

- DDial‑style link:
  - `STS_EOL=crnul`
  - `STS_POKE=nul`
  - `STS_POKE_DELAY_MS=20` (tune as needed)
  - `STS_CHARSET=cp437` (transparent CP437↔UTF‑8 conversion)

Examples per port (once DDial confirms):

- Telnet (human) on 3333/3334:
  - `STS_PORT=telnet://your-host:3333`
  - `STS_EOL=crlf`
  - `STS_CHARSET` unset (UTF‑8 passthrough)
- DDial link on 9000/9001:
  - `STS_PORT=telnet://your-host:9000`
  - `STS_EOL=crnul`
  - `STS_POKE=nul` and `STS_POKE_DELAY_MS=20`
  - `STS_CHARSET=cp437`

## Charset expectations

- DDial/legacy art: CP437 for glyphs and box‑drawing; many terminals render better when converted to UTF‑8.
- Telnet/human: UTF‑8 preferred; CP437 optional if a peer expects OEM codepage.

### STS client knob

- `STS_CHARSET=cp437`
  - Inbound: CP437 → UTF‑8
  - Outbound: UTF‑8 → CP437
  - Unset: UTF‑8 passthrough

## First‑contact and prompts

- Some legacy peers prefer to see a CR (or an immediate NUL) before emitting a banner/prompt.
- Our client can send an initial sequence via `STS_INIT`, where special tokens `<CR>`, `<LF>`, `\r`, `\n` emit an empty line.
- DDial‑style link can be “tickled” by NUL poke with `STS_POKE=nul` and optional `STS_POKE_DELAY_MS`.

## Mixed policy per port (proposal)

Pending confirmation from DDial team:

- 3333/3334 — telnet (human): UTF‑8 + CRLF
- 9000/9001 — inter‑DDial link: CP437 + CRNUL (with delayed NUL)

If a single port must serve both, keep CRLF for human clients and add tolerant handling of CRNUL on the link side. Our client already tolerates NUL on receive.

## Multi‑port and failover

- Use `STS_PORT_LIST` to cycle across multiple endpoints on failure or `/reconnect`:
  - `STS_PORT_LIST="telnet://host:3333,telnet://host:3334,telnet://host:9000,telnet://host:9001"`
  - Combine with `STS_WAIT=1` and `STS_RETRY_MS=2000` to keep trying while services start.

## Validation steps

1. Run with DDial preset and capture a short pcap/tcpdump:
   - Expect CR…(~10–50ms)…NUL on the wire toward DDial peers.
2. Switch to human telnet preset and verify banner and prompts render properly in UTF‑8.
3. Toggle `STS_CHARSET` on/off to confirm glyphs/box‑drawing render as expected in your terminal.

## Quick test matrix (env presets)

Human telnet (UTF‑8 + CRLF):

```sh
export STS_CLIENT=1
export STS_PORT=telnet://your-host:3333
export STS_PROTOCOL=0
export STS_FILTER_SYSTEM=0
./sts-linux
```

Alternate human port:

```sh
export STS_CLIENT=1
export STS_PORT=telnet://your-host:3334
./sts-linux
```

DDial link (CP437 + CRNUL + delayed NUL):

```sh
export STS_CLIENT=1
export STS_PORT=telnet://your-host:9000
export STS_CHARSET=cp437
export STS_EOL=crnul
export STS_POKE=nul
export STS_POKE_DELAY_MS=20
./sts-linux
```

Alternate link port:

```sh
export STS_CLIENT=1
export STS_PORT=telnet://your-host:9001
export STS_CHARSET=cp437
export STS_EOL=crnul
export STS_POKE=nul
export STS_POKE_DELAY_MS=20
./sts-linux
```

Failover across all four:

```sh
export STS_CLIENT=1
export STS_PORT_LIST="telnet://your-host:3333,telnet://your-host:3334,telnet://your-host:9000,telnet://your-host:9001"
export STS_WAIT=1
export STS_RETRY_MS=2000
./sts-linux
```

## Security

- Avoid committing credentials or tokens. If traces are shared, redact sensitive strings.

## References

- `../ddial/PROTOCOL_COMPARISON.md` — DDIAL Protocol Comparison and Compatibility Notes
- Legacy Apple II binary: 6502 disassembly and JACE telnet I/O traces

