// Comprehensive protocol abstraction layer for BBS/media/defacto/trifecta protocols
#include "include/protocol.h"
#include "include/ports.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

// WebSocket protocol constants
#define WS_OPCODE_CONTINUATION 0x0
#define WS_OPCODE_TEXT 0x1
#define WS_OPCODE_BINARY 0x2
#define WS_OPCODE_CLOSE 0x8
#define WS_OPCODE_PING 0x9
#define WS_OPCODE_PONG 0xA

// Protocol-specific state structures
typedef struct {
    int negotiated;  // Telnet negotiation complete
    int echo_mode;   // Local echo state
    int charset_negotiated;
} TelnetState;

typedef struct {
    int handshake_complete;
    int fragmented;
    uint8_t mask_key[4];
    size_t frame_size;
} WebSocketState;

typedef struct {
    uint32_t peer_id;
    uint8_t session_key[32];
    int authenticated;
} DefactoState;

typedef struct {
    uint8_t hash_state[64];
    uint32_t sequence;
    int synchronized;
} TrifectaState;

// Protocol operations implementations
static const ProtocolOps TELNET_OPS;
static const ProtocolOps WEBSOCKET_OPS;
static const ProtocolOps DEFACTO_OPS;
static const ProtocolOps TRIFECTA_OPS;
static const ProtocolOps RAW_TCP_OPS;

// Protocol registry
const ProtocolOps *protocol_get_ops(ProtocolType type) {
    switch (type) {
        case PROTOCOL_TELNET: return &TELNET_OPS;
        case PROTOCOL_WEBSOCKET: return &WEBSOCKET_OPS;
        case PROTOCOL_DEFACTO: return &DEFACTO_OPS;
        case PROTOCOL_TRIFECTA: return &TRIFECTA_OPS;
        case PROTOCOL_RAW_TCP: return &RAW_TCP_OPS;
        default: return NULL;
    }
}

// Protocol detection based on initial data
ProtocolType protocol_detect(Port *port, const char *initial_data, size_t len) {
    (void)port;  // Reserved for future protocol negotiation
    if (!initial_data || len == 0) return PROTOCOL_UNKNOWN;

    // WebSocket handshake detection
    if (len > 20 && strncasecmp(initial_data, "GET ", 4) == 0) {
        if (strstr(initial_data, "Upgrade: websocket")) {
            return PROTOCOL_WEBSOCKET;
        }
    }

    // Defacto protocol detection (custom header)
    if (len >= 8 && memcmp(initial_data, "DEFACTO:", 8) == 0) {
        return PROTOCOL_DEFACTO;
    }

    // Trifecta protocol detection (hash-based)
    if (len >= 4 && memcmp(initial_data, "TRI:", 4) == 0) {
        return PROTOCOL_TRIFECTA;
    }

    // Telnet IAC detection
    if (len > 0 && (unsigned char)initial_data[0] == 255) {
        return PROTOCOL_TELNET;
    }

    // Default to raw TCP
    return PROTOCOL_RAW_TCP;
}

// Telnet protocol implementation
static int telnet_init(Protocol *proto, const char *config) {
    (void)config;  // Reserved for future telnet options parsing
    TelnetState *state = calloc(1, sizeof(TelnetState));
    if (!state) return 0;

    proto->capabilities = PROTOCOL_CAP_TEXT | PROTOCOL_CAP_MULTICHAN;
    proto->state = state;
    proto->active = 1;

    // Parse config if provided
    if (config) {
        // Parse telnet-specific options
    }

    return 1;
}

static void telnet_cleanup(Protocol *proto) {
    if (proto->state) {
        free(proto->state);
        proto->state = NULL;
    }
}

static int telnet_negotiate(Protocol *proto, Port *port) {
    (void)port;  // Telnet negotiation; port not needed for current implementation
    TelnetState *state = proto->state;
    if (state->negotiated) return 1;

    // Send basic telnet negotiations
    // For now, just mark as negotiated
    state->negotiated = 1;
    return 1;
}

static int telnet_send_frame(Protocol *proto, Port *port, const void *data, size_t len, int binary) {
    (void)proto; // Unused for basic telnet
    if (!port->ops->send_line) return 0;

    // For text data, send as line
    if (!binary && len > 0) {
        char *line = malloc(len + 1);
        if (!line) return 0;
        memcpy(line, data, len);
        line[len] = '\0';
        int result = port->ops->send_line(port, line);
        free(line);
        return result;
    }

    // For binary data, we'd need raw send - not implemented in current Port API
    return 0;
}

static int telnet_recv_frame(Protocol *proto, Port *port, void *buf, size_t cap, int *binary) {
    (void)proto; // Unused for basic telnet
    if (!port->ops->recv_line) return -1;

    int len = port->ops->recv_line(port, buf, cap);
    if (binary) *binary = 0; // Telnet is text-based
    return len;
}

static int telnet_get_fd(Protocol *proto) {
    (void)proto;
    return -1; // Not implemented
}

static const ProtocolOps TELNET_OPS = {
    .init = telnet_init,
    .cleanup = telnet_cleanup,
    .negotiate = telnet_negotiate,
    .send_frame = telnet_send_frame,
    .recv_frame = telnet_recv_frame,
    .get_fd = telnet_get_fd,
};

// WebSocket protocol implementation (basic)
static int websocket_init(Protocol *proto, const char *config) {
    (void)config;  // Reserved for WebSocket options
    WebSocketState *state = calloc(1, sizeof(WebSocketState));
    if (!state) return 0;

    proto->capabilities = PROTOCOL_CAP_TEXT | PROTOCOL_CAP_BINARY | PROTOCOL_CAP_REALTIME;
    proto->state = state;
    proto->active = 1;

    return 1;
}

static void websocket_cleanup(Protocol *proto) {
    if (proto->state) {
        free(proto->state);
        proto->state = NULL;
    }
}

static int websocket_negotiate(Protocol *proto, Port *port) {
    (void)port;  // WebSocket negotiation; port not needed for current implementation
    WebSocketState *state = proto->state;
    if (state->handshake_complete) return 1;

    // Basic WebSocket handshake would go here
    // For now, just mark as complete
    state->handshake_complete = 1;
    return 1;
}

static int websocket_send_frame(Protocol *proto, Port *port, const void *data, size_t len, int binary) {
    (void)proto; (void)port; (void)data; (void)len; (void)binary;
    // WebSocket frame encoding would go here
    return 0; // Not implemented
}

static int websocket_recv_frame(Protocol *proto, Port *port, void *buf, size_t cap, int *binary) {
    (void)proto; (void)port; (void)buf; (void)cap; (void)binary;
    // WebSocket frame decoding would go here
    return -1; // Not implemented
}

static int websocket_get_fd(Protocol *proto) {
    (void)proto;
    return -1; // Not implemented
}

static const ProtocolOps WEBSOCKET_OPS = {
    .init = websocket_init,
    .cleanup = websocket_cleanup,
    .negotiate = websocket_negotiate,
    .send_frame = websocket_send_frame,
    .recv_frame = websocket_recv_frame,
    .get_fd = websocket_get_fd,
};

// Defacto protocol implementation (placeholder)
static int defacto_init(Protocol *proto, const char *config) {
    (void)config;  // Reserved for Defacto options
    DefactoState *state = calloc(1, sizeof(DefactoState));
    if (!state) return 0;

    proto->capabilities = PROTOCOL_CAP_TEXT | PROTOCOL_CAP_BINARY | PROTOCOL_CAP_ENCRYPT;
    proto->state = state;
    proto->active = 1;

    return 1;
}

static void defacto_cleanup(Protocol *proto) {
    if (proto->state) {
        free(proto->state);
        proto->state = NULL;
    }
}

static int defacto_negotiate(Protocol *proto, Port *port) {
    (void)proto; (void)port;
    return 1; // Placeholder
}

static int defacto_send_frame(Protocol *proto, Port *port, const void *data, size_t len, int binary) {
    (void)proto; (void)port; (void)data; (void)len; (void)binary;
    return 0; // Placeholder
}

static int defacto_recv_frame(Protocol *proto, Port *port, void *buf, size_t cap, int *binary) {
    (void)proto; (void)port; (void)buf; (void)cap; (void)binary;
    return -1; // Placeholder
}

static int defacto_get_fd(Protocol *proto) {
    (void)proto;
    return -1; // Placeholder
}

static const ProtocolOps DEFACTO_OPS = {
    .init = defacto_init,
    .cleanup = defacto_cleanup,
    .negotiate = defacto_negotiate,
    .send_frame = defacto_send_frame,
    .recv_frame = defacto_recv_frame,
    .get_fd = defacto_get_fd,
};

// Trifecta protocol implementation (placeholder)
static int trifecta_init(Protocol *proto, const char *config) {
    (void)config;  // Reserved for Trifecta options
    TrifectaState *state = calloc(1, sizeof(TrifectaState));
    if (!state) return 0;

    proto->capabilities = PROTOCOL_CAP_BINARY | PROTOCOL_CAP_ENCRYPT | PROTOCOL_CAP_COMPRESS;
    proto->state = state;
    proto->active = 1;

    return 1;
}

static void trifecta_cleanup(Protocol *proto) {
    if (proto->state) {
        free(proto->state);
        proto->state = NULL;
    }
}

static int trifecta_negotiate(Protocol *proto, Port *port) {
    (void)proto; (void)port;
    return 1; // Placeholder
}

static int trifecta_send_frame(Protocol *proto, Port *port, const void *data, size_t len, int binary) {
    (void)proto; (void)port; (void)data; (void)len; (void)binary;
    return 0; // Placeholder
}

static int trifecta_recv_frame(Protocol *proto, Port *port, void *buf, size_t cap, int *binary) {
    (void)proto; (void)port; (void)buf; (void)cap; (void)binary;
    return -1; // Placeholder
}

static int trifecta_get_fd(Protocol *proto) {
    (void)proto;
    return -1; // Placeholder
}

static const ProtocolOps TRIFECTA_OPS = {
    .init = trifecta_init,
    .cleanup = trifecta_cleanup,
    .negotiate = trifecta_negotiate,
    .send_frame = trifecta_send_frame,
    .recv_frame = trifecta_recv_frame,
    .get_fd = trifecta_get_fd,
};

// Raw TCP protocol implementation
static int raw_tcp_init(Protocol *proto, const char *config) {
    (void)config;
    proto->capabilities = PROTOCOL_CAP_TEXT | PROTOCOL_CAP_BINARY;
    proto->state = NULL;
    proto->active = 1;
    return 1;
}

static void raw_tcp_cleanup(Protocol *proto) {
    (void)proto; // No state to clean up
}

static int raw_tcp_negotiate(Protocol *proto, Port *port) {
    (void)proto; (void)port;
    return 1; // No negotiation needed
}

static int raw_tcp_send_frame(Protocol *proto, Port *port, const void *data, size_t len, int binary) {
    (void)proto; (void)binary;
    if (!port->ops->send_line) return 0;

    // Send as raw data - this is a limitation of current Port API
    char *line = malloc(len + 1);
    if (!line) return 0;
    memcpy(line, data, len);
    line[len] = '\0';
    int result = port->ops->send_line(port, line);
    free(line);
    return result;
}

static int raw_tcp_recv_frame(Protocol *proto, Port *port, void *buf, size_t cap, int *binary) {
    (void)proto;
    if (!port->ops->recv_line) return -1;

    int len = port->ops->recv_line(port, buf, cap);
    if (binary) *binary = 0; // Assume text
    return len;
}

static int raw_tcp_get_fd(Protocol *proto) {
    (void)proto;
    return -1; // Not implemented
}

static const ProtocolOps RAW_TCP_OPS = {
    .init = raw_tcp_init,
    .cleanup = raw_tcp_cleanup,
    .negotiate = raw_tcp_negotiate,
    .send_frame = raw_tcp_send_frame,
    .recv_frame = raw_tcp_recv_frame,
    .get_fd = raw_tcp_get_fd,
};

// Factory functions
int protocol_init_telnet(Protocol *proto, const char *config) {
    proto->type = PROTOCOL_TELNET;
    return telnet_init(proto, config);
}

int protocol_init_websocket(Protocol *proto, const char *config) {
    proto->type = PROTOCOL_WEBSOCKET;
    return websocket_init(proto, config);
}

int protocol_init_defacto(Protocol *proto, const char *config) {
    proto->type = PROTOCOL_DEFACTO;
    return defacto_init(proto, config);
}

int protocol_init_trifecta(Protocol *proto, const char *config) {
    proto->type = PROTOCOL_TRIFECTA;
    return trifecta_init(proto, config);
}

int protocol_init_raw_tcp(Protocol *proto, const char *config) {
    proto->type = PROTOCOL_RAW_TCP;
    return raw_tcp_init(proto, config);
}

// Configuration from environment variables
int protocol_config_from_env(Protocol *proto, const char *prefix) {
    (void)proto; (void)prefix;
    // Parse environment variables with given prefix
    // Implementation would read STS_PROTOCOL, STS_ENCRYPTION, etc.
    return 1;
}

// Legacy compatibility
int protocol_autoreply_on_incoming(struct Port *port, const char *line) {
    if (!port || !port->ops || !line) return 0;

    // Reply to PING with PONG
    if (strncmp(line, "PING", 4) == 0) {
        if (port->ops->send_line) port->ops->send_line(port, "PONG");
        if (port->ops->flush) port->ops->flush(port);
        return 1;
    }

    return 0;
}

// Direct protocol I/O functions for servers managing their own FDs
ssize_t protocol_read(Protocol *proto, void *buffer, size_t max_len) {
    if (!proto || !proto->active || proto->fd < 0) return -1;

    return read(proto->fd, buffer, max_len);
}

ssize_t protocol_write(Protocol *proto, const void *data, size_t len) {
    if (!proto || !proto->active || proto->fd < 0) return -1;

    return write(proto->fd, data, len);
}

void protocol_cleanup(Protocol *proto) {
    if (!proto) return;

    const ProtocolOps *ops = protocol_get_ops(proto->type);
    if (ops && ops->cleanup) {
        ops->cleanup(proto);
    }

    proto->active = 0;
    proto->state = NULL;
}
