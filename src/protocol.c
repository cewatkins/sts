// Minimal protocol auto-replies for convenience while porting
#include "include/ports.h"
#include "include/protocol.h"
#include <string.h>

int protocol_autoreply_on_incoming(struct Port *port, const char *line)
{
    if (!port || !port->ops || !line)
        return 0;
    // Reply to PING with PONG
    if (strncmp(line, "PING", 4) == 0)
    {
        if (port->ops->send_line)
            port->ops->send_line(port, "PONG");
        if (port->ops->flush)
            port->ops->flush(port);
        return 1;
    }
    return 0;
}
