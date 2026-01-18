// Telnet ports backend (minimal negotiation), IPv4 only
#include "include/ports.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>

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
} TelnetState;

static const PortOps TELNET_OPS = {
    .open = port_telnet_open,
    .close = port_telnet_close,
    .send_line = port_telnet_send_line,
    .recv_line = port_telnet_recv_line,
    .flush = port_telnet_flush,
    .get_recv_fd = NULL,
};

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
    char *endp = NULL;
    long pn = strtol(port, &endp, 10);
    if (!port[0] || (endp && *endp) || pn <= 0 || pn > 65535)
        return 0;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return 0;
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons((unsigned short)pn);
    if (inet_pton(AF_INET, host, &sa.sin_addr) != 1)
    {
        close(fd);
        return 0;
    }
    if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0)
    {
        close(fd);
        return 0;
    }
    TelnetState *st = (TelnetState *)calloc(1, sizeof(TelnetState));
    if (!st)
    {
        close(fd);
        return 0;
    }
    st->fd = fd;
    st->in_sb = 0;
    p->ops = &TELNET_OPS;
    p->state = st;
    return 1;
}

void port_telnet_close(Port *p)
{
    if (!p || !p->state)
        return;
    TelnetState *st = (TelnetState *)p->state;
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
    // Telnet requires doubling IAC bytes in data
    char buf[2048];
    size_t off = 0;
    for (const unsigned char *s = (const unsigned char *)line; *s; ++s)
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
    // CRLF line termination
    if (off + 2 < sizeof(buf))
    {
        buf[off++] = '\r';
        buf[off++] = '\n';
    }
    return send_all(st->fd, buf, off);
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
    size_t off = 0;
    int iac = 0;
    unsigned char cmd = 0;
    unsigned char opt = 0;
    int expecting_opt = 0;
    while (off + 1 < cap)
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
                buf[off++] = (char)IAC;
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
            buf[off++] = (char)c;
        }
    }
    buf[off] = '\0';
    if (off == 0)
        return 0;
    return (int)off;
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
