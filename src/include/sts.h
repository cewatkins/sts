// Portable scaffold for the STS chat system reimplementation
#pragma once

#include <stdint.h>
#include <stddef.h>

// Length-prefixed string (LPSTR) helpers operate on byte buffers where
// the first byte is the length and the following bytes are the content.

// Returns 1 if any decimal token in the LPSTR equals `target`, else 0.
int lpstr_contains_decimal_equal_to(const uint8_t *lp, unsigned target);

// Copies up to 0xFF bytes (plus the length byte) from `src` LPSTR into `dst`.
// Returns 1 on success, 0 if `dst_capacity` is insufficient or arguments invalid.
int lpstr_copy_to_stackbuf_ff(const uint8_t *src, uint8_t *dst, size_t dst_capacity);

// Builds a decimal representation of `value`, left-padded to `width` using `pad`,
// into `dst` as an LPSTR. `max_len` caps the content length (not including the length byte).
void lpstr_build_with_padding(uint8_t max_len, uint8_t *dst, int value, unsigned width, char pad);

// Portable model of a chat record used in UI validation.
typedef struct ChatRecord
{
    // Observed LPSTR at +0xF8 (from reverse engineering): store as an LPSTR buffer here.
    uint8_t lpstr_f8[256];

    // Observed integer limit at +0x32.
    int limit32;

    // Observed override code at +0x152 (>= 0 enables special-case allow when equal to the requested code).
    int overrideCode;
} ChatRecord;

// Portable model of a session context; fields aligned conceptually with offsets seen in the binary.
typedef struct Session
{
    // Tables analogous to the three LPSTR lists checked for decimal equality.
    uint8_t table1[256];
    uint8_t table2[256];
    uint8_t table3[256];

    // Alternate buffer used when the three tables do not match; corresponds to copy-to-stack buffer source.
    uint8_t altBuf[256];

    // Numeric decision parameters analogous to param_3/4/6 and a per-session limit byte.
    unsigned param3;
    unsigned param4;
    unsigned param6;
    uint8_t limitByte; // analogous to *(byte *)(*param_7 + 0x33da)

    // Session flags/counters derived from analysis of 4bb1:2157 and 4bb1:2442.
    int counter;        // +0x4c0c
    int limit;          // +0x4c0e
    unsigned threshold; // +0x4be9
    uint8_t alertFlag;  // +0x4c66
    uint8_t activeFlag; // +0x4ad6 (conceptual)
} Session;

// UI: Is action allowed for a given record?
int ui_is_action_allowed_for_record(const ChatRecord *rec, int count, int code);

// UI: Is action allowed for a given session?
int ui_is_action_allowed_for_session(const Session *sess, unsigned code);

// Session helpers (portable stubs)
struct Port; // forward decl
void session_init_and_show_counter(Session *sess, struct Port *port);
void session_check_and_render_counter(Session *sess, struct Port *port);
