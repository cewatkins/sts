#include "include/sts.h"
#include "include/ports.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdio_ext.h>
#include <sys/select.h>

static void make_lpstr_from_cstr(uint8_t *dst, const char *s)
{
    size_t n = strlen(s);
    if (n > 0xff)
        n = 0xff;
    dst[0] = (uint8_t)n;
    memcpy(dst + 1, s, n);
}

int main(void)
{
    int client_mode = 0;
    const char *env_client = getenv("STS_CLIENT");
    const char *env_port = getenv("STS_PORT");
    if ((env_client && env_client[0] == '1') || (env_port && (strncmp(env_port, "telnet://", 9) == 0 || strncmp(env_port, "tcp://", 6) == 0 || strncmp(env_port, "ddial://", 8) == 0)))
        client_mode = 1;

    const char *spec = getenv("STS_PORT");
    Port port = {0};
    if (!port_open_from_spec(&port, spec))
    {
        fprintf(stderr, "Failed to open port from spec '%s', falling back to stdio\n", spec ? spec : "(null)");
        port_stdio_open(&port, NULL);
    }

    // Demos suppressed in client mode
    if (!client_mode)
    {
        // Demo: lpstr_contains_decimal_equal_to
        uint8_t lp[256];
        make_lpstr_from_cstr(lp, "foo 123 bar 456");
        printf("contains 123? %d\n", lpstr_contains_decimal_equal_to(lp, 123));
        printf("contains 999? %d\n", lpstr_contains_decimal_equal_to(lp, 999));

        // Demo: copy-to-stack
        uint8_t buf[256];
        printf("copy ok? %d len=%u\n", lpstr_copy_to_stackbuf_ff(lp, buf, sizeof(buf)), buf[0]);

        // Demo: record validation
        ChatRecord rec = (ChatRecord){0};
        make_lpstr_from_cstr(rec.lpstr_f8, "codes: 7, 10, 42");
        rec.limit32 = 5;
        rec.overrideCode = 42;
        printf("record allow (count=4, code=10)? %d\n", ui_is_action_allowed_for_record(&rec, 4, 10));
        printf("record allow (count=4, code=42)? %d\n", ui_is_action_allowed_for_record(&rec, 4, 42));

        // Demo: session helpers with generic ports
        Session sess = {0};
        make_lpstr_from_cstr(sess.table1, "3 6 9");
        make_lpstr_from_cstr(sess.table2, "");
        make_lpstr_from_cstr(sess.table3, "15 21");
        make_lpstr_from_cstr(sess.altBuf, "");
        sess.param3 = 10;
        sess.param4 = 50;
        sess.param6 = 100;
        sess.limitByte = 20;
        sess.counter = 123;
        sess.limit = 80;
        sess.threshold = 0x7f;
        sess.alertFlag = 0;
        sess.activeFlag = 0;
        printf("session allow (code=9)? %d\n", ui_is_action_allowed_for_session(&sess, 9));
        printf("session allow (code=12)? %d\n", ui_is_action_allowed_for_session(&sess, 12));

        // Use port-aware session helpers
        session_init_and_show_counter(&sess, &port);
        session_check_and_render_counter(&sess, &port);
    }
    else
    {
        // Client mode: optionally send initial lines from STS_INIT
        const char *init = getenv("STS_INIT");
        if (init && port.ops && port.ops->send_line)
        {
            // Split STS_INIT by either ';' or newlines and send each as a separate line
            const char *p = init;
            while (*p)
            {
                // Find next delimiter
                const char *q = p;
                while (*q && *q != ';' && *q != '\n' && *q != '\r')
                    ++q;
                size_t len = (size_t)(q - p);
                if (len > 0)
                {
                    char line[1024];
                    if (len >= sizeof(line))
                        len = sizeof(line) - 1;
                    memcpy(line, p, len);
                    line[len] = '\0';
                    port.ops->send_line(&port, line);
                }
                while (*q == ';' || *q == '\n' || *q == '\r')
                    ++q;
                p = q;
            }
            if (port.ops->flush)
                port.ops->flush(&port);
        }
    }

    // Interactive loop: only if port provides a distinct recv FD (e.g., telnet/tcp)
    int pfd = (port.ops && port.ops->get_recv_fd) ? port.ops->get_recv_fd(&port) : -1;
    int stdin_fd = 0; // STDIN_FILENO
    if (pfd >= 0 && pfd != stdin_fd)
    {
        fprintf(stderr, "[interactive] type lines to send; Ctrl-C to exit\n");
        char inbuf[1024];
        char netbuf[2048];
        for (;;)
        {
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(stdin_fd, &rfds);
            FD_SET(pfd, &rfds);
            int maxfd = (stdin_fd > pfd ? stdin_fd : pfd);
            int r = select(maxfd + 1, &rfds, NULL, NULL, NULL);
            if (r < 0)
                break;
            if (FD_ISSET(pfd, &rfds))
            {
                int n = (port.ops && port.ops->recv_line) ? port.ops->recv_line(&port, netbuf, sizeof(netbuf)) : -1;
                if (n < 0)
                {
                    fprintf(stderr, "[interactive] remote closed or error\n");
                    break;
                }
                if (n == 0)
                {
                    // empty line
                    fputc('\n', stdout);
                    fflush(stdout);
                }
                else
                {
                    fprintf(stdout, "%s\n", netbuf);
                    fflush(stdout);
                }
            }
            if (FD_ISSET(stdin_fd, &rfds))
            {
                if (!fgets(inbuf, (int)sizeof(inbuf), stdin))
                {
                    fprintf(stderr, "[interactive] stdin EOF\n");
                    break;
                }
                size_t len = strlen(inbuf);
                if (len && inbuf[len - 1] == '\n')
                    inbuf[len - 1] = '\0';
                // Local commands start with '/'
                if (inbuf[0] == '/')
                {
                    if (strcmp(inbuf, "/quit") == 0 || strcmp(inbuf, "/exit") == 0)
                        break;
                    fprintf(stderr, "[interactive] unknown command: %s\n", inbuf);
                    continue;
                }
                if (port.ops && port.ops->send_line)
                    port.ops->send_line(&port, inbuf);
                if (port.ops && port.ops->flush)
                    port.ops->flush(&port);
            }
        }
    }

    if (port.ops && port.ops->close)
        port.ops->close(&port);

    return 0;
}
