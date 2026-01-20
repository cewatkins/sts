// BBS core functions header
#pragma once

#include <stdint.h>
#include <stddef.h>

// Memory abstraction for BBS state
#define BBS_MAX_CHANNELS 8
#define BBS_MAX_SLOTS 8

typedef struct {
    uint8_t active_marker;
    uint8_t kb_input;
    uint8_t kb_output;
    uint8_t mode;
    uint8_t flags_misc;
    uint8_t control_flags;
    uint8_t flag_table;
    uint8_t flag_mirror;
    uint8_t xor_state;
    uint8_t status_flags;
    uint8_t config_toggle;
} ChannelState;

typedef struct {
    uint8_t current_slot;
    uint8_t status_counter;
    uint8_t export_channel;
    uint8_t config_flag_ex;
    uint8_t ch_label_index;
    uint8_t transfer_slot;
    uint8_t transfer_channel;
    uint8_t jump_control_6002;
    uint8_t cmd_index[BBS_MAX_SLOTS];
    uint8_t presence_assign_table[BBS_MAX_SLOTS];
    uint8_t presence_bits_table[BBS_MAX_SLOTS];
    ChannelState channels[BBS_MAX_CHANNELS];
} BBSState;

// Function declarations
void bbs_init(void);
uint8_t bbs_dispatch_command(uint8_t command, uint8_t channel);
uint8_t bbs_update_channel_mode(uint8_t value, uint8_t channel);
uint8_t bbs_process_input_char(uint8_t ch, uint8_t channel);
void bbs_get_channel_status(uint8_t channel, char *buf, size_t bufsize);
void bbs_channel_connect(uint8_t channel);
void bbs_channel_disconnect(uint8_t channel);
size_t bbs_channel_get_output(uint8_t channel, uint8_t *buffer, size_t max_len);
void bbs_channel_flush_output(uint8_t channel);
