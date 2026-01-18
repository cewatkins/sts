#include "include/routines.h"
#include "include/ports.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>

static int is_space(int c) { return c == ' ' || c == '\t'; }

int lpstr_trim(uint8_t *lp)
{
    if (!lp)
        return 0;
    int n = (int)lp[0];
    char *buf = (char *)(lp + 1);
    int start = 0;
    while (start < n && is_space((unsigned char)buf[start]))
        start++;
    int end = n - 1;
    while (end >= start && is_space((unsigned char)buf[end]))
        end--;
    int newlen = (end >= start) ? (end - start + 1) : 0;
    if (newlen > 0)
        memmove(buf, buf + start, (size_t)newlen);
    lp[0] = (uint8_t)newlen;
    return newlen;
}

int lpstr_contains_code(uint8_t *lp, int code)
{
    if (!lp || code < 0)
        return 0;
    int n = (int)lp[0];
    const char *s = (const char *)(lp + 1);
    int i = 0;
    while (i < n)
    {
        while (i < n && is_space((unsigned char)s[i]))
            i++;
        int sign = 1;
        if (i < n && s[i] == '+')
        {
            i++;
        }
        else if (i < n && s[i] == '-')
        {
            sign = -1;
            i++;
        }
        int val = 0;
        int seen = 0;
        while (i < n && isdigit((unsigned char)s[i]))
        {
            seen = 1;
            val = val * 10 + (s[i] - '0');
            i++;
        }
        if (seen)
        {
            val *= sign;
            if (val == code)
                return 1;
        }
        while (i < n && !isdigit((unsigned char)s[i]))
            i++;
    }
    return 0;
}

int parse_decimal_list_to_bitmap_cstr(const char *s, uint32_t *bitmap_out)
{
    if (!s || !bitmap_out)
        return 0;
    uint32_t bm = 0;
    int count = 0;
    int i = 0;
    int n = (int)strlen(s);
    while (i < n)
    {
        while (i < n && is_space((unsigned char)s[i]))
            i++;
        int sign = 1;
        if (i < n && s[i] == '+')
        {
            i++;
        }
        else if (i < n && s[i] == '-')
        {
            sign = -1;
            i++;
        }
        int val = 0;
        int seen = 0;
        while (i < n && isdigit((unsigned char)s[i]))
        {
            seen = 1;
            val = val * 10 + (s[i] - '0');
            i++;
        }
        if (seen)
        {
            val *= sign;
            if (val >= 0 && val < 32)
            {
                bm |= (1u << (unsigned)val);
                count++;
            }
        }
        while (i < n && !isdigit((unsigned char)s[i]))
            i++;
    }
    *bitmap_out = bm;
    return count;
}

int clamp32(int v, int lo, int hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

int increment_counter_with_threshold(int *counter, int delta, int threshold)
{
    if (!counter)
        return 0;
    int c = *counter + delta;
    int wrapped = 0;
    if (threshold > 0 && c >= threshold)
    {
        c -= threshold;
        wrapped = 1;
    }
    else if (threshold > 0 && c < 0)
    {
        // allow negative deltas; wrap upward
        int k = (-c + threshold - 1) / threshold;
        c += k * threshold;
        wrapped = 1;
    }
    *counter = c;
    return wrapped;
}

void render_status_line(struct Port *port, const char *label, int value)
{
    if (!port || !label || !port->ops || !port->ops->send_line)
        return;
    char line[256];
    snprintf(line, sizeof(line), "%s: %d", label, value);
    port->ops->send_line(port, line);
    if (port->ops->flush)
        port->ops->flush(port);
}

int lpstr_to_cstr(const uint8_t *lp, char *dst, int dstcap)
{
    if (!lp || !dst || dstcap <= 0)
        return 0;
    int len = (int)lp[0];
    if (len < 0)
        len = 0;
    if (len >= dstcap)
        len = dstcap - 1;
    memcpy(dst, lp + 1, (size_t)len);
    dst[len] = '\0';
    return 1;
}

int cstr_to_lpstr(const char *src, uint8_t *lp)
{
    if (!src || !lp)
        return 0;
    size_t n = strlen(src);
    if (n > 255)
        n = 255;
    lp[0] = (uint8_t)n;
    memcpy(lp + 1, src, n);
    return 1;
}

int lpstr_find_first_decimal(const uint8_t *lp, int *out)
{
    if (!lp || !out)
        return 0;
    int len = (int)lp[0];
    const uint8_t *p = lp + 1;
    const uint8_t *end = p + len;
    while (p < end && !isdigit((unsigned char)*p))
        p++;
    if (p >= end)
        return 0;
    long v = 0;
    while (p < end && isdigit((unsigned char)*p))
    {
        v = v * 10 + (*p - '0');
        p++;
    }
    *out = (int)v;
    return 1;
}
