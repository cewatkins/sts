// Ports factory: choose backend based on a spec string
#include "include/ports.h"
#include <string.h>
#include <stdio.h>

static int starts_with(const char *s, const char *pfx)
{
    if (!s || !pfx)
        return 0;
    size_t lp = 0;
    while (pfx[lp] != '\0')
        lp++;
    for (size_t i = 0; i < lp; ++i)
    {
        if (s[i] != pfx[i])
            return 0;
    }
    return 1;
}

int port_open_from_spec(Port *p, const char *spec)
{
    if (!spec || spec[0] == '\0' || strcmp(spec, "stdio") == 0)
    {
        return port_stdio_open(p, spec);
    }
    // Shorthand: host:port (no scheme) -> telnet://host:port
    if (!strstr(spec, "://"))
    {
        const char *colon = strrchr(spec, ':');
        if (colon && colon != spec && colon[1] != '\0')
        {
            char buf[512];
            snprintf(buf, sizeof(buf), "telnet://%s", spec);
            return port_telnet_open(p, buf);
        }
    } 
    if (starts_with(spec, "ddial://"))
    {
        // Legacy protocol mapping: ddial://host[:port] -> telnet://host:port (default 1978)
        // This block can be extended for other legacy protocols.
        const char *hp = spec + 8; // skip "ddial://"
        char host[256] = {0};
        char portbuf[64] = {0};
        const char *colon = strrchr(hp, ':');
        if (colon) {
            size_t hlen = (size_t)(colon - hp);
            if (hlen >= sizeof(host)) hlen = sizeof(host) - 1;
            memcpy(host, hp, hlen);
            host[hlen] = '\0';
            if (*(colon + 1)) {
                snprintf(portbuf, sizeof(portbuf), "%s", colon + 1);
            } else {
                snprintf(portbuf, sizeof(portbuf), "%d", 1978);
            }
        } else {
            snprintf(host, sizeof(host), "%s", hp);
            snprintf(portbuf, sizeof(portbuf), "%d", 1978);
        }
        // Compose telnet spec for legacy protocol interop
        char telnetSpec[512];
        snprintf(telnetSpec, sizeof(telnetSpec), "telnet://%s:%s", host, portbuf);
        // Future: set legacy-specific options here if needed
        return port_telnet_open(p, telnetSpec);
    }
    if (starts_with(spec, "telnet://"))
    {
        return port_telnet_open(p, spec);
    }
    if (starts_with(spec, "tcp://"))
    {
        return port_tcp_open(p, spec);
    }
    // fallback to stdio
    return port_stdio_open(p, spec);
}
