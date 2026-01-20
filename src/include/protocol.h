// Protocol abstraction layer for BBS/media/defacto/trifecta protocols
#pragma once

#include "ports.h"
#include <stdint.h>
#include <stddef.h>
#include <unistd.h> // for ssize_t

// Protocol types
typedef enum {
    PROTOCOL_UNKNOWN = 0,
    PROTOCOL_TELNET,      // Traditional telnet with BBS extensions
    PROTOCOL_WEBSOCKET,   // WebSocket for modern web clients
    PROTOCOL_DEFACTO,     // Defacto protocol for peer-to-peer
    PROTOCOL_TRIFECTA,    // Trifecta hash protocol
    PROTOCOL_RAW_TCP,     // Raw TCP for custom implementations
} ProtocolType;

// Protocol capabilities
#define PROTOCOL_CAP_TEXT      (1 << 0)  // Text-based communication
#define PROTOCOL_CAP_BINARY    (1 << 1)  // Binary data support
#define PROTOCOL_CAP_REALTIME  (1 << 2)  // Real-time updates
#define PROTOCOL_CAP_ENCRYPT   (1 << 3)  // Encryption support
#define PROTOCOL_CAP_COMPRESS  (1 << 4)  // Compression support
#define PROTOCOL_CAP_MULTICHAN (1 << 5)  // Multi-channel support

// Protocol state
typedef struct {
    ProtocolType type;
    uint32_t capabilities;
    void *state;  // Protocol-specific state
    int fd;       // File descriptor for I/O
    int active;   // Connection active flag
} Protocol;

// Protocol operations
typedef struct {
    int (*init)(Protocol *proto, const char *config);
    void (*cleanup)(Protocol *proto);
    int (*negotiate)(Protocol *proto, Port *port);
    int (*send_frame)(Protocol *proto, Port *port, const void *data, size_t len, int binary);
    int (*recv_frame)(Protocol *proto, Port *port, void *buf, size_t cap, int *binary);
    int (*get_fd)(Protocol *proto);  // For select/poll
} ProtocolOps;

// Global protocol registry
extern const ProtocolOps *protocol_get_ops(ProtocolType type);

// Protocol detection and auto-negotiation
ProtocolType protocol_detect(Port *port, const char *initial_data, size_t len);

// Protocol factory functions
int protocol_init_telnet(Protocol *proto, const char *config);
int protocol_init_websocket(Protocol *proto, const char *config);
int protocol_init_defacto(Protocol *proto, const char *config);
int protocol_init_trifecta(Protocol *proto, const char *config);
int protocol_init_raw_tcp(Protocol *proto, const char *config);

// Direct protocol I/O functions (for servers that manage their own FDs)
ssize_t protocol_read(Protocol *proto, void *buffer, size_t max_len);
ssize_t protocol_write(Protocol *proto, const void *data, size_t len);
void protocol_cleanup(Protocol *proto);

// Protocol configuration from environment
int protocol_config_from_env(Protocol *proto, const char *prefix);

// Legacy compatibility - simple protocol helpers for STS client bridging
struct Port;
int protocol_autoreply_on_incoming(struct Port *port, const char *line);
