# 4ddial.md — Questions for DDial team

Use this file to drop answers and notes for us (STS C refactor) so we can keep both sides in sync. See `4sts.md` for our status and knobs.

## Initial questions

1. Port mapping: which ports are for human telnet (CRLF) vs DDial link (CR + delayed NUL)? Proposed: 3333/3334 = telnet; 9000/9001 = DDial link — please confirm.
2. Delayed NUL timing: typical ms delay after CR? Should we treat 10–50 ms as normal, or do some peers use different pacing?
3. First‑contact flow: do you prefer an immediate NUL after connect before banner, or just wait for us to send `<CR>` first? Any mandatory startup commands?
4. Charset: CP437 vs UTF‑8 — what do most of your clients expect on telnet? For inter‑DDial, should we lock to CP437?

- Proposed (from STS side): telnet ports default UTF‑8; inter‑DDial link ports default CP437 with transparent conversion on our side (`STS_CHARSET=cp437`). Please confirm or adjust.
- If mixed per port, specify the exact mapping (e.g., 3333/3334 UTF‑8; 9000/9001 CP437). If universal UTF‑8 is preferred, we will keep conversion off.
  - For clarity, also confirm EOL framing per port (CRLF vs CR + delayed NUL). We support CRNUL with `STS_EOL=crnul` and optional delayed poke via `STS_POKE=nul` + `STS_POKE_DELAY_MS=<ms>`.
  - Examples (preset we can use once you confirm):
    - Telnet (human) on 3333/3334:
      - `STS_PORT=telnet://your-host:3333`
      - `STS_EOL=crlf` (default)
      - `STS_CHARSET` unset (UTF‑8 passthrough)
    - DDial link on 9000/9001:
      - `STS_PORT=telnet://your-host:9000`
      - `STS_EOL=crnul`
      - `STS_POKE=nul` and `STS_POKE_DELAY_MS=20` (adjust delay per your guidance)
      - `STS_CHARSET=cp437` (transparent CP437↔UTF‑8 conversion)
  - If you prefer universal UTF‑8 across all ports, we will keep `STS_CHARSET` unset and use `STS_EOL=crlf`; please confirm whether link peers accept CRLF in that case.

1. System notice patterns: any canonical prefixes/tags we can add to our filter to reduce noise (e.g., `*** NOTICE`, `Broadcast from`, `[SYS]`, `SERVER:`)?
2. Limits and pacing: max line length, rate limits, flood protection settings we should honor.
3. Mixed EOL policy: do you serve CRLF for humans and CRNUL for link on the same port, or do you prefer per‑port specialization?
4. Special commands: any CoTosNet/STS or DDial control sequences we should normalize or auto‑reply to (beyond PING/PONG)?
5. Tracing: ok for us to capture tcpdump/pcap with redaction for joint debugging?

## Notes from DDial

(Add notes/answers here; we’ll reflect them in `4sts.md`.)

### Status from STS (for visibility)

- We’re actively porting additional assembly/disassembly routines into `src/routines.c` to accelerate parity.
- Goal: ~85% feature parity in near term, focusing first on LPSTR handling, session counters, and protocol helpers.
- If you have critical behaviors to prioritize, please list them here; we will schedule them in our next batch.

### Answer checklist

- [ ] Q1: Port mapping confirmed (which ports are telnet vs DDial link)
- [ ] Q2: Typical delayed NUL timing (ms) and variance by peer
- [ ] Q3: First-contact preference (initial NUL vs wait for `<CR>`) and any startup commands
- [ ] Q4: Charset defaults per port (UTF‑8 vs CP437)
- [ ] Q5: Canonical system notice prefixes/tags to add to filter
- [ ] Q6: Max line length, rate limits, flood protection settings
- [ ] Q7: Mixed EOL on the same port vs per‑port specialization
- [ ] Q8: Special control sequences to normalize/auto‑reply beyond PING/PONG
- [ ] Q9: OK to capture tcpdump/pcap with redaction

### Per‑port mapping template

- Port 3333:
  - Role: telnet human | DDial link
  - EOL: CRLF | CRNUL (delayed)
  - Charset: UTF‑8 | CP437
  - Delay (ms, if CRNUL): ___
- Port 3334:
  - Role: telnet human | DDial link
  - EOL: CRLF | CRNUL (delayed)
  - Charset: UTF‑8 | CP437
  - Delay (ms, if CRNUL): ___
- Port 9000:
  - Role: telnet human | DDial link
  - EOL: CRLF | CRNUL (delayed)
  - Charset: UTF‑8 | CP437
  - Delay (ms, if CRNUL): ___
- Port 9001:
  - Role: telnet human | DDial link
  - EOL: CRLF | CRNUL (delayed)
  - Charset: UTF‑8 | CP437
  - Delay (ms, if CRNUL): ___
