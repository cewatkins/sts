// Disassembled/portable helper routines ported from STS reverse engineering
#pragma once
#include <stdint.h>

// Trim leading/trailing ASCII space and tabs inside an LPSTR
// Returns new length (0..255). Modifies buffer in place.
int lpstr_trim(uint8_t *lp);

// Check if decimal code appears in an LPSTR containing space-separated integers
// e.g., LPSTR "3 6 9" contains code 6 -> 1
int lpstr_contains_code(uint8_t *lp, int code);

// Parse a C-string list of decimal integers into a bitmask (bits 0..31)
// Returns count of parsed integers; bitmap_out is set accordingly.
int parse_decimal_list_to_bitmap_cstr(const char *s, uint32_t *bitmap_out);

// Clamp to [lo, hi]
int clamp32(int v, int lo, int hi);

// Increment counter by delta, wrap when exceeding threshold (exclusive)
// Returns 1 if wrapped, 0 otherwise. Counter updated in place.
int increment_counter_with_threshold(int *counter, int delta, int threshold);

// Render a simple status line via ports backend: "label: value"
struct Port;
void render_status_line(struct Port *port, const char *label, int value);

// Copy LPSTR into a C string buffer (NUL-terminated). Returns 1 on success.
int lpstr_to_cstr(const uint8_t *lp, char *dst, int dstcap);

// Build LPSTR from a C string. Returns 1 on success.
int cstr_to_lpstr(const char *src, uint8_t *lp);

// Find first decimal value in LPSTR, returning 1 if found and writing to *out.
int lpstr_find_first_decimal(const uint8_t *lp, int *out);
