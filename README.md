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
# or (DDial alias; defaults to port 1978)
export STS_PORT=ddial://127.0.0.1
export STS_PORT=ddial://127.0.0.1:1978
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

- Local interactive commands (not sent to remote):
  - `/quit` or `/exit` — cleanly exit the client

### Allow-all mode

To bypass application-level validation checks and allow all operations:

```sh
export STS_ALLOW_ALL=1
```

This forces `ui_is_action_allowed_for_record` and `ui_is_action_allowed_for_session` to return true.
