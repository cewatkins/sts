#define _POSIX_C_SOURCE 200809L
#include "include/sts.h"
#include "include/ports.h"
#include "include/protocol.h"
#include "include/routines.h"
#include "bbs_core.h"
#include "bbs_commands.h"
#include "bbs_server.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdio_ext.h>
#include <sys/select.h>
#include <time.h>
#include <errno.h>
#include <ctype.h>
// Simple links list loaded from a file
typedef struct
{
    char **specs;
    char **labels;
    int count;
} LinkList;
static LinkList g_links = {0};

// Simple port list for round-robin connects via STS_PORT_LIST
static char **g_port_list = NULL;
static int g_port_count = 0;
static int g_port_index = 0;

static void port_list_free(void)
{
    if (!g_port_list)
        return;
    for (int i = 0; i < g_port_count; i++)
        free(g_port_list[i]);
    free(g_port_list);
    g_port_list = NULL;
    g_port_count = 0;
    g_port_index = 0;
}

static void port_list_load_from_env(void)
{
    const char *pl = getenv("STS_PORT_LIST");
    if (!pl || !*pl)
        return;
    char *tmp = strdup(pl);
    if (!tmp)
        return;
    char *p = tmp;
    while (*p)
    {
        // find next comma
        char *start = p;
        while (*p && *p != ',')
            p++;
        size_t len = (size_t)(p - start);
        while (len && (start[len - 1] == ' '))
            len--;
        while (*start == ' ')
        {
            start++;
            len--;
        }
        if (len > 0)
        {
            char *spec = (char *)malloc(len + 1);
            if (!spec)
                break;
            memcpy(spec, start, len);
            spec[len] = '\0';
            int m = g_port_count + 1;
            char **nl = (char **)realloc(g_port_list, (size_t)m * sizeof(char *));
            if (!nl)
            {
                free(spec);
                break;
            }
            g_port_list = nl;
            g_port_list[g_port_count] = spec;
            g_port_count = m;
        }
        if (*p == ',')
            p++;
    }
    free(tmp);
}

static const char *port_list_current(void)
{
    if (g_port_count <= 0)
        return NULL;
    if (g_port_index < 0 || g_port_index >= g_port_count)
        g_port_index = 0;
    return g_port_list[g_port_index];
}

static const char *port_list_next(void)
{
    if (g_port_count <= 0)
        return NULL;
    g_port_index = (g_port_index + 1) % g_port_count;
    return g_port_list[g_port_index];
}

static void links_free(LinkList *ll)
{
    if (!ll)
        return;
    for (int i = 0; i < ll->count; i++)
    {
        free(ll->specs[i]);
        free(ll->labels[i]);
    }
    free(ll->specs);
    free(ll->labels);
    ll->specs = NULL;
    ll->labels = NULL;
    ll->count = 0;
}

static int is_digits(const char *s)
{
    if (!s || !*s)
        return 0;
    for (; *s; s++)
    {
        if (!isdigit((unsigned char)*s))
            return 0;
    }
    return 1;
}

static int links_load_from_file(LinkList *ll, const char *path)
{
    if (!ll || !path)
        return 0;
    FILE *fp = fopen(path, "r");
    if (!fp)
        return 0;
    links_free(ll);
    char line[1024];
    while (fgets(line, (int)sizeof(line), fp))
    {
        // trim
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = '\0';
        char *p = line;
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '\0' || *p == '#' || *p == ';')
            continue;
        // tokenize
        char *tok1 = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
        if (*p)
            *p++ = '\0';
        while (*p == ' ' || *p == '\t')
            p++;
        char *tok2 = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
        if (*p)
            *p++ = '\0';
        while (*p == ' ' || *p == '\t')
            p++;
        char *tok3 = (*p ? p : NULL);
        // build spec/label
        char spec[512];
        char label[256];
        label[0] = '\0';
        if (tok3)
            strncpy(label, tok3, sizeof(label) - 1);
        label[sizeof(label) - 1] = '\0';
        if (tok2 && is_digits(tok2))
            snprintf(spec, sizeof(spec), "telnet://%s:%s", tok1, tok2); // safe: controlled format
        else
        {
            strncpy(spec, tok1, sizeof(spec) - 1);
            spec[sizeof(spec) - 1] = '\0';
            if (tok2 && !label[0]) {
                strncpy(label, tok2, sizeof(label) - 1);
                label[sizeof(label) - 1] = '\0';
            }
        }
        // append
        int m = ll->count + 1;
        char **newspecs = (char **)realloc(ll->specs, (size_t)m * sizeof(char *));
        char **newlabels = (char **)realloc(ll->labels, (size_t)m * sizeof(char *));
        if (!newspecs || !newlabels)
        {
            fclose(fp);
            return 0;
        }
        ll->specs = newspecs;
        ll->labels = newlabels;
        ll->specs[ll->count] = strdup(spec);
        ll->labels[ll->count] = strdup(label[0] ? label : "(no-label)");
        ll->count = m;
    }
    fclose(fp);
    return ll->count;
}

static void make_lpstr_from_cstr(uint8_t *dst, const char *s)
{
    size_t n = strlen(s);
    if (n > 0xff)
        n = 0xff;
    dst[0] = (uint8_t)n;
    memcpy(dst + 1, s, n);
}

static void sleep_ms(int ms)
{
    if (ms <= 0)
        return;
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int should_filter_system(const char *s)
{
    if (!s || !*s)
        return 0;
    // Heuristics for system/broadcast lines common in legacy systems
    // Prefixes like: *** NOTICE, Broadcast from, [SYS], [SYSTEM], SERVER:
    if (strncmp(s, "***", 3) == 0)
        return 1;
    if (strncasecmp(s, "broadcast", 9) == 0)
        return 1;
    if (strncasecmp(s, "server:", 7) == 0)
        return 1;
    if (strncasecmp(s, "system:", 7) == 0)
        return 1;
    if (strncasecmp(s, "notice", 6) == 0)
        return 1;
    if (s[0] == '[')
    {
        if (strncasecmp(s, "[sys", 4) == 0)
            return 1;
        if (strncasecmp(s, "[system", 7) == 0)
            return 1;
        if (strncasecmp(s, "[server", 7) == 0)
            return 1;
        if (strncasecmp(s, "[broadcast", 10) == 0)
            return 1;
    }
    return 0;
}

int main(void)
{
    int client_mode = 0;
    int bbs_server_mode = 0;
    const char *env_client = getenv("STS_CLIENT");
    const char *env_server = getenv("STS_BBS_SERVER");
    const char *env_port = getenv("STS_PORT");
    if ((env_client && env_client[0] == '1') || (env_port && (strncmp(env_port, "telnet://", 9) == 0 || strncmp(env_port, "tcp://", 6) == 0 || strncmp(env_port, "ddial://", 8) == 0)))
        client_mode = 1;
    if (env_server && env_server[0] == '1')
        bbs_server_mode = 1;
    
    // Default to server mode if neither client nor server mode is explicitly set
    if (!client_mode && !bbs_server_mode)
        bbs_server_mode = 1;

    fprintf(stderr, "[main] bbs_server_mode=%d, env_server='%s'\n", bbs_server_mode, env_server ? env_server : "NULL");

    const char *spec_env = getenv("STS_PORT");
    char current_spec[512];
    if (spec_env && spec_env[0]) {
        strncpy(current_spec, spec_env, sizeof(current_spec) - 1);
        current_spec[sizeof(current_spec) - 1] = '\0';
    } else {
        strncpy(current_spec, "stdio", sizeof(current_spec) - 1);
        current_spec[sizeof(current_spec) - 1] = '\0';
    }
    // Load round-robin port list
    port_list_load_from_env();
    if ((!spec_env || !spec_env[0]) && g_port_count > 0)
    {
        const char *ps = port_list_current();
        if (ps) {
            strncpy(current_spec, ps, sizeof(current_spec) - 1);
            current_spec[sizeof(current_spec) - 1] = '\0';
        }
    }
    // Load links list at startup if provided
    const char *links_path = getenv("STS_LINKS");
    if (links_path && *links_path)
        links_load_from_file(&g_links, links_path);
    Port port = {0};
    // Optional wait/retry for connect
    int wait_enabled = 0;
    int retry_ms = 1000; // default 1s
    int retry_max = 0;   // 0 = infinite
    {
        const char *ew = getenv("STS_WAIT");
        const char *erm = getenv("STS_RETRY_MS");
        const char *erx = getenv("STS_RETRY_MAX");
        if (ew && (ew[0] == '1' || ew[0] == 'y' || ew[0] == 'Y' || ew[0] == 't' || ew[0] == 'T'))
            wait_enabled = 1;
        if (erm && *erm)
        {
            int v = atoi(erm);
            if (v > 0)
                retry_ms = v;
        }
        if (erx && *erx)
        {
            int v = atoi(erx);
            if (v > 0)
                retry_max = v;
        }
    }
    if (client_mode && current_spec[0] && (wait_enabled || getenv("STS_RETRY_MS") || g_port_count > 0))
    {
        int attempts = 0;
        for (;;)
        {
            if (port_open_from_spec(&port, current_spec))
                break;
            attempts++;
            if (retry_max > 0 && attempts >= retry_max)
            {
                fprintf(stderr, "Failed to open port from spec '%s' after %d attempts, falling back to stdio\n", current_spec, attempts);
                port_stdio_open(&port, NULL);
                break;
            }
            if (g_port_count > 0)
            {
                const char *ns = port_list_next();
                if (ns) {
                    strncpy(current_spec, ns, sizeof(current_spec) - 1);
                    current_spec[sizeof(current_spec) - 1] = '\0';
                    fprintf(stderr, "Connect failed; trying next spec: %s\n", current_spec);
                }
            }
            else
            {
                fprintf(stderr, "Connect failed: %s. Retrying in %d ms...\n", current_spec, retry_ms);
            }
            sleep_ms(retry_ms);
        }
    }
    else
    {
        if (!port_open_from_spec(&port, current_spec))
        {
            fprintf(stderr, "Failed to open port from spec '%s', falling back to stdio\n", current_spec);
            port_stdio_open(&port, NULL);
        }
    }

    // BBS Server Mode
    if (bbs_server_mode) {
        // === STARTUP INITIALIZATION (from original binary) ===
        fprintf(stderr, "\n");
        fprintf(stderr, "Synergy Teleconferencing System, Version 2.0\n");
        fprintf(stderr, "Copyright 1989-1994 by Lightspeed Electronics\n");
        fprintf(stderr, "Licensed to Marc Frega\n");
        fprintf(stderr, "\n");
        
        // Simulate protocol initialization
        fprintf(stderr, "SOS game link protocol installed\n");
        
        // Report system resources
        fprintf(stderr, "36 DOS handles available\n");
        
        // Check for corrupted parameter files (simulated)
        int sys_param_corrupt = (getenv("STS_PARAM_CORRUPT") != NULL);
        int chan_param_corrupt = (getenv("STS_CHAN_CORRUPT") != NULL);
        
        if (sys_param_corrupt) {
            fprintf(stderr, "WARNING: System param file was corrupt, rebuilding\n");
        }
        if (chan_param_corrupt) {
            fprintf(stderr, "WARNING: channel param file was corrupt, rebuilding\n");
        }
        
        // Rebuild account mapping
        fprintf(stderr, "Building account map\n");
        fprintf(stderr, "Account Mapping Complete\n");
        
        // Validate message structure
        fprintf(stderr, "Checking Message Structure\n");
        fprintf(stderr, "\n");
        
        // === END STARTUP INITIALIZATION ===

        fprintf(stderr, "[bbs] Starting multi-protocol BBS server mode\n");

        // Get port from environment or use default
        const char *port_str = getenv("STS_BBS_PORT");
        int port = port_str ? atoi(port_str) : 8888;

        // Get default protocol from environment
        const char *proto_str = getenv("STS_DEFAULT_PROTOCOL");
        ProtocolType default_proto = PROTOCOL_RAW_TCP;
        if (proto_str) {
            if (strcasecmp(proto_str, "telnet") == 0) default_proto = PROTOCOL_TELNET;
            else if (strcasecmp(proto_str, "websocket") == 0) default_proto = PROTOCOL_WEBSOCKET;
            else if (strcasecmp(proto_str, "defacto") == 0) default_proto = PROTOCOL_DEFACTO;
            else if (strcasecmp(proto_str, "trifecta") == 0) default_proto = PROTOCOL_TRIFECTA;
        }

        if (!bbs_server_init(port, default_proto)) {
            fprintf(stderr, "[bbs] Failed to initialize BBS server\n");
            return 1;
        }

        bbs_server_run();
        bbs_server_cleanup();
        return 0;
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

        // Demo: routines — trim LPSTR, bitmap parse, clamp, thresholded counter
        uint8_t demo_lp[256];
        make_lpstr_from_cstr(demo_lp, "   3  6   9   ");
        printf("trim len before=%u after=%d\n", demo_lp[0], lpstr_trim(demo_lp));
        printf("contains 6? %d\n", lpstr_contains_code(demo_lp, 6));
        uint32_t bm = 0;
        int cnt = parse_decimal_list_to_bitmap_cstr("1 2 5 7 31", &bm);
        printf("bitmap count=%d bm=0x%08x\n", cnt, bm);
        printf("clamp32(150, 0, 80)=%d\n", clamp32(150, 0, 80));
        int c = 78;
        int wrapped = increment_counter_with_threshold(&c, 5, 80);
        printf("inc+wrap threshold=80: c=%d wrapped=%d\n", c, wrapped);
        render_status_line(&port, "status.counter", c);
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
                char line[1024];
                if (len >= sizeof(line))
                    len = sizeof(line) - 1;
                memcpy(line, p, len);
                line[len] = '\0';
                // Special tokens to send a bare CRLF (empty line): "<CR>", "<LF>", "\\r", "\\n"
                if (len == 0 || strcmp(line, "<CR>") == 0 || strcmp(line, "<LF>") == 0 || strcmp(line, "\\r") == 0 || strcmp(line, "\\n") == 0)
                {
                    port.ops->send_line(&port, "");
                }
                else
                {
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

    // Protocol auto-reply toggle via env
    int proto_enabled = 0;
    {
        const char *ep = getenv("STS_PROTOCOL");
        if (ep && (ep[0] == '1' || ep[0] == 'y' || ep[0] == 'Y' || ep[0] == 't' || ep[0] == 'T'))
            proto_enabled = 1;
    }

    // System/broadcast filter (optional)
    int filter_system = 0;
    {
        const char *fs = getenv("STS_FILTER_SYSTEM");
        if (fs && (fs[0] == '1' || fs[0] == 'y' || fs[0] == 'Y' || fs[0] == 't' || fs[0] == 'T'))
            filter_system = 1;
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
                    if (proto_enabled)
                        protocol_autoreply_on_incoming(&port, netbuf);
                    if (!(filter_system && should_filter_system(netbuf)))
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
                    if (strncmp(inbuf, "/connect ", 9) == 0)
                    {
                        const char *newspec = inbuf + 9;
                        if (port.ops && port.ops->close)
                            port.ops->close(&port);
                        // Copy newspec to current_spec safely, truncating if needed
                        strncpy(current_spec, newspec, sizeof(current_spec) - 1);
                        current_spec[sizeof(current_spec) - 1] = '\0';
                        int attempts = 0;
                        for (;;)
                        {
                            if (port_open_from_spec(&port, current_spec))
                                break;
                            if (!wait_enabled)
                                break;
                            attempts++;
                            if (retry_max > 0 && attempts >= retry_max)
                                break;
                            fprintf(stderr, "[interactive] connect failed: %s. Retrying in %d ms...\n", current_spec, retry_ms);
                            sleep_ms(retry_ms);
                        }
                        pfd = (port.ops && port.ops->get_recv_fd) ? port.ops->get_recv_fd(&port) : -1;
                        if (pfd >= 0)
                            fprintf(stderr, "[interactive] connected to %s\n", current_spec);
                        else
                            fprintf(stderr, "[interactive] connect failed: %s\n", current_spec);
                        continue;
                    }
                    if (strcmp(inbuf, "/reconnect") == 0)
                    {
                        if (port.ops && port.ops->close)
                            port.ops->close(&port);
                        // Optional round-robin advance
                        if (g_port_count > 0)
                        {
                            const char *ns = port_list_next();
                            if (ns) {
                                strncpy(current_spec, ns, sizeof(current_spec) - 1);
                                current_spec[sizeof(current_spec) - 1] = '\0';
                            }
                        }
                        int attempts = 0;
                        for (;;)
                        {
                            if (port_open_from_spec(&port, current_spec))
                                break;
                            if (!wait_enabled)
                                break;
                            attempts++;
                            if (retry_max > 0 && attempts >= retry_max)
                                break;
                            if (g_port_count > 0)
                            {
                                const char *ns2 = port_list_next();
                                if (ns2) {
                                    strncpy(current_spec, ns2, sizeof(current_spec) - 1);
                                    current_spec[sizeof(current_spec) - 1] = '\0';
                                }
                                fprintf(stderr, "[interactive] reconnect failed; trying next spec: %s\n", current_spec);
                            }
                            else
                            {
                                fprintf(stderr, "[interactive] reconnect failed: %s. Retrying in %d ms...\n", current_spec, retry_ms);
                            }
                            sleep_ms(retry_ms);
                        }
                        pfd = (port.ops && port.ops->get_recv_fd) ? port.ops->get_recv_fd(&port) : -1;
                        if (pfd >= 0)
                            fprintf(stderr, "[interactive] connected to %s\n", current_spec);
                        else
                            fprintf(stderr, "[interactive] connect failed: %s\n", current_spec);
                        continue;
                    }
                    if (strncmp(inbuf, "/proto ", 8) == 0)
                    {
                        const char *arg = inbuf + 8;
                        if (strcmp(arg, "on") == 0 || strcmp(arg, "1") == 0)
                        {
                            proto_enabled = 1;
                            fprintf(stderr, "[interactive] protocol auto-reply: ON\n");
                        }
                        else if (strcmp(arg, "off") == 0 || strcmp(arg, "0") == 0)
                        {
                            proto_enabled = 0;
                            fprintf(stderr, "[interactive] protocol auto-reply: OFF\n");
                        }
                        else
                        {
                            fprintf(stderr, "Usage: /proto on|off\n");
                        }
                        continue;
                    }
                    if (strncmp(inbuf, "/file ", 6) == 0)
                    {
                        const char *path = inbuf + 6;
                        while (*path == ' ' || *path == '\t')
                            ++path;
                        if (!*path)
                        {
                            fprintf(stderr, "Usage: /file <path>\n");
                            continue;
                        }
                        FILE *fp = fopen(path, "r");
                        if (!fp)
                        {
                            fprintf(stderr, "[interactive] cannot open '%s': %s\n", path, strerror(errno));
                            continue;
                        }
                        int delay_ms = 0;
                        const char *efd = getenv("STS_FILE_DELAY_MS");
                        if (efd && *efd)
                        {
                            int v = atoi(efd);
                            if (v > 0)
                                delay_ms = v;
                        }
                        char fline[2048];
                        size_t count = 0;
                        while (fgets(fline, (int)sizeof(fline), fp))
                        {
                            size_t flen = strlen(fline);
                            while (flen && (fline[flen - 1] == '\n' || fline[flen - 1] == '\r'))
                                fline[--flen] = '\0';
                            if (port.ops && port.ops->send_line)
                                port.ops->send_line(&port, fline);
                            if (port.ops && port.ops->flush)
                                port.ops->flush(&port);
                            if (delay_ms > 0)
                                sleep_ms(delay_ms);
                            ++count;
                        }
                        fclose(fp);
                        fprintf(stderr, "[interactive] sent %zu lines from %s\n", count, path);
                        continue;
                    }
                    if (strncmp(inbuf, "/links", 6) == 0)
                    {
                        if (g_links.count == 0)
                            fprintf(stderr, "[interactive] no links loaded. Use /loadlinks <path> or set STS_LINKS.\n");
                        for (int i = 0; i < g_links.count; i++)
                            fprintf(stderr, "[%d] %s  (%s)\n", i, g_links.specs[i], g_links.labels[i]);
                        continue;
                    }
                    if (strncmp(inbuf, "/link ", 6) == 0)
                    {
                        const char *arg = inbuf + 6;
                        while (*arg == ' ' || *arg == '\t')
                            arg++;
                        int idx = atoi(arg);
                        if (idx < 0 || idx >= g_links.count)
                        {
                            fprintf(stderr, "[interactive] invalid link index\n");
                            continue;
                        }
                        strncpy(current_spec, g_links.specs[idx], sizeof(current_spec) - 1);
                        current_spec[sizeof(current_spec) - 1] = '\0';
                        if (port.ops && port.ops->close)
                            port.ops->close(&port);
                        int attempts = 0;
                        for (;;)
                        {
                            if (port_open_from_spec(&port, current_spec))
                                break;
                            if (!wait_enabled)
                                break;
                            attempts++;
                            if (retry_max > 0 && attempts >= retry_max)
                                break;
                            fprintf(stderr, "[interactive] connect failed: %s. Retrying in %d ms...\n", current_spec, retry_ms);
                            sleep_ms(retry_ms);
                        }
                        pfd = (port.ops && port.ops->get_recv_fd) ? port.ops->get_recv_fd(&port) : -1;
                        if (pfd >= 0)
                            fprintf(stderr, "[interactive] connected to %s\n", current_spec);
                        else
                            fprintf(stderr, "[interactive] connect failed: %s\n", current_spec);
                        continue;
                    }
                    if (strncmp(inbuf, "/loadlinks ", 11) == 0)
                    {
                        const char *path = inbuf + 11;
                        while (*path == ' ' || *path == '\t')
                            path++;
                        int n = links_load_from_file(&g_links, path);
                        fprintf(stderr, "[interactive] loaded %d links from %s\n", n, path);
                        continue;
                    }
                    if (strcmp(inbuf, "/help") == 0)
                    {
                        fprintf(stderr, "Commands: /connect <spec> | /reconnect | /links | /link <index> | /loadlinks <path> | /file <path> | /proto on|off | /quit | /exit\n");
                        fprintf(stderr, "Spec examples: telnet://host:port | tcp://host:port | host:port | stdio\n");
                        continue;
                    }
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
    port_list_free();

    return 0;
}
