// Session helpers: portable stubs mirroring observed behaviors
#include "include/sts.h"
#include "include/ports.h"
#include <stdio.h>

static void draw_banner_like(struct Port *port, unsigned code)
{
    // Placeholder for FUN_4f3c_0089-style draw; route via port if available.
    char line[128];
    snprintf(line, sizeof(line), "[draw] banner code=%u", code);
    if (port && port->ops && port->ops->send_line)
        port->ops->send_line(port, line);
    else
        fprintf(stdout, "%s\n", line);
}

static void emit_alert_like(struct Port *port, unsigned code)
{
    // Placeholder for FUN_5799_0b39/0bc6 alert/dispatch; route via port if available.
    char line[128];
    snprintf(line, sizeof(line), "[alert] code=%u", code);
    if (port && port->ops && port->ops->send_line)
        port->ops->send_line(port, line);
    else
        fprintf(stdout, "%s\n", line);
}

void session_init_and_show_counter(Session *sess, struct Port *port)
{
    if (!sess)
        return;
    sess->activeFlag = 1;
    // Initialize placeholder fields analogous to +0x4beb etc.
    // Note: We omit hardware/protection interactions.

    if (sess->counter < 0)
    {
        // Draw and alert when counter is negative
        draw_banner_like(port, (unsigned)(sess->counter));
        emit_alert_like(port, 0x241f); // placeholder code
        return;
    }

    uint8_t buf[256];
    lpstr_build_with_padding(0xff, buf, sess->counter, (sess->counter < 0 ? 100 : 101), ' ');
    // Send via port or stdout
    char line[512];
    snprintf(line, sizeof(line), "[counter] %.*s", buf[0], (const char *)(buf + 1));
    if (port && port->ops && port->ops->send_line)
        port->ops->send_line(port, line);
    else
        fprintf(stdout, "%s\n", line);
}

void session_check_and_render_counter(Session *sess, struct Port *port)
{
    if (!sess)
        return;

    // If limit < 100, perform a render+alert path (placeholder mapping of behavior)
    if (sess->limit < 100)
    {
        uint8_t tmp[256];
        lpstr_build_with_padding(0xff, tmp, sess->counter, (sess->counter < 0 ? 100 : 101), ' ');
        char line[512];
        snprintf(line, sizeof(line), "[render] %.*s", tmp[0], (const char *)(tmp + 1));
        if (port && port->ops && port->ops->send_line)
            port->ops->send_line(port, line);
        else
            fprintf(stdout, "%s\n", line);
        emit_alert_like(port, 0x2102);
    }

    // Threshold/alertFlag interactions (simplified):
    if (sess->alertFlag == 0)
    {
        if (sess->threshold > 0x7e)
        {
            emit_alert_like(port, 0x210b);
        }
        if (sess->counter < 0)
        {
            emit_alert_like(port, 0x210a);
        }
        // Always show a padded counter in this path
        uint8_t buf[256];
        lpstr_build_with_padding(0xff, buf, sess->counter, (sess->counter < 0 ? 100 : 101), ' ');
        char line2[512];
        snprintf(line2, sizeof(line2), "[counter] %.*s", buf[0], (const char *)(buf + 1));
        if (port && port->ops && port->ops->send_line)
            port->ops->send_line(port, line2);
        else
            fprintf(stdout, "%s\n", line2);
        emit_alert_like(port, 0x210a);
    }
}
