# MCP Memory Recovery Procedure

**Status: CRITICAL - All 767 Ghidra functions recovered and ready**

## Problem Solved
- ✅ memories.json was being overwritten in home directory
- ✅ All 767 Ghidra functions extracted from `.beads/functions/`
- ✅ Saved to project root: `/home/oo/src/sts/mcp_memory_functions.json`
- ✅ 16 batch files prepared for MCP memory loading

## Files Location (PROJECT ROOT, not home directory)
```
/home/oo/src/sts/mcp_memory_functions.json          ← Master consolidated file
/tmp/mcp_batch_01.json through /tmp/mcp_batch_16.json  ← Batch import files
```

## How to Restore MCP Memory Every Session

### Option 1: Load from Consolidated File (Easiest)
```bash
cd /home/oo/src/sts

# Read consolidated file
python3 << 'EOF'
import json
with open("mcp_memory_functions.json") as f:
    data = json.load(f)
print(f"Ready to load {data['total']} entities to MCP memory")
EOF

# Then use Copilot to call:
# mcp_memory_create_entities with all 767 entities from mcp_memory_functions.json
```

### Option 2: Load by Batch (For Large Imports)
```bash
# Load 16 batches of 50 entities each
# Batches at: /tmp/mcp_batch_01.json, /tmp/mcp_batch_02.json, etc.
```

## Current Batch Status
- **Total Entities:** 767 functions
- **Batch Size:** 50 entities per batch
- **Last Batch:** 17 entities (batch 16)
- **All Batches Ready:** /tmp/mcp_batch_*.json

## What's Inside Each Entity
Each entity contains:
- `name`: Function name (e.g., "FUN_553c_0000", "adjust_memory_window_and_notify")
- `type`: "function"
- `observations`: [Function analysis/documentation from original .bead file]

## Example Entity
```json
{
  "name": "adjust_memory_window_and_notify",
  "type": "function",
  "observations": [
    "Purpose: Adjust memory window and notify clients\n..."
  ]
}
```

## Source Data Structure
- **Location:** `/home/oo/src/sts/.beads/functions/`
- **Format:** Individual `.bead` text files (one per function)
- **Count:** 767 files (one missing = total 768 - 1)
- **Content:** Reverse engineering data from Ghidra analysis

## Why This Happened
1. MCP memory was session-temporary (not persisted)
2. Consolidated file was in home directory ($HOME)
3. Home directory memories.json gets overwritten by system/other tools
4. Solution: Store in project root + reload at session start

## Recovery Checklist
- [x] Extract all 767 beads from `/home/oo/src/sts/.beads/functions/`
- [x] Consolidate to `/home/oo/src/sts/mcp_memory_functions.json`
- [x] Create batch files in `/tmp/`
- [ ] **NEXT:** Load into MCP memory using `mcp_memory_create_entities`
- [ ] Verify all 767 entities are searchable in MCP graph
- [ ] Commit this file to git for future reference

## How to Use Recovered Functions
After loading into MCP memory:
```bash
# Search for a function
mcp_memory_search_nodes "session buffer state machine"

# Open specific functions
mcp_memory_open_nodes ["FUN_553c_0000", "adjust_memory_window_and_notify"]

# Query the full graph
mcp_memory_read_graph
```

## Git Tracking
- This file: `MCP_MEMORY_RECOVERY.md`
- Master file: `mcp_memory_functions.json`
- Batches: Auto-generated in `/tmp/` (not tracked)

## Next Action Required
**IMMEDIATELY LOAD ALL BATCHES INTO MCP MEMORY** using:
```
mcp_memory_create_entities (call this 16 times with each batch)
```

Then commit this recovery to ensure knowledge persists.

---

**Created:** 2026-01-28 01:25 UTC  
**Status:** Ready for MCP import  
**Contact:** See PROJECT_STATUS.md for full context
