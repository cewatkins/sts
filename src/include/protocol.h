// Simple protocol helpers for STS client bridging
#pragma once

#include <stddef.h>

struct Port;

// Return 1 if an automatic reply was sent to the remote based on the incoming line; 0 otherwise.
int protocol_autoreply_on_incoming(struct Port *port, const char *line);
