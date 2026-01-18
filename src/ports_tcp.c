// TCP ports backend
#define _POSIX_C_SOURCE 200112L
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
#include <netdb.h>

typedef struct
{
    int fd;
} TcpState;

static const PortOps TCP_OPS = {
    .open = port_tcp_open,
    .close = port_tcp_close,
    .send_line = port_tcp_send_line,
    .recv_line = port_tcp_recv_line,
    .flush = port_tcp_flush,
    .get_recv_fd = NULL,
};

static int tcp_parse_spec(const char *spec, char *host, size_t host_cap, char *port, size_t port_cap)
{
    if (!spec)
        return 0;
    const char *prefix = "tcp://";
    size_t prelen = strlen(prefix);
    if (strncmp(spec, prefix, prelen) != 0)
        return 0;
    const char *hp = spec + prelen;
    const char *colon = strrchr(hp, ':');
    if (!colon)
        return 0;
    size_t hlen = (size_t)(colon - hp);
    size_t plen = strlen(colon + 1);
    if (hlen == 0 || plen == 0 || hlen >= host_cap || plen >= port_cap)
        return 0;
    memcpy(host, hp, hlen);
    host[hlen] = '\0';
    memcpy(port, colon + 1, plen);
    port[plen] = '\0';
    return 1;
}

int port_tcp_open(Port *p, const char *spec)
{
    if (!p || !spec)
        return 0;
    char host[256], port[64];
    if (!tcp_parse_spec(spec, host, sizeof(host), port, sizeof(port)))
        return 0;

    // Resolve host and try each address
    struct addrinfo hints, *res = NULL, *ai;
    memset(&hints, 0, sizeof(hints));
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = AF_UNSPEC;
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
            break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0)
        return 0;

    TcpState *st = (TcpState *)malloc(sizeof(TcpState));
    if (!st)
    {
        close(fd);
        return 0;
    }
    st->fd = fd;
    p->ops = &TCP_OPS;
    p->state = st;
    return 1;
}

void port_tcp_close(Port *p)
{
    if (!p || !p->state)
        return;
    TcpState *st = (TcpState *)p->state;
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

int port_tcp_send_line(Port *p, const char *line)
{
    if (!p || !p->state || !line)
        return 0;
    TcpState *st = (TcpState *)p->state;
    size_t len = strlen(line);
    if (!send_all(st->fd, line, len))
        return 0;
    const char nl = '\n';
    return send_all(st->fd, &nl, 1);
}

int port_tcp_recv_line(Port *p, char *buf, size_t cap)
{
    if (!p || !p->state || !buf || cap == 0)
        return -1;
    TcpState *st = (TcpState *)p->state;
    size_t off = 0;
    while (off + 1 < cap)
    {
        char c;
        ssize_t n = recv(st->fd, &c, 1, 0);
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (n == 0)
        { // EOF
            break;
        }
        if (c == '\n')
            break;
        buf[off++] = c;
    }
    buf[off] = '\0';
    if (off == 0)
        return 0; // empty line or EOF
    return (int)off;
}

void port_tcp_flush(Port *p)
{
    (void)p; // no-op for TCP
}

static int port_tcp_get_recv_fd_impl(Port *p)
{
    if (!p || !p->state)
        return -1;
    TcpState *st = (TcpState *)p->state;
    return st->fd;
}

__attribute__((constructor)) static void _tcp_ops_init(void)
{
    // Assign get_recv_fd at runtime to avoid missing designated initializer in some C dialects
    ((PortOps *)&TCP_OPS)->get_recv_fd = port_tcp_get_recv_fd_impl;
}
