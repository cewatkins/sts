// BBS core functions for STS server
// This file contains the main BBS logic for channels, presence, commands, etc.

#include "include/sts.h"
#include "include/ports.h"
#include "bbs_core.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

// Global BBS state
static BBSState g_bbs_state;

// Initialize BBS state
void bbs_init(void) {
    memset(&g_bbs_state, 0, sizeof(g_bbs_state));
    g_bbs_state.current_slot = 1; // Start with slot 1
    g_bbs_state.status_counter = 8; // Default status counter
}

// Memory access helpers
static uint8_t mem_read8(uint16_t addr) {
    // Map addresses to BBS state
    if (addr >= 0x1000 && addr < 0x1000 + BBS_MAX_SLOTS) {
        return g_bbs_state.cmd_index[addr - 0x1000];
    }
    if (addr >= 0x1100 && addr < 0x1100 + BBS_MAX_SLOTS) {
        return g_bbs_state.presence_assign_table[addr - 0x1100];
    }
    if (addr >= 0x1200 && addr < 0x1200 + BBS_MAX_SLOTS) {
        return g_bbs_state.presence_bits_table[addr - 0x1200];
    }
    if (addr >= 0x2000 && addr < 0x2000 + BBS_MAX_CHANNELS * sizeof(ChannelState)) {
        uint16_t offset = addr - 0x2000;
        uint8_t ch = offset / sizeof(ChannelState);
        uint8_t field = offset % sizeof(ChannelState);
        ChannelState *chan = &g_bbs_state.channels[ch];
        switch (field) {
            case 0: return chan->active_marker;
            case 1: return chan->kb_input;
            case 2: return chan->kb_output;
            case 3: return chan->mode;
            case 4: return chan->flags_misc;
            case 5: return chan->control_flags;
            case 6: return chan->flag_table;
            case 7: return chan->flag_mirror;
            case 8: return chan->xor_state;
            case 9: return chan->status_flags;
            case 10: return chan->config_toggle;
        }
    }
    // Default values for unmapped addresses
    switch (addr) {
        case 0x0001: return g_bbs_state.current_slot;
        case 0x0002: return g_bbs_state.status_counter;
        case 0x0003: return g_bbs_state.export_channel;
        case 0x0004: return g_bbs_state.config_flag_ex;
        case 0x0005: return g_bbs_state.ch_label_index;
        case 0x0006: return g_bbs_state.transfer_slot;
        case 0x0007: return g_bbs_state.transfer_channel;
        case 0x6002: return g_bbs_state.jump_control_6002;
        default: return 0;
    }
}

static void mem_write8(uint16_t addr, uint8_t value) {
    // Map addresses to BBS state
    if (addr >= 0x1000 && addr < 0x1000 + BBS_MAX_SLOTS) {
        g_bbs_state.cmd_index[addr - 0x1000] = value;
        return;
    }
    if (addr >= 0x1100 && addr < 0x1100 + BBS_MAX_SLOTS) {
        g_bbs_state.presence_assign_table[addr - 0x1100] = value;
        return;
    }
    if (addr >= 0x1200 && addr < 0x1200 + BBS_MAX_SLOTS) {
        g_bbs_state.presence_bits_table[addr - 0x1200] = value;
        return;
    }
    if (addr >= 0x2000 && addr < 0x2000 + BBS_MAX_CHANNELS * sizeof(ChannelState)) {
        uint16_t offset = addr - 0x2000;
        uint8_t ch = offset / sizeof(ChannelState);
        uint8_t field = offset % sizeof(ChannelState);
        ChannelState *chan = &g_bbs_state.channels[ch];
        switch (field) {
            case 0: chan->active_marker = value; break;
            case 1: chan->kb_input = value; break;
            case 2: chan->kb_output = value; break;
            case 3: chan->mode = value; break;
            case 4: chan->flags_misc = value; break;
            case 5: chan->control_flags = value; break;
            case 6: chan->flag_table = value; break;
            case 7: chan->flag_mirror = value; break;
            case 8: chan->xor_state = value; break;
            case 9: chan->status_flags = value; break;
            case 10: chan->config_toggle = value; break;
        }
        return;
    }
    // Write to global state
    switch (addr) {
        case 0x0001: g_bbs_state.current_slot = value; break;
        case 0x0002: g_bbs_state.status_counter = value; break;
        case 0x0003: g_bbs_state.export_channel = value; break;
        case 0x0004: g_bbs_state.config_flag_ex = value; break;
        case 0x0005: g_bbs_state.ch_label_index = value; break;
        case 0x0006: g_bbs_state.transfer_slot = value; break;
        case 0x0007: g_bbs_state.transfer_channel = value; break;
        case 0x6002: g_bbs_state.jump_control_6002 = value; break;
    }
}

// Address calculation helpers
static uint16_t addr_idx(uint16_t base, uint8_t idx) {
    return base + idx;
}

static uint16_t addr_ch(uint16_t base, uint8_t ch) {
    return base + ch * sizeof(ChannelState);
}

// Status and utility functions
static uint8_t set_status_code(void) {
    return 0x00; // Placeholder
}

static uint8_t map_input_char_for_display(uint8_t value) {
    return value; // Passthrough for now
}

static uint8_t write_char_to_output_buffer(uint8_t value) {
    return value; // Placeholder
}

static void update_channel_presence_display(void) {
    // Placeholder for updating display
}

static uint8_t update_channel_alert(uint8_t channel, uint8_t carry_set) {
    (void)carry_set;
    // Placeholder alert update
    return channel;
}

static void handle_command_key_mode(uint8_t channel, uint8_t mode, uint8_t carry_set) {
    (void)channel; (void)mode; (void)carry_set;
    // Placeholder
}

static void refresh_all_channel_states(void) {
    // Placeholder
}

static void render_channel_voice_status_lines(uint8_t channel, uint8_t value, uint8_t carry_set) {
    (void)channel; (void)value; (void)carry_set;
    // Placeholder
}

// Core BBS command dispatch
uint8_t bbs_dispatch_command(uint8_t command, uint8_t channel) {
    uint8_t slot = mem_read8(0x0001);

    if (command == 0x00) {
        if (channel >= 1 && channel <= 4) {
            uint8_t value = (channel - 1) << 1;
            mem_write8(addr_idx(0x1000, slot), value);
            return value;
        }
        return command;
    }

    if (command == 'S') {
        slot--;
        if (channel >= 1 && channel <= 4) {
            uint8_t value = (channel - 1) << 1;
            mem_write8(addr_idx(0x1000, slot), value);
            return value;
        }
        return command;
    }

    if (command == 'O' || command == 'A') {
        update_channel_alert(channel, 0);
        uint8_t value = mem_read8(addr_ch(0x2004, channel));
        mem_write8(addr_ch(0x2004, channel), value << 1);
        value = (value & 0x80) | 0x01;
        mem_write8(addr_ch(0x2004, channel), value);
        return value;
    }

    if (command == 'L') {
        uint8_t value = mem_read8(addr_ch(0x2005, channel));
        if ((value & 0x01) == 0) {
            return value >> 1;
        }
        mem_write8(0x0002, mem_read8(0x0002) - 1);
        update_channel_alert(channel, 0);
        value = mem_read8(addr_ch(0x2004, channel));
        mem_write8(addr_ch(0x2004, channel), value << 1);
        value = (value & 0x80) | 0x01;
        mem_write8(addr_ch(0x2004, channel), value);
        return value;
    }

    if (command == 'M') {
        uint8_t idx = mem_read8(0x0005);
        if (channel > 8) {
            channel = (channel == 9) ? 0xFF : 8;
        }
        mem_write8(addr_idx(0x1100, idx), channel);
        update_channel_presence_display();
        return channel;
    }

    if (command == 'F') {
        uint16_t addr = addr_ch(0x2004, channel);
        mem_write8(addr, mem_read8(addr) ^ 0x80);
        return set_status_code();
    }

    if (command == 'B') {
        if (mem_read8(addr_ch(0x2000, channel)) >= 0) {
            return mem_read8(addr_ch(0x2000, channel));
        }
        uint8_t value = mem_read8(addr_ch(0x2006, channel)) ^ 0xFF;
        mem_write8(addr_ch(0x2006, channel), value);
        mem_write8(addr_ch(0x2007, channel), value);
        return set_status_code();
    }

    if (command == 'E') {
        if (mem_read8(addr_ch(0x2000, channel)) >= 0) {
            channel = 0x00;
        }
        mem_write8(0x0003, channel);
        if ((mem_read8(0x0004) ^ 0x60) != 0x00) {
            uint8_t value = channel ^ mem_read8(addr_ch(0x200A, channel));
            mem_write8(addr_ch(0x200A, channel), value);
            channel = value;
        }
        return channel;
    }

    if (command == 'T') {
        uint8_t cur_slot = mem_read8(0x0001) & 0x07;
        mem_write8(0x0006, cur_slot);
        if (mem_read8(addr_ch(0x2000, channel)) < 0) {
            if (cur_slot != 0x00) {
                mem_write8(0x0007, channel);
                return cur_slot;
            }
            mem_write8(0x6002, 0x60);
            mem_write8(0x0007, channel);
            return 0x60;
        }
        update_channel_alert(channel, 0);
        uint8_t value = mem_read8(addr_ch(0x2004, channel));
        mem_write8(addr_ch(0x2004, channel), value << 1);
        value = (value & 0x80) | 0x01;
        mem_write8(addr_ch(0x2004, channel), value);
        return value;
    }

    if (command == 'X' || command == 'C') {
        uint8_t value = ((channel - 1) << 1) | (command == 'X');
        if (value > 0x07) {
            return value;
        }
        uint8_t toggle = (command == 'X') ? 0x72 : 0x7E;
        uint8_t current = mem_read8(addr_idx(0x1200, value));
        mem_write8(addr_idx(0x1200, value), toggle ^ current);
        update_channel_presence_display();
        if ((toggle ^ current) < 0) {
            return set_status_code();
        }
        return toggle ^ current;
    }

    return command;
}

// Channel mode updates
uint8_t bbs_update_channel_mode(uint8_t value, uint8_t channel) {
    uint8_t result = 0x00;

    if (value == 'R') {
        result = mem_read8(addr_ch(0x2008, channel)) ^ 0x5E;
        mem_write8(addr_ch(0x2008, channel), result);
        return result;
    }

    if (value == 'H') {
        result = mem_read8(addr_ch(0x2009, channel));
        if (result < 0) {
            return result;
        }
        mem_write8(addr_ch(0x2009, channel), result ^ 0x80);
        return result ^ 0x80;
    }

    if (value == 'P') {
        result = mem_read8(addr_ch(0x2009, channel));
        if ((result & 0x40) == 0) {
            return result;
        }
        mem_write8(addr_ch(0x2009, channel), result ^ 0x40);
        return result ^ 0x40;
    }

    if (value == 'K') {
        result = mem_read8(addr_ch(0x2009, channel));
        if ((result & 0x20) == 0) {
            return result;
        }
        mem_write8(addr_ch(0x2009, channel), result ^ 0x20);
        return result ^ 0x20;
    }

    if (value == 'D') {
        result = mem_read8(addr_ch(0x2009, channel));
        if ((result & 0x10) == 0) {
            return result;
        }
        mem_write8(addr_ch(0x2009, channel), result ^ 0x10);
        return result ^ 0x10;
    }

    return result;
}

// Process input character for BBS
uint8_t bbs_process_input_char(uint8_t ch, uint8_t channel) {
    // Map for display
    uint8_t display_char = map_input_char_for_display(ch);

    // Write to output buffer
    write_char_to_output_buffer(display_char);

    // Handle command mode if applicable
    if (ch >= 0x80) {
        handle_command_key_mode(channel, ch & 0x7F, 0);
    }

    return display_char;
}

// Get channel status for display
void bbs_get_channel_status(uint8_t channel, char *buf, size_t bufsize) {
    if (!buf || bufsize == 0) return;

    ChannelState *chan = &g_bbs_state.channels[channel];
    const char *type = (channel == 0) ? "Console" : "Telnet";
    const char *avail = (chan->active_marker < 0) ? "available" : "busy";

    snprintf(buf, bufsize,
             "Slot %u (%s): %s | mode=0x%02x flags=0x%02x kb[in=0x%02x,out=0x%02x]",
             channel, type, avail, chan->mode, chan->flags_misc, chan->kb_input, chan->kb_output);
}

// Initialize channel for new connection
void bbs_channel_connect(uint8_t channel) {
    ChannelState *chan = &g_bbs_state.channels[channel];
    chan->active_marker = 0x80; // Mark as active
    chan->mode = 0;
    chan->flags_misc = 0;
    chan->control_flags = 0;
    chan->flag_table = 0;
    chan->flag_mirror = 0;
    chan->xor_state = 0;
    chan->status_flags = 0;
    chan->config_toggle = 0;
    chan->kb_input = 0;
    chan->kb_output = 0;
}

// Disconnect channel
void bbs_channel_disconnect(uint8_t channel) {
    ChannelState *chan = &g_bbs_state.channels[channel];
    chan->active_marker = 0xFF; // Mark as inactive
}

// Channel I/O functions for server integration
size_t bbs_channel_get_output(uint8_t channel, uint8_t *buffer, size_t max_len) {
    if (channel >= BBS_MAX_CHANNELS || !buffer || max_len == 0) {
        return 0;
    }

    // For now, return empty - BBS output would be collected here
    // In a full implementation, this would check for pending output
    // from the BBS channel and return it
    (void)channel; (void)buffer; (void)max_len;
    return 0;
}

void bbs_channel_flush_output(uint8_t channel) {
    if (channel >= BBS_MAX_CHANNELS) {
        return;
    }

    // For now, do nothing - BBS output flushing would happen here
    // In a full implementation, this would clear any pending output
    (void)channel;
}