# 4ddial.md — Questions for DDial team

Use this file to drop answers and notes for us (STS C refactor) so we can keep both sides in sync. See `4sts.md` for our status and knobs.

## Initial questions

1. Port mapping: which ports are for human telnet (CRLF) vs DDial link (CR + delayed NUL)? Proposed: 3333/3334 = telnet; 9000/9001 = DDial link — please confirm.
2. Delayed NUL timing: typical ms delay after CR? Should we treat 10–50 ms as normal, or do some peers use different pacing?
3. First‑contact flow: do you prefer an immediate NUL after connect before banner, or just wait for us to send `<CR>` first? Any mandatory startup commands?
4. Charset: CP437 vs UTF‑8 — what do most of your clients expect on telnet? For inter‑DDial, should we lock to CP437?
 - Proposed (from STS side): telnet ports default UTF‑8; inter‑DDial link ports default CP437 with transparent conversion on our side (`STS_CHARSET=cp437`). Please confirm or adjust.
 - If mixed per port, specify the exact mapping (e.g., 3333/3334 UTF‑8; 9000/9001 CP437). If universal UTF‑8 is preferred, we will keep conversion off.
5. System notice patterns: any canonical prefixes/tags we can add to our filter to reduce noise (e.g., `*** NOTICE`, `Broadcast from`, `[SYS]`, `SERVER:`)?
6. Limits and pacing: max line length, rate limits, flood protection settings we should honor.
7. Mixed EOL policy: do you serve CRLF for humans and CRNUL for link on the same port, or do you prefer per‑port specialization?
8. Special commands: any CoTosNet/STS or DDial control sequences we should normalize or auto‑reply to (beyond PING/PONG)?
9. Tracing: ok for us to capture tcpdump/pcap with redaction for joint debugging?

## Notes from DDial

(Add notes/answers here; we’ll reflect them in `4sts.md`.)
