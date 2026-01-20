// Multi-protocol BBS server implementation
#include "bbs_server.h"
#include "include/protocol.h"
#include "bbs_core.h"
#include "bbs_commands.h"
#include "include/ports.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <time.h>

#define MAX_CONNECTIONS 64
#define MAX_LISTENERS 8
#define BBS_PORT_DEFAULT 8888

typedef struct {
    int fd;
    Protocol protocol;
    uint8_t channel;  // BBS channel assigned to this connection
    time_t last_activity;
    int authenticated;
    char username[32];
    char client_ip[INET_ADDRSTRLEN];
    char cmd_buffer[256];  // Command line buffer
    size_t cmd_len;        // Current buffer length
} BBSConnection;

typedef struct {
    int server_fd;
    int port;
    ProtocolType default_protocol;
    BBSConnection connections[MAX_CONNECTIONS];
    int connection_count;
    fd_set master_fds;
    int max_fd;
} BBSServer;

// Global server instance
static BBSServer g_bbs_server = {0};

// Signal handler for clean shutdown
static volatile int g_shutdown = 0;
static void signal_handler(int sig) {
    fprintf(stderr, "[bbs-server] Received signal %d, shutting down\n", sig);
    g_shutdown = 1;
}

// Initialize BBS server
int bbs_server_init(int port, ProtocolType default_proto) {
    memset(&g_bbs_server, 0, sizeof(g_bbs_server));
    g_bbs_server.port = port ? port : BBS_PORT_DEFAULT;
    g_bbs_server.default_protocol = default_proto;

    fprintf(stderr, "[bbs-server] Initializing server on port %d\n", g_bbs_server.port);

    // Create listening socket
    g_bbs_server.server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (g_bbs_server.server_fd < 0) {
        perror("socket");
        return 0;
    }

    // Allow address reuse
    int opt = 1;
    if (setsockopt(g_bbs_server.server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(g_bbs_server.server_fd);
        return 0;
    }

    // Bind to port
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(g_bbs_server.port);

    if (bind(g_bbs_server.server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(g_bbs_server.server_fd);
        return 0;
    }

    // Listen
    if (listen(g_bbs_server.server_fd, 10) < 0) {
        perror("listen");
        close(g_bbs_server.server_fd);
        return 0;
    }

    // Initialize FD set
    FD_ZERO(&g_bbs_server.master_fds);
    FD_SET(g_bbs_server.server_fd, &g_bbs_server.master_fds);
    g_bbs_server.max_fd = g_bbs_server.server_fd;

    fprintf(stderr, "[bbs-server] server_fd=%d, max_fd=%d\n", g_bbs_server.server_fd, g_bbs_server.max_fd);

    // Initialize BBS core
    bbs_init();
    bbs_commands_init();

    // Setup signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGHUP, signal_handler);  // Ignore SIGHUP for background operation

    fprintf(stderr, "[bbs-server] Listening on port %d\n", g_bbs_server.port);
    return 1;
}

// Find free connection slot
static int find_free_connection(void) {
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (g_bbs_server.connections[i].fd == 0) {
            return i;
        }
    }
    return -1;
}

// Accept new connection
static void accept_connection(void) {
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);

    int client_fd = accept(g_bbs_server.server_fd, (struct sockaddr*)&client_addr, &addr_len);
    if (client_fd < 0) {
        perror("accept");
        return;
    }

    int slot = find_free_connection();
    if (slot < 0) {
        fprintf(stderr, "[bbs-server] Connection refused - max connections reached\n");
        close(client_fd);
        return;
    }

    // Initialize connection
    BBSConnection *conn = &g_bbs_server.connections[slot];
    memset(conn, 0, sizeof(BBSConnection));

    conn->fd = client_fd;
    conn->channel = slot + 1; // slot 0 is console
    conn->last_activity = time(NULL);
    strcpy(conn->username, "guest");
    strcpy(conn->client_ip, inet_ntoa(client_addr.sin_addr));

    // Initialize protocol based on default type
    int proto_init_ok = 0;
    switch (g_bbs_server.default_protocol) {
        case PROTOCOL_TELNET:
            proto_init_ok = protocol_init_telnet(&conn->protocol, NULL);
            break;
        case PROTOCOL_WEBSOCKET:
            proto_init_ok = protocol_init_websocket(&conn->protocol, NULL);
            break;
        case PROTOCOL_DEFACTO:
            proto_init_ok = protocol_init_defacto(&conn->protocol, NULL);
            break;
        case PROTOCOL_TRIFECTA:
            proto_init_ok = protocol_init_trifecta(&conn->protocol, NULL);
            break;
        case PROTOCOL_RAW_TCP:
        default:
            proto_init_ok = protocol_init_raw_tcp(&conn->protocol, NULL);
            break;
    }

    if (!proto_init_ok) {
        fprintf(stderr, "[bbs-server] Failed to initialize protocol type %d\n", g_bbs_server.default_protocol);
        close(client_fd);
        return;
    }

    conn->protocol.fd = client_fd;
    conn->protocol.active = 1;

    // Connect to BBS
    bbs_channel_connect(conn->channel);

    // Add to FD set
    FD_SET(client_fd, &g_bbs_server.master_fds);
    if (client_fd > g_bbs_server.max_fd) {
        g_bbs_server.max_fd = client_fd;
    }

    g_bbs_server.connection_count++;

    fprintf(stderr, "[bbs-server] New connection from %s:%d (channel %d)\n",
            conn->client_ip, ntohs(client_addr.sin_port), conn->channel);

    // Send welcome message
    const char *welcome = "Welcome to STS BBS Server\r\nType /help for commands\r\n";
    protocol_write(&conn->protocol, (const uint8_t*)welcome, strlen(welcome));
}

// Close connection
static void close_connection(int slot) {
    BBSConnection *conn = &g_bbs_server.connections[slot];

    if (conn->fd > 0) {
        FD_CLR(conn->fd, &g_bbs_server.master_fds);
        close(conn->fd);
    }

    if (conn->channel > 0) {
        bbs_channel_disconnect(conn->channel);
    }

    protocol_cleanup(&conn->protocol);

    fprintf(stderr, "[bbs-server] Connection closed for channel %d\n", conn->channel);

    memset(conn, 0, sizeof(BBSConnection));
    g_bbs_server.connection_count--;
}

// Handle client data
static void handle_client_data(int slot) {
    BBSConnection *conn = &g_bbs_server.connections[slot];
    if (conn->fd == 0) return;

    uint8_t buffer[1024];
    ssize_t bytes_read;

    // Read data through protocol
    bytes_read = protocol_read(&conn->protocol, buffer, sizeof(buffer));
    if (bytes_read <= 0) {
        if (bytes_read < 0) {
            perror("protocol_read");
        }
        close_connection(slot);
        return;
    }

    conn->last_activity = time(NULL);

    // Process input - accumulate command lines
    for (ssize_t i = 0; i < bytes_read; i++) {
        char ch = buffer[i];

        // Handle backspace
        if (ch == '\b' || ch == 127) {
            if (conn->cmd_len > 0) {
                conn->cmd_len--;
            }
            continue;
        }

        // Ignore other control chars except CR/LF
        if (ch < 32 && ch != '\r' && ch != '\n') {
            continue;
        }

        // Add to buffer
        if (conn->cmd_len < sizeof(conn->cmd_buffer) - 1) {
            conn->cmd_buffer[conn->cmd_len++] = ch;
        }

        // Process on newline
        if (ch == '\r' || ch == '\n') {
            if (conn->cmd_len > 1) { // More than just the newline
                conn->cmd_buffer[conn->cmd_len - 1] = '\0'; // Remove newline

                // Check if it's a command
                if (conn->cmd_buffer[0] == '/' || strcasecmp(conn->cmd_buffer, "S") == 0 ||
                    strcasecmp(conn->cmd_buffer, "I") == 0 || strcasecmp(conn->cmd_buffer, "M") == 0) {
                    // Create a dummy Port for commands
                    struct Port dummy_port = {0};
                    dummy_port.state = &conn->fd; // For output
                    dummy_port.ops = NULL; // Will use protocol_write

                    // Handle command
                    bbs_commands_handle(conn->channel, conn->cmd_buffer, &conn->protocol);
                } else {
                    // Process as BBS input chars
                    for (size_t j = 0; j < conn->cmd_len; j++) {
                        bbs_process_input_char((uint8_t)conn->cmd_buffer[j], conn->channel);
                    }
                }
            }
            conn->cmd_len = 0; // Reset buffer
        }
    }

    // Send any pending output
    bbs_channel_flush_output(conn->channel);
}

// Send BBS output to client
static void send_bbs_output(int slot) {
    BBSConnection *conn = &g_bbs_server.connections[slot];
    if (conn->fd == 0) return;

    uint8_t buffer[1024];
    size_t bytes_to_send;

    // Get output from BBS channel
    bytes_to_send = bbs_channel_get_output(conn->channel, buffer, sizeof(buffer));
    if (bytes_to_send == 0) {
        return;
    }

    // Send through protocol
    ssize_t bytes_sent = protocol_write(&conn->protocol, buffer, bytes_to_send);
    if (bytes_sent < 0) {
        perror("protocol_write");
        close_connection(slot);
        return;
    }

    // If not all data was sent, we'll try again on next iteration
    // For now, just discard unsent data (simple implementation)
    // In a full implementation, we'd buffer this
}

// Main server loop
void bbs_server_run(void) {
    fprintf(stderr, "[bbs-server] Server running. Press Ctrl+C to stop.\n");

    while (!g_shutdown) {
        fd_set read_fds = g_bbs_server.master_fds;
        struct timeval timeout = {1, 0}; // 1 second timeout

        int activity = select(g_bbs_server.max_fd + 1, &read_fds, NULL, NULL, &timeout);
        fprintf(stderr, "[bbs-server] select returned %d, max_fd=%d, server_fd=%d\n", activity, g_bbs_server.max_fd, g_bbs_server.server_fd);
        if (activity < 0) {
            fprintf(stderr, "[bbs-server] select failed: %s\n", strerror(errno));
            if (errno == EINTR) {
                fprintf(stderr, "[bbs-server] Received signal, shutting down\n");
                continue;
            }
            perror("select");
            break;
        }

        if (activity == 0) {
            // Timeout - could check for inactive connections here
            static int count = 0;
            if (++count % 10 == 0) { // Every 10 seconds
                fprintf(stderr, "[bbs-server] Still running... (%d connections)\n", g_bbs_server.connection_count);
            }
            continue;
        }

        // Check for new connections
        if (FD_ISSET(g_bbs_server.server_fd, &read_fds)) {
            accept_connection();
        }

        // Check existing connections
        for (int i = 0; i < MAX_CONNECTIONS; i++) {
            BBSConnection *conn = &g_bbs_server.connections[i];
            if (conn->fd <= 0) continue;

            if (FD_ISSET(conn->fd, &read_fds)) {
                handle_client_data(i);
            }
        }

        // Send pending output to all connections
        for (int i = 0; i < MAX_CONNECTIONS; i++) {
            if (g_bbs_server.connections[i].fd > 0) {
                send_bbs_output(i);
            }
        }
    }

    fprintf(stderr, "[bbs-server] Exiting server loop, g_shutdown=%d\n", g_shutdown);
    fprintf(stderr, "[bbs-server] Shutting down...\n");
}

// Cleanup server
void bbs_server_cleanup(void) {
    // Close all connections
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        BBSConnection *conn = &g_bbs_server.connections[i];
        if (conn->fd > 0) {
            close_connection(i);
        }
    }

    if (g_bbs_server.server_fd > 0) {
        close(g_bbs_server.server_fd);
    }

    fprintf(stderr, "[bbs-server] Cleanup complete\n");
}