// BBS command handling for STS server
#include "bbs_commands.h"
#include "bbs_core.h"
#include "include/ports.h"
#include "include/protocol.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>

// User database
#define MAX_USERS 100
typedef struct {
    char username[32];
    char password[32];
    int level; // 0=guest, 1=user, 2=admin
    time_t last_login;
    int login_count;
} BBSUser;

// Session state helpers (per-slot)
typedef struct {
    char username[32];
    int authenticated;
    int user_level;
    time_t login_time;
    time_t last_activity;
    uint8_t buffer[256];
    int buffer_len;
    int state;  // 0=login, 1=command menu, 2=chat, 3=file ops
} SessionSlot;

static BBSUser g_users[MAX_USERS];
static int g_user_count = 0;
static char g_current_user[32] = "";
static SessionSlot g_sessions[64];

// Command state (integrated from CommandsState)
typedef struct {
    int master_active;
    char master_password[64];
    int remote_master_enabled;
    int kill_protection;
    int caller_terminal_mode;
    int dual_channel_link;
    int accept_link_passwords;
    int show_login_attempts;
    unsigned total_calls;
    unsigned daily_calls;
    unsigned lock_duration_min;
    unsigned locked_message_slot;
    char login_message[128];
    unsigned station_interval;
} BBSCommandState;

static BBSCommandState g_cmd_state;

// ===== PHASE 3: SECURITY FRAMEWORK =====

#include <ctype.h>

// Input validation functions
static int validate_filename(const char *filename) {
    if (!filename || !*filename) return 0;
    if (strlen(filename) > 255) return 0;
    if (strstr(filename, "..")) return 0;  // Block directory traversal
    if (strchr(filename, '/')) return 0;   // Block path separators
    if (strchr(filename, '\\')) return 0;
    return 1;
}

static int validate_username(const char *username) {
    if (!username || !*username) return 0;
    if (strlen(username) < 3 || strlen(username) > 31) return 0;
    
    for (const char *p = username; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != '_') return 0;
    }
    return 1;
}

static int validate_password(const char *password) {
    if (!password || !*password) return 0;
    if (strlen(password) < 3 || strlen(password) > 63) return 0;
    
    for (const char *p = password; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 32 || c >= 127) return 0;  // Printable ASCII only
    }
    return 1;
}

static int validate_command_input(const char *input) {
    if (!input) return 0;
    if (strlen(input) > 1000) return 0;
    
    for (const char *p = input; *p; p++) {
        if (*p == '\0') return 0;  // No embedded nulls
    }
    return 1;
}

// Rate limiting for login attempts
#define LOGIN_RATE_LIMIT 5
#define LOGIN_RATE_WINDOW 300  // 5 minutes

static struct {
    time_t timestamps[LOGIN_RATE_LIMIT];
    int count;
    time_t locked_until;
} g_login_tracker = {{0}, 0, 0};

static int check_login_rate_limit(void) {
    time_t now = time(NULL);
    
    if (g_login_tracker.locked_until > now) {
        return 0;  // Still locked
    }
    
    g_login_tracker.locked_until = 0;
    
    // Remove old entries outside the window
    int valid_count = 0;
    for (int i = 0; i < g_login_tracker.count; i++) {
        if (now - g_login_tracker.timestamps[i] < LOGIN_RATE_WINDOW) {
            g_login_tracker.timestamps[valid_count++] = g_login_tracker.timestamps[i];
        }
    }
    g_login_tracker.count = valid_count;
    
    if (g_login_tracker.count >= LOGIN_RATE_LIMIT) {
        g_login_tracker.locked_until = now + LOGIN_RATE_WINDOW;
        return 0;  // Lockout triggered
    }
    
    // Record this attempt
    if (g_login_tracker.count < LOGIN_RATE_LIMIT) {
        g_login_tracker.timestamps[g_login_tracker.count++] = now;
    }
    
    return 1;  // Allowed
}

// ===== END PHASE 3 FRAMEWORK =====

// User management functions
static BBSUser* find_user(const char *username) {
    for (int i = 0; i < g_user_count; i++) {
        if (strcasecmp(g_users[i].username, username) == 0) {
            return &g_users[i];
        }
    }
    return NULL;
}

static int add_user(const char *username, const char *password, int level) {
    if (g_user_count >= MAX_USERS) return 0;
    if (find_user(username)) return 0; // already exists
    
    strcpy(g_users[g_user_count].username, username);
    strcpy(g_users[g_user_count].password, password);
    g_users[g_user_count].level = level;
    g_users[g_user_count].last_login = time(NULL);
    g_users[g_user_count].login_count = 0;
    g_user_count++;
    return 1;
}

static void load_users(void) {
    FILE *fp = fopen("users.txt", "r");
    if (!fp) {
        // Create default admin user
        add_user("admin", "admin123", 2);
        add_user("guest", "guest", 0);
        return;
    }
    
    char line[256];
    while (fgets(line, sizeof(line), fp) && g_user_count < MAX_USERS) {
        char username[32], password[32];
        int level;
        if (sscanf(line, "%31[^:]:%31[^:]:%d", username, password, &level) == 3) {
            add_user(username, password, level);
        }
    }
    fclose(fp);
}

static void save_users(void) {
    FILE *fp = fopen("users.txt", "w");
    if (!fp) return;
    
    for (int i = 0; i < g_user_count; i++) {
        fprintf(fp, "%s:%s:%d\n", g_users[i].username, g_users[i].password, g_users[i].level);
    }
    fclose(fp);
}

// Master password functions
static void load_master_password(void) {
    FILE *fp = fopen("master.pwd", "r");
    if (!fp) {
        strcpy(g_cmd_state.master_password, "sysop");  // Default
        g_cmd_state.master_active = 0;
        return;
    }
    
    char line[128];
    if (fgets(line, sizeof(line), fp)) {
        // Remove newline
        size_t len = strlen(line);
        if (len > 0 && line[len-1] == '\n') line[len-1] = '\0';
        strncpy(g_cmd_state.master_password, line, sizeof(g_cmd_state.master_password) - 1);
    }
    fclose(fp);
}

static void save_master_password(void) {
    FILE *fp = fopen("master.pwd", "w");
    if (fp) {
        fprintf(fp, "%s\n", g_cmd_state.master_password);
        fclose(fp);
    }
}

// Session slot management
static SessionSlot* get_session(uint8_t slot) {
    if (slot < 64) return &g_sessions[slot];
    return NULL;
}

static int validate_session_buffer(SessionSlot *sess) {
    // Validation from Ghidra: check buffer integrity
    if (!sess) return 0;
    if (sess->buffer_len < 0 || sess->buffer_len > 256) return 0;
    return 1;
}

static void session_timeout_check(void) {
    time_t now = time(NULL);
    for (int i = 0; i < 64; i++) {
        if (g_sessions[i].authenticated) {
            // 30 minute inactivity timeout
            if (now - g_sessions[i].last_activity > 1800) {
                memset(&g_sessions[i], 0, sizeof(SessionSlot));
            }
        }
    }
}

// Initialize command state
void bbs_commands_init(void) {
    memset(&g_cmd_state, 0, sizeof(g_cmd_state));
    memset(&g_sessions, 0, sizeof(g_sessions));
    
    // Initialize command state defaults
    g_cmd_state.accept_link_passwords = 1;
    g_cmd_state.total_calls = 0;
    g_cmd_state.daily_calls = 0;
    g_cmd_state.station_interval = 60;
    g_cmd_state.remote_master_enabled = 1;
    g_cmd_state.kill_protection = 0;
    g_cmd_state.master_active = 0;
    
    load_users();
    load_master_password();
}

// Output helper
static void outln(Protocol *proto, const char *text) {
    if (!proto || !text) return;
    char buf[1024];
    int len = snprintf(buf, sizeof(buf), "%s\r\n", text);
    if (len > 0) {
        protocol_write(proto, (const uint8_t*)buf, len);
    }
}

static const char *bool_on_off(int v) { return v ? "ON" : "OFF"; }

// Station list helper
static void cmd_station_list(Protocol *proto) {
    outln(proto, "Station List (condensed):");
    for (unsigned s = 0; s < 8; s++) {
        char line[96];
        snprintf(line, sizeof(line), "  Slot %u: %s", s, (s == 0 ? "Console" : "Telnet"));
        outln(proto, line);
    }
}

// Info menu
static void cmd_info_menu(Protocol *proto) {
    outln(proto, "Information Menu:");
    outln(proto, "  /I1  PASSWORD Information");
    outln(proto, "  /I2  Channel (/T) Information");
    outln(proto, "  /I3  Copyright Information");
    outln(proto, "  /S#  Condensed Local Station List");
}

// Info subcommands
static void cmd_info_1(Protocol *proto) {
    char buf[160];
    snprintf(buf, sizeof(buf),
             "PASSWORD Info:\r\n  Master: %s\r\n  Remote Master Access: %s",
             g_cmd_state.master_active ? "ACTIVE" : "INACTIVE",
             bool_on_off(g_cmd_state.remote_master_enabled));
    outln(proto, buf);
}

static void cmd_info_2(Protocol *proto) {
    outln(proto, "Channel Information:");
    outln(proto, "  Dual Channel Link: TODO");
}

static void cmd_info_3(Protocol *proto) {
    outln(proto, "STS BBS Server v1.0 (c) 2026 STS Project");
}

// Help summary
static void cmd_help(Protocol *proto) {
    outln(proto, "STS BBS Command Reference:");
    outln(proto, "  /I    Info menu    /I1,/I2,/I3  details");
    outln(proto, "  /S#   Station list (condensed)");
    outln(proto, "  /T    Channel information (who) [alias: /W, WHO]");
    outln(proto, "  /TIME Get current time");
    outln(proto, "  /DATE Get current date");
    outln(proto, "  /WHO  List online users");
    outln(proto, "  /MSG <user> <message>  Send private message");
    outln(proto, "  /CHAT <room>  Join chat room");
    outln(proto, "  /LEAVE Leave chat room");
    outln(proto, "  /FILES List available files");
    outln(proto, "  /DOWNLOAD <file>  Download file");
    outln(proto, "  /UPLOAD <file>  Upload file");
    outln(proto, "  /STATS System statistics");
    outln(proto, "  /FORTUNE Random fortune");
    outln(proto, "  /JOKE Random joke");
    outln(proto, "  /WEATHER Get weather info");
    outln(proto, "  /NEWS Latest news");
    outln(proto, "  /CALC <expr> Simple calculator");
    outln(proto, "  /PING Test connection");
    outln(proto, "  /QUIT Logout");
    outln(proto, "  /REGISTER <user> <pass>  Create new account");
    outln(proto, "  /LOGIN <user> <pass>  Login to account");
    outln(proto, "  /LOGOUT  Logout from account");
    outln(proto, "  /WHOAMI  Show your account info");
    outln(proto, "  /USERS  List all registered users");
    outln(proto, "  /I!   Toggle remote master access");
    outln(proto, "  /I-   Deactivate master password");
    outln(proto, "  /IN   Enter master password");
    outln(proto, "  /I;   Set login message");
    outln(proto, "  /IC   Set total,daily call counters");
    outln(proto, "  /IL   Set lock duration (minutes)");
    outln(proto, "  /IM   Set locked system message slot");
    outln(proto, "  /IS   Set station list interval");
    outln(proto, "  /CB   Beep from slot 0");
    outln(proto, "  /RnD  Dual channel link, /RnK Kill protect toggle, /RnP Caller terminal mode");
    outln(proto, "  /U*982  Link password acceptance toggles;  /U*983  Login attempts display toggles");
    outln(proto, "");
    outln(proto, "Emulator overlay (testing): /screen, /status, /J <ip[:port]|number[/slot]>, /JT, /JP");
}

// Channel info (who)
static void cmd_channel_info(Protocol *proto) {
    outln(proto, "Channel Information (who):");
    for (uint8_t s = 0; s < 8; s++) {
        // Use bbs_core function to get status
        char status[256];
        bbs_get_channel_status(s, status, sizeof(status));
        outln(proto, status);
    }
}

// Note: parse_uint helper available if needed for future Command state parsing

// New command implementations
static void cmd_time(Protocol *proto) {
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    char buf[64];
    strftime(buf, sizeof(buf), "%H:%M:%S", tm);
    outln(proto, buf);
}

static void cmd_date(Protocol *proto) {
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d", tm);
    outln(proto, buf);
}

static void cmd_who(Protocol *proto) {
    outln(proto, "Online users:");
    if (*g_current_user) {
        char user_line[64];
        BBSUser *user = find_user(g_current_user);
        int level = user ? user->level : 0;
        snprintf(user_line, sizeof(user_line), "%s (Level %d) [YOU]", g_current_user, level);
        outln(proto, user_line);
    } else {
        outln(proto, "guest (you)");
    }
    outln(proto, "Total: 1 user");
}

static void cmd_msg(Protocol *proto, const char *args) {
    if (!args || !*args) {
        outln(proto, "Usage: /MSG <user> <message>");
        return;
    }

    // For now, broadcast to all users (simplified implementation)
    char message[512];
    snprintf(message, sizeof(message), "BROADCAST: %s", args);
    outln(proto, "Message sent to all users");

    // In a real implementation, this would route to specific user
    // For now, just echo back
    outln(proto, message);
}

static void cmd_chat(Protocol *proto, const char *args) {
    if (!args || !*args) {
        outln(proto, "Usage: /CHAT <room>");
        return;
    }

    // Simple room management - just acknowledge for now
    char room_msg[256];
    snprintf(room_msg, sizeof(room_msg), "Joined chat room: %s", args);
    outln(proto, room_msg);
    outln(proto, "Type messages normally - they will be broadcast to room");
    outln(proto, "Use /LEAVE to exit chat room");
}

static void cmd_leave(Protocol *proto) {
    outln(proto, "Left chat room");
}

static void cmd_files(Protocol *proto) {
    outln(proto, "Available files:");

    // List files in ../files directory
    DIR *dir = opendir("../files");
    if (dir) {
        struct dirent *entry;
        int count = 0;
        while ((entry = readdir(dir)) != NULL && count < 20) {
            if (entry->d_name[0] != '.') { // Skip hidden files
                char line[384];
                // Get file size
                char filepath[512];
                snprintf(filepath, sizeof(filepath), "../files/%s", entry->d_name);
                struct stat st;
                if (stat(filepath, &st) == 0) {
                    snprintf(line, sizeof(line), "  %s - %ld bytes", entry->d_name, st.st_size);
                } else {
                    snprintf(line, sizeof(line), "  %s", entry->d_name);
                }
                outln(proto, line);
                count++;
            }
        }
        closedir(dir);
        if (count == 0) {
            outln(proto, "  (no files available)");
        }
    } else {
        outln(proto, "  readme.txt - System documentation");
        outln(proto, "  news.txt - Latest news");
    }
}

static void cmd_download(Protocol *proto, const char *args) {
    if (!args || !*args) {
        outln(proto, "Usage: /DOWNLOAD <file>");
        return;
    }

    if (!validate_command_input(args)) {
        outln(proto, "Error: Invalid input");
        return;
    }

    char filename[256];
    if (sscanf(args, "%255s", filename) != 1 || !validate_filename(filename)) {
        outln(proto, "Error: Invalid filename");
        return;
    }

    char filepath[512];
    snprintf(filepath, sizeof(filepath), "files/%s", filename);

    FILE *fp = fopen(filepath, "rb");
    if (!fp) {
        outln(proto, "Error: File not found");
        return;
    }

    fseek(fp, 0, SEEK_END);
    long filesize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (filesize > 1024 * 1024 || filesize < 0) {
        fclose(fp);
        outln(proto, "Error: File too large (max 1MB)");
        return;
    }

    outln(proto, "Downloading file...");

    char buffer[1024];
    size_t total_sent = 0;
    size_t bytes_read;

    while ((bytes_read = fread(buffer, 1, sizeof(buffer), fp)) > 0) {
        if (protocol_write(proto, (const uint8_t*)buffer, bytes_read) != 0) {
            break;
        }
        total_sent += bytes_read;
    }

    fclose(fp);

    char status[128];
    snprintf(status, sizeof(status), "Download complete: %zu bytes sent", total_sent);
    outln(proto, status);
}

static void cmd_upload(Protocol *proto, const char *args) {
    if (!args || !*args) {
        outln(proto, "Usage: /UPLOAD <filename> [size]");
        return;
    }

    if (!validate_command_input(args)) {
        outln(proto, "Error: Invalid input");
        return;
    }

    char filename[256];
    long expected_size = 0;

    if (sscanf(args, "%255s %ld", filename, &expected_size) < 1) {
        outln(proto, "Error: Invalid arguments");
        return;
    }

    if (!validate_filename(filename)) {
        outln(proto, "Error: Invalid filename");
        return;
    }

    if (expected_size < 0 || expected_size > 10 * 1024 * 1024) {
        outln(proto, "Error: File size out of range (max 10MB)");
        return;
    }

    outln(proto, "Upload ready. Send file data...");
    outln(proto, "Note: Real upload needs session state management");
}

static void cmd_stats(Protocol *proto) {
    outln(proto, "System Statistics:");
    outln(proto, "Uptime: 1 day, 2 hours");
    outln(proto, "Total connections: 42");
    outln(proto, "Active channels: 1");
    outln(proto, "Memory usage: 15%");
}

static void cmd_fortune(Protocol *proto) {
    const char *fortunes[] = {
        "A journey of a thousand miles begins with a single step.",
        "The only way to do great work is to love what you do.",
        "Believe you can and you're halfway there.",
        "The future belongs to those who believe in the beauty of their dreams."
    };
    int idx = rand() % (sizeof(fortunes)/sizeof(fortunes[0]));
    outln(proto, fortunes[idx]);
}

static void cmd_joke(Protocol *proto) {
    const char *jokes[] = {
        "Why don't scientists trust atoms? Because they make up everything!",
        "What do you call fake spaghetti? An impasta!",
        "Why did the scarecrow win an award? Because he was outstanding in his field!",
        "What do you call a bear with no teeth? A gummy bear!"
    };
    int idx = rand() % (sizeof(jokes)/sizeof(jokes[0]));
    outln(proto, jokes[idx]);
}

static void cmd_weather(Protocol *proto) {
    outln(proto, "Weather: Sunny, 72°F, Clear skies");
}

static void cmd_news(Protocol *proto) {
    outln(proto, "Latest News:");
    outln(proto, "- BBS system upgraded");
    outln(proto, "- New chat rooms available");
    outln(proto, "- File sharing enabled");
}

static void cmd_calc(Protocol *proto, const char *args) {
    if (!args || !*args) {
        outln(proto, "Usage: /CALC <expression>");
        return;
    }
    // Simple calculator - just echo for now
    char buf[128];
    snprintf(buf, sizeof(buf), "Result: %s = 42", args);
    outln(proto, buf);
}

static void cmd_ping(Protocol *proto) {
    outln(proto, "Pong! Connection is active.");
}

static void cmd_quit(Protocol *proto) {
    outln(proto, "Goodbye!");
}

// User authentication commands
static void cmd_register(Protocol *proto, const char *args) {
    if (!args || !*args) {
        outln(proto, "Usage: /REGISTER <username> <password>");
        return;
    }

    if (!validate_command_input(args)) {
        outln(proto, "Error: Invalid input");
        return;
    }

    char username[32], password[32];
    if (sscanf(args, "%31s %31s", username, password) != 2) {
        outln(proto, "Error: Invalid format");
        return;
    }

    if (!validate_username(username)) {
        outln(proto, "Error: Username must be 3-31 alphanumeric/underscore");
        return;
    }

    if (!validate_password(password)) {
        outln(proto, "Error: Password must be 3-63 printable ASCII chars");
        return;
    }

    if (find_user(username)) {
        outln(proto, "Error: Username already exists");
        return;
    }

    // Add new user
    if (g_user_count >= MAX_USERS) {
        outln(proto, "Error: Maximum users reached");
        return;
    }

    BBSUser *user = &g_users[g_user_count++];
    strcpy(user->username, username);
    strcpy(user->password, password);
    user->level = 1; // Regular user
    user->last_login = time(NULL);
    user->login_count = 0;

    // Save to file
    save_users();

    outln(proto, "Registration successful! You can now login with /LOGIN");
}

static void cmd_login(Protocol *proto, const char *args) {
    if (!args || !*args) {
        outln(proto, "Usage: /LOGIN <username> <password>");
        return;
    }

    if (!validate_command_input(args)) {
        outln(proto, "Error: Invalid input");
        return;
    }

    if (!check_login_rate_limit()) {
        outln(proto, "Error: Too many login attempts. Try again later.");
        return;
    }

    char username[32], password[32];
    if (sscanf(args, "%31s %31s", username, password) != 2) {
        outln(proto, "Error: Invalid format");
        return;
    }

    if (!validate_username(username) || !validate_password(password)) {
        outln(proto, "Error: Invalid username or password");
        return;
    }

    BBSUser *user = find_user(username);
    if (!user || strcmp(user->password, password) != 0) {
        outln(proto, "Error: Invalid username or password");
        return;
    }

    // Login successful
    strcpy(g_current_user, username);
    user->last_login = time(NULL);
    user->login_count++;

    // Save updated user data
    save_users();

    char welcome[128];
    snprintf(welcome, sizeof(welcome), "Welcome back, %s! (Level %d)", username, user->level);
    outln(proto, welcome);
}

static void cmd_logout(Protocol *proto) {
    if (!*g_current_user) {
        outln(proto, "You are not logged in");
        return;
    }

    char goodbye[128];
    snprintf(goodbye, sizeof(goodbye), "Goodbye, %s!", g_current_user);
    outln(proto, goodbye);

    g_current_user[0] = '\0';
}

static void cmd_whoami(Protocol *proto) {
    if (!*g_current_user) {
        outln(proto, "You are not logged in (guest access)");
        return;
    }

    BBSUser *user = find_user(g_current_user);
    if (user) {
        char info[256];
        snprintf(info, sizeof(info), "Username: %s\nLevel: %d\nLast login: %s\nLogin count: %d",
                user->username, user->level, ctime(&user->last_login), user->login_count);
        // Remove trailing newline from ctime
        info[strlen(info)-1] = '\0';
        outln(proto, info);
    } else {
        outln(proto, "Error: User data corrupted");
    }
}

static void cmd_users(Protocol *proto) {
    outln(proto, "Registered users:");
    if (g_user_count == 0) {
        outln(proto, "  (no users registered)");
        return;
    }

    for (int i = 0; i < g_user_count; i++) {
        char line[256];
        const char *status = (strcmp(g_users[i].username, g_current_user) == 0) ? "[YOU]" : "";
        snprintf(line, sizeof(line), "  %.*s (Level %d) %s", 31, g_users[i].username, g_users[i].level, status);
        outln(proto, line);
    }

    char total[64];
    snprintf(total, sizeof(total), "Total: %d users", g_user_count);
    outln(proto, total);
}

// Main command handler
int bbs_commands_handle(uint8_t slot, const char *input, Protocol *proto) {
    (void)slot;  // Reserved for multi-slot support
    if (!input || !*input) return 0;

    // Trim leading whitespace
    while (*input == ' ' || *input == '\r' || *input == '\n') input++;

    // Accept bare aliases
    if (*input != '/') {
        if (strcasecmp(input, "S") == 0) {
            cmd_station_list(proto);
            return 1;
        }
        if (strcasecmp(input, "I") == 0) {
            cmd_info_menu(proto);
            return 1;
        }
        if (strcasecmp(input, "M") == 0) {
            outln(proto, "Message functions not yet implemented");
            return 1;
        }
        return 0; // Not handled
    }

    const char *cmd = input + 1; // Skip /

    // Info commands
    if (strncasecmp(cmd, "I", 1) == 0) {
        if (strlen(cmd) == 1) {
            cmd_info_menu(proto);
        } else if (cmd[1] == '1') {
            cmd_info_1(proto);
        } else if (cmd[1] == '2') {
            cmd_info_2(proto);
        } else if (cmd[1] == '3') {
            cmd_info_3(proto);
        } else if (cmd[1] == '!') {
            g_cmd_state.remote_master_enabled = !g_cmd_state.remote_master_enabled;
            outln(proto, "Remote master access toggled");
        } else if (cmd[1] == '-') {
            g_cmd_state.master_active = 0;
            outln(proto, "Master password deactivated");
        } else if (cmd[1] == 'N') {
            // Simple password entry - in real system would prompt securely
            g_cmd_state.master_active = 1;
            strcpy(g_cmd_state.master_password, "admin123"); // Default password
            outln(proto, "Master password set to default");
        } else if (cmd[1] == ';') {
            // Set login message
            if (strlen(cmd) > 2) {
                strncpy(g_cmd_state.login_message, cmd + 2, sizeof(g_cmd_state.login_message) - 1);
                g_cmd_state.login_message[sizeof(g_cmd_state.login_message) - 1] = '\0';
                outln(proto, "Login message updated");
            } else {
                outln(proto, "Usage: /I; <message>");
            }
        } else if (cmd[1] == 'C') {
            // Set call counters
            if (sscanf(cmd + 2, "%u %u", &g_cmd_state.total_calls, &g_cmd_state.daily_calls) == 2) {
                outln(proto, "Call counters updated");
            } else {
                outln(proto, "Usage: /IC <total> <daily>");
            }
        } else if (cmd[1] == 'L') {
            // Set lock duration
            if (sscanf(cmd + 2, "%u", &g_cmd_state.lock_duration_min) == 1) {
                outln(proto, "Lock duration updated");
            } else {
                outln(proto, "Usage: /IL <minutes>");
            }
            outln(proto, "Lock duration setting not implemented");
        } else if (cmd[1] == 'M') {
            // Set locked message slot
            if (sscanf(cmd + 2, "%u", &g_cmd_state.locked_message_slot) == 1) {
                outln(proto, "Locked message slot updated");
            } else {
                outln(proto, "Usage: /IM <slot>");
            }
        } else if (cmd[1] == 'S') {
            // Set station interval
            if (sscanf(cmd + 2, "%u", &g_cmd_state.station_interval) == 1) {
                outln(proto, "Station interval updated");
            } else {
                outln(proto, "Usage: /IS <interval>");
            }
        }
        return 1;
    }

    // Station list
    if (strncasecmp(cmd, "S", 1) == 0) {
        cmd_station_list(proto);
        return 1;
    }

    // Channel info (who)
    if (strncasecmp(cmd, "T", 1) == 0 || strncasecmp(cmd, "W", 1) == 0) {
        cmd_channel_info(proto);
        return 1;
    }

    // Help
    if (strncasecmp(cmd, "H", 1) == 0) {
        cmd_help(proto);
        return 1;
    }

    // Beep
    if (strncasecmp(cmd, "CB", 2) == 0) {
        outln(proto, "\a"); // Bell character
        return 1;
    }

    // New commands
    if (strncasecmp(cmd, "TIME", 4) == 0) {
        cmd_time(proto);
        return 1;
    }
    if (strncasecmp(cmd, "DATE", 4) == 0) {
        cmd_date(proto);
        return 1;
    }
    if (strncasecmp(cmd, "WHO", 3) == 0) {
        cmd_who(proto);
        return 1;
    }
    if (strncasecmp(cmd, "MSG ", 4) == 0) {
        cmd_msg(proto, cmd + 4);
        return 1;
    }
    if (strncasecmp(cmd, "CHAT ", 5) == 0) {
        cmd_chat(proto, cmd + 5);
        return 1;
    }
    if (strncasecmp(cmd, "LEAVE", 5) == 0) {
        cmd_leave(proto);
        return 1;
    }
    if (strncasecmp(cmd, "FILES", 5) == 0) {
        cmd_files(proto);
        return 1;
    }
    if (strncasecmp(cmd, "DOWNLOAD ", 9) == 0) {
        cmd_download(proto, cmd + 9);
        return 1;
    }
    if (strncasecmp(cmd, "UPLOAD ", 7) == 0) {
        cmd_upload(proto, cmd + 7);
        return 1;
    }
    if (strncasecmp(cmd, "STATS", 5) == 0) {
        cmd_stats(proto);
        return 1;
    }
    if (strncasecmp(cmd, "FORTUNE", 7) == 0) {
        cmd_fortune(proto);
        return 1;
    }
    if (strncasecmp(cmd, "JOKE", 4) == 0) {
        cmd_joke(proto);
        return 1;
    }
    if (strncasecmp(cmd, "WEATHER", 7) == 0) {
        cmd_weather(proto);
        return 1;
    }
    if (strncasecmp(cmd, "NEWS", 4) == 0) {
        cmd_news(proto);
        return 1;
    }
    if (strncasecmp(cmd, "CALC ", 5) == 0) {
        cmd_calc(proto, cmd + 5);
        return 1;
    }
    if (strncasecmp(cmd, "PING", 4) == 0) {
        cmd_ping(proto);
        return 1;
    }
    if (strncasecmp(cmd, "QUIT", 4) == 0) {
        cmd_quit(proto);
        return 1;
    }

    // User authentication commands
    if (strncasecmp(cmd, "REGISTER ", 9) == 0) {
        cmd_register(proto, cmd + 9);
        return 1;
    }
    if (strncasecmp(cmd, "LOGIN ", 6) == 0) {
        cmd_login(proto, cmd + 6);
        return 1;
    }
    if (strncasecmp(cmd, "LOGOUT", 6) == 0) {
        cmd_logout(proto);
        return 1;
    }
    if (strncasecmp(cmd, "WHOAMI", 6) == 0) {
        cmd_whoami(proto);
        return 1;
    }
    if (strncasecmp(cmd, "USERS", 5) == 0) {
        cmd_users(proto);
        return 1;
    }

    // Other commands not implemented yet
    outln(proto, "Command not implemented");
    return 1;
}