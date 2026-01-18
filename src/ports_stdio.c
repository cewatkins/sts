// stdio ports backend: uses stdout/stderr for send, optional stdin for recv
#include "include/ports.h"
#include <stdio.h>
#include <string.h>

typedef struct
{
    FILE *in;
    FILE *out;
} StdioState;

static const PortOps STDIO_OPS = {
    .open = port_stdio_open,
    .close = port_stdio_close,
    .send_line = port_stdio_send_line,
    .recv_line = port_stdio_recv_line,
    .flush = port_stdio_flush,
    .get_recv_fd = NULL,
};

int port_stdio_open(Port *p, const char *spec)
{
    (void)spec;           // not used for stdio
    static StdioState st; // static state sufficient for simple demo
    st.in = stdin;
    st.out = stdout;
    p->ops = &STDIO_OPS;
    p->state = &st;
    return 1;
}

void port_stdio_close(Port *p)
{
    (void)p; // nothing to close for stdio
}

int port_stdio_send_line(Port *p, const char *line)
{
    if (!p || !line)
        return 0;
    StdioState *st = (StdioState *)p->state;
    if (!st || !st->out)
        return 0;
    fputs(line, st->out);
    fputc('\n', st->out);
    return 1;
}

int port_stdio_recv_line(Port *p, char *buf, size_t cap)
{
    if (!p || !buf || cap == 0)
        return -1;
    StdioState *st = (StdioState *)p->state;
    if (!st || !st->in)
        return -1;
    if (fgets(buf, (int)cap, st->in) == NULL)
        return -1;
    size_t n = strlen(buf);
    // trim trailing newline
    if (n && buf[n - 1] == '\n')
        buf[n - 1] = '\0';
    return (int)strlen(buf);
}

void port_stdio_flush(Port *p)
{
    if (!p)
        return;
    StdioState *st = (StdioState *)p->state;
    if (st && st->out)
        fflush(st->out);
}
