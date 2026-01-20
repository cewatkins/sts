// Multi-protocol BBS server header
#pragma once

#include "include/protocol.h"

// Function declarations for multi-protocol BBS server
int bbs_server_init(int port, ProtocolType default_proto);
void bbs_server_run(void);
void bbs_server_cleanup(void);