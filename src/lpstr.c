// LPSTR utilities: portable C versions inferred from reverse engineering
#include "include/sts.h"
#include <string.h>
static size_t s_strnlen(const char *s, size_t max)
{
    size_t i = 0;
    while (i < max && s[i] != '\0')
    {
        i++;
    }
    return i;
}
#include <ctype.h>
#include <stdio.h>

int lpstr_contains_decimal_equal_to(const uint8_t *lp, unsigned target)
{
    if (!lp)
        return 0;
    uint8_t len = lp[0];
    // Scan digit runs from index 1 up to len
    for (size_t i = 1; i <= len;)
    {
        if (i <= len && isdigit((unsigned char)lp[i]))
        {
            unsigned val = 0;
            // accumulate base-10 until non-digit or end
            while (i <= len && isdigit((unsigned char)lp[i]))
            {
                val = val * 10u + (unsigned)(lp[i] - '0');
                i++;
            }
            if (val == target)
                return 1;
        }
        else
        {
            i++;
        }
    }
    return 0;
}

int lpstr_copy_to_stackbuf_ff(const uint8_t *src, uint8_t *dst, size_t dst_capacity)
{
    if (!src || !dst || dst_capacity == 0)
        return 0;
    uint8_t len = src[0];
    size_t need = (size_t)len + 1; // include length byte
    if (need > 0x100)
        need = 0x100; // cap at 0xFF + length byte
    if (need > dst_capacity)
        return 0;
    memcpy(dst, src, need);
    return 1;
}

void lpstr_build_with_padding(uint8_t max_len, uint8_t *dst, int value, unsigned width, char pad)
{
    if (!dst)
        return;
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%d", value);
    size_t n = s_strnlen(tmp, sizeof(tmp));
    char out[256];
    if (width > n)
    {
        unsigned padn = width - (unsigned)n;
        if (padn >= sizeof(out))
            padn = (unsigned)sizeof(out) - 1;
        memset(out, pad, padn);
        if (padn + n >= sizeof(out))
            n = sizeof(out) - 1 - padn;
        memcpy(out + padn, tmp, n);
        out[padn + n] = '\0';
    }
    else
    {
        strncpy(out, tmp, sizeof(out) - 1);
        out[sizeof(out) - 1] = '\0';
    }
    // Write as LPSTR (length + content)
    size_t write_len = s_strnlen(out, sizeof(out));
    if (write_len > max_len)
        write_len = max_len;
    dst[0] = (uint8_t)write_len;
    memcpy(dst + 1, out, write_len);
}
