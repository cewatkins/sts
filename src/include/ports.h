// Generic ports abstraction for the portable STS scaffold
#pragma once

#include <stddef.h>

typedef struct PortOps PortOps;
typedef struct Port Port;

struct PortOps
{
    int (*open)(Port *p, const char *spec);
    void (*close)(Port *p);
    int (*send_line)(Port *p, const char *line);      // send a textual line
    int (*recv_line)(Port *p, char *buf, size_t cap); // receive into buf; returns length or -1
    void (*flush)(Port *p);
    // Optional: return a pollable file descriptor for incoming data.
    // Return -1 if not supported.
    int (*get_recv_fd)(Port *p);
};

struct Port
{
    const PortOps *ops;
    void *state; // backend-specific state
};

// stdio backend
int port_stdio_open(Port *p, const char *spec);
void port_stdio_close(Port *p);
int port_stdio_send_line(Port *p, const char *line);
int port_stdio_recv_line(Port *p, char *buf, size_t cap);
void port_stdio_flush(Port *p);

// tcp backend
int port_tcp_open(Port *p, const char *spec); // spec: tcp://host:port
void port_tcp_close(Port *p);
int port_tcp_send_line(Port *p, const char *line);
int port_tcp_recv_line(Port *p, char *buf, size_t cap);
void port_tcp_flush(Port *p);

// telnet backend
int port_telnet_open(Port *p, const char *spec); // spec: telnet://host:port
void port_telnet_close(Port *p);
int port_telnet_send_line(Port *p, const char *line);
int port_telnet_recv_line(Port *p, char *buf, size_t cap);
void port_telnet_flush(Port *p);

// factory
int port_open_from_spec(Port *p, const char *spec); // returns 1=ok,0=fail
