// Telnet ports backend (permissive negotiation), with hostname resolution
#define _POSIX_C_SOURCE 200112L
#include "include/ports.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netdb.h>
#include <iconv.h>

// Telnet protocol bytes
#define IAC 255
#define DONT 254
#define DO 253
#define WONT 252
#define WILL 251
#define SB 250
#define SE 240

typedef struct
{
    int fd;
    int in_sb; // inside subnegotiation
    int trace; // trace logging enabled
    // EOL framing: 0=CRLF,1=CRNUL,2=CR,3=CRCR
    int eol_mode;
    // Poke: 0=off,1=nul,2=nop
    int poke_mode;
    int poke_delay_ms; // delay before sending poke byte (optional)
    // Charset: 0=utf8 passthrough, 1=cp437 (convert on send/recv)
    int charset_mode;
    iconv_t cd_to_utf8;   // CP437 -> UTF-8
    iconv_t cd_from_utf8; // UTF-8 -> CP437
} TelnetState;

static const PortOps TELNET_OPS = {
    .open = port_telnet_open,
    .close = port_telnet_close,
    .send_line = port_telnet_send_line,
    .recv_line = port_telnet_recv_line,
    .flush = port_telnet_flush,
    .get_recv_fd = NULL,
};

static int convert_iconv(iconv_t cd, const char *in, size_t inlen, char *out, size_t outcap, size_t *outlen)
{
    if (cd == (iconv_t)-1)
    {
        // passthrough
        size_t n = (inlen < outcap - 1) ? inlen : (outcap - 1);
        memcpy(out, in, n);
        out[n] = '\0';
        if (outlen)
            *outlen = n;
        return 1;
    }
    char *pin = (char *)in;
    char *pout = out;
    size_t lin = inlen;
    size_t lout = outcap;
    if (lout == 0)
        return 0;
    while (lin > 0)
    {
        size_t r = iconv(cd, &pin, &lin, &pout, &lout);
        if (r == (size_t)-1)
        {
            if (errno == E2BIG)
                break; // output full
            // skip invalid byte and insert replacement
            pin++;
            lin--;
            if (lout > 1)
            {
                *pout++ = '?';
                lout--;
            }
            continue;
        }
    }
    if (lout > 0)
        *pout = '\0';
    if (outlen)
        *outlen = (size_t)(pout - out);
    return 1;
}

static int parse_spec(const char *spec, char *host, size_t host_cap, char *port, size_t port_cap)
{
    if (!spec)
        return 0;
    const char *pfx = "telnet://";
    size_t n = strlen(pfx);
    if (strncmp(spec, pfx, n) != 0)
        return 0;
    const char *hp = spec + n;
    const char *colon = strrchr(hp, ':');
    if (!colon)
        return 0;
    size_t hlen = (size_t)(colon - hp);
    size_t plen = strlen(colon + 1);
    if (!hlen || !plen || hlen >= host_cap || plen >= port_cap)
        return 0;
    memcpy(host, hp, hlen);
    host[hlen] = '\0';
    memcpy(port, colon + 1, plen);
    port[plen] = '\0';
    return 1;
}

int port_telnet_open(Port *p, const char *spec)
{
    if (!p || !spec)
        return 0;
    char host[256], port[64];
    if (!parse_spec(spec, host, sizeof(host), port, sizeof(port)))
        return 0;
    // Resolve host (supports names and numeric addresses) and try each result
    struct addrinfo hints, *res = NULL, *ai;
    memset(&hints, 0, sizeof(hints));
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = AF_UNSPEC; // allow IPv4/IPv6
    int gai = getaddrinfo(host, port, &hints, &res);
    if (gai != 0)
        return 0;
    int fd = -1;
    for (ai = res; ai != NULL; ai = ai->ai_next)
    {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0)
            continue;
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0)
            break; // success
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0)
        return 0;
    TelnetState *st = (TelnetState *)calloc(1, sizeof(TelnetState));
    if (!st)
    {
        close(fd);
        return 0;
    }
    st->fd = fd;
    st->in_sb = 0;
    const char *tr = getenv("STS_TRACE");
    st->trace = (tr && (tr[0] == '1' || tr[0] == 'y' || tr[0] == 'Y' || tr[0] == 't' || tr[0] == 'T')) ? 1 : 0;
    const char *eol = getenv("STS_EOL");
    if (!eol || strcasecmp(eol, "crlf") == 0)
        st->eol_mode = 0;
    else if (strcasecmp(eol, "crnul") == 0)
        st->eol_mode = 1;
    else if (strcasecmp(eol, "cr") == 0)
        st->eol_mode = 2;
    else if (strcasecmp(eol, "crcr") == 0)
        st->eol_mode = 3;
    else
        st->eol_mode = 0;
    const char *pk = getenv("STS_POKE");
    if (!pk || strcasecmp(pk, "off") == 0)
        st->poke_mode = 0;
    else if (strcasecmp(pk, "nul") == 0)
        st->poke_mode = 1;
    else if (strcasecmp(pk, "nop") == 0)
        st->poke_mode = 2;
    else
        st->poke_mode = 0;
    const char *pdelay = getenv("STS_POKE_DELAY_MS");
    st->poke_delay_ms = 0;
    if (pdelay && *pdelay)
    {
        int v = atoi(pdelay);
        if (v > 0)
            st->poke_delay_ms = v;
    }
    // Charset conversion (optional)
    st->charset_mode = 0;
    st->cd_to_utf8 = (iconv_t)-1;
    st->cd_from_utf8 = (iconv_t)-1;
    const char *cs = getenv("STS_CHARSET");
    if (cs && (strcasecmp(cs, "cp437") == 0 || strcasecmp(cs, "ibm437") == 0))
    {
        st->charset_mode = 1;
        st->cd_to_utf8 = iconv_open("UTF-8", "CP437");
        st->cd_from_utf8 = iconv_open("CP437", "UTF-8");
        if (st->trace)
            fprintf(stderr, "[telnet] charset CP437 enabled (to_utf8=%ld from_utf8=%ld)\n", (long)st->cd_to_utf8, (long)st->cd_from_utf8);
    }
    p->ops = &TELNET_OPS;
    p->state = st;
    if (st->trace)
        fprintf(stderr, "[telnet] connected %s\n", spec);
    return 1;
}

void port_telnet_close(Port *p)
{
    if (!p || !p->state)
        return;
    TelnetState *st = (TelnetState *)p->state;
    if (st->cd_to_utf8 != (iconv_t)-1)
        iconv_close(st->cd_to_utf8);
    if (st->cd_from_utf8 != (iconv_t)-1)
        iconv_close(st->cd_from_utf8);
    if (st->fd >= 0)
        close(st->fd);
    free(st);
    p->state = NULL;
}

static int send_all(int fd, const char *buf, size_t len)
{
    size_t off = 0;
    while (off < len)
    {
        ssize_t n = send(fd, buf + off, len - off, 0);
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            return 0;
        }
        if (n == 0)
            return 0;
        off += (size_t)n;
    }
    return 1;
}

int port_telnet_send_line(Port *p, const char *line)
{
    if (!p || !p->state || !line)
        return 0;
    TelnetState *st = (TelnetState *)p->state;
    // Optional UTF-8 -> CP437 conversion for legacy peers
    char srcbuf[2048];
    const char *use_data = line;
    if (st->charset_mode == 1)
    {
        size_t outlen = 0;
        if (convert_iconv(st->cd_from_utf8, line, strlen(line), srcbuf, sizeof(srcbuf), &outlen))
            use_data = srcbuf;
    }
    // Telnet requires doubling IAC bytes in data
    char buf[4096];
    size_t off = 0;
    for (const unsigned char *s = (const unsigned char *)use_data; *s; ++s)
    {
        if (*s == IAC)
        {
            if (off + 2 >= sizeof(buf))
                break;
            buf[off++] = IAC;
            buf[off++] = IAC;
        }
        else
        {
            if (off + 1 >= sizeof(buf))
                break;
            buf[off++] = (char)*s;
        }
    }
    // EOL framing
    if (st->eol_mode == 0) // CRLF
    {
        if (off + 2 < sizeof(buf))
        {
            buf[off++] = '\r';
            buf[off++] = '\n';
        }
    }
    else if (st->eol_mode == 1) // CRNUL
    {
        if (off + 2 < sizeof(buf))
        {
            buf[off++] = '\r';
            buf[off++] = '\0';
        }
    }
    else if (st->eol_mode == 2) // CR
    {
        if (off + 1 < sizeof(buf))
        {
            buf[off++] = '\r';
        }
    }
    else if (st->eol_mode == 3) // CRCR
    {
        if (off + 2 < sizeof(buf))
        {
            buf[off++] = '\r';
            buf[off++] = '\r';
        }
    }
    // Send main payload first
    if (st->trace)
        fprintf(stderr, "[telnet->] %s\n", line);
    if (!send_all(st->fd, buf, off))
        return 0;
    // Optional delayed poke: send a follow-up byte to tick legacy servers
    if (st->poke_mode != 0)
    {
        if (st->poke_delay_ms > 0)
        {
            struct timespec ts;
            ts.tv_sec = st->poke_delay_ms / 1000;
            ts.tv_nsec = (long)(st->poke_delay_ms % 1000) * 1000000L;
            nanosleep(&ts, NULL);
        }
        unsigned char poke_buf[2];
        size_t poke_len = 0;
        if (st->poke_mode == 1)
        {
            poke_buf[poke_len++] = '\0';
        }
        else if (st->poke_mode == 2)
        {
            poke_buf[poke_len++] = IAC;
            poke_buf[poke_len++] = 241; /*NOP*/
        }
        if (poke_len > 0)
        {
            if (!send_all(st->fd, (const char *)poke_buf, poke_len))
                return 0;
        }
    }
    return 1;
}

// Permissive negotiation: allow all operations.
// - For DO <opt>, reply WILL <opt>
// - For WILL <opt>, reply DO <opt>
// - Ignore other commands or end subnegotiation
static void telnet_reply(int fd, unsigned char cmd, unsigned char opt)
{
    unsigned char out[3];
    out[0] = IAC;
    out[1] = cmd;
    out[2] = opt;
    send_all(fd, (const char *)out, 3);
}

int port_telnet_recv_line(Port *p, char *buf, size_t cap)
{
    if (!p || !p->state || !buf || cap == 0)
        return -1;
    TelnetState *st = (TelnetState *)p->state;
    char raw[4096];
    size_t off = 0;
    int iac = 0;
    unsigned char cmd = 0;
    unsigned char opt = 0;
    int expecting_opt = 0;
    while (off + 1 < sizeof(raw))
    {
        unsigned char c;
        ssize_t n = recv(st->fd, &c, 1, 0);
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (n == 0)
            break; // EOF
        if (iac == 1)
        {
            // Interpret telnet command
            if (c == IAC)
            { // escaped 0xFF
                raw[off++] = (char)IAC;
                iac = 0;
                continue;
            }
            cmd = c;
            expecting_opt = (cmd == DO || cmd == DONT || cmd == WILL || cmd == WONT);
            if (!expecting_opt)
            {
                if (cmd == SE)
                {
                    st->in_sb = 0;
                }
                if (st->trace)
                    fprintf(stderr, "[telnet] IAC %u (no opt)\n", (unsigned)cmd);
                iac = 0;
                continue; // ignore other commands
            }
            // need option byte next
            iac = 2;
            continue;
        }
        else if (iac == 2)
        {
            opt = c;
            if (st->trace)
                fprintf(stderr, "[telnet] IAC %s %u\n", (cmd == DO ? "DO" : cmd == DONT ? "DONT"
                                                                        : cmd == WILL   ? "WILL"
                                                                                        : "WONT"),
                        (unsigned)opt);
            if (cmd == DO)
            {
                telnet_reply(st->fd, WILL, opt);
            }
            else if (cmd == WILL)
            {
                telnet_reply(st->fd, DO, opt);
            }
            // ignore DONT/WONT
            iac = 0;
            continue;
        }
        if (c == IAC)
        {
            iac = 1;
            continue;
        }
        if (c == '\n')
            break; // end of line
        if (c == '\r')
            continue; // normalize CRLF
        if (!st->in_sb)
        {
            raw[off++] = (char)c;
        }
    }
    raw[off] = '\0';
    if (off == 0)
        return 0;
    // Optional CP437 -> UTF-8 conversion
    if (st->charset_mode == 1)
    {
        size_t outlen = 0;
        if (!convert_iconv(st->cd_to_utf8, raw, strlen(raw), buf, cap, &outlen))
        {
            // fallback passthrough
            size_t n = (off < cap - 1) ? off : (cap - 1);
            memcpy(buf, raw, n);
            buf[n] = '\0';
            outlen = n;
        }
        if (st->trace)
            fprintf(stderr, "[telnet<-] %s\n", buf);
        return (int)outlen;
    }
    else
    {
        size_t n = (off < cap - 1) ? off : (cap - 1);
        memcpy(buf, raw, n);
        buf[n] = '\0';
        if (st->trace)
            fprintf(stderr, "[telnet<-] %s\n", buf);
        return (int)n;
    }
}

void port_telnet_flush(Port *p) { (void)p; }

static int port_telnet_get_recv_fd_impl(Port *p)
{
    if (!p || !p->state)
        return -1;
    TelnetState *st = (TelnetState *)p->state;
    return st->fd;
}

__attribute__((constructor)) static void _telnet_ops_init(void)
{
    ((PortOps *)&TELNET_OPS)->get_recv_fd = port_telnet_get_recv_fd_impl;
}
