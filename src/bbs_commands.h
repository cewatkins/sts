// BBS commands header
#pragma once

#include <stdint.h>
#include "include/ports.h"
#include "include/protocol.h"

// Initialize command state
void bbs_commands_init(void);

// Handle BBS commands
int bbs_commands_handle(uint8_t slot, const char *input, Protocol *proto);