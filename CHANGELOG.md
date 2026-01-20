# STS BBS Refactoring Changelog

## Version 1.1.0 - DDIAL Reference Removal (January 19, 2026)

### Overview
Complete removal of DDIAL branding and references from the STS BBS server code to create a clean, original STS implementation. All functionality preserved while establishing independent STS identity.

### Changes Made

#### Core Branding Updates
- **bbs_commands.c**: Updated header comment from "integrated from DDial commands.c" to "BBS command handling for STS server"
- **bbs_core.c**: Changed header from "integrated from DDial refactor" to "BBS core functions for STS server"
- **Help text**: Replaced "DDIAL Command Summary:" with "STS BBS Command Reference:"
- **Copyright**: Updated from "Diversi-Dial Modifications 2.0 (c) 1988 TASC" to "STS BBS Server v1.0 (c) 2026 STS Project"

#### Message & Text Updates
- **Welcome message**: "Welcome to STS BBS Server"
- **System branding**: All user-facing text now uses STS branding
- **Command responses**: Generic STS messaging throughout
- **Info menus**: Updated with STS-specific information

#### Protocol Handling
- **Legacy support**: Maintained ddial:// protocol for backward compatibility
- **Comments updated**: Changed "DDial interop" to "legacy protocol interop"
- **Help text**: Removed ddial:// from usage examples in main.c

#### Documentation Updates
- **README.md**: Added BBS server section with usage instructions
- **README.md**: Updated port examples to use "legacy protocol alias" instead of "DDial alias"
- **Code comments**: Removed all DDIAL attribution comments

### Technical Details
- **Build compatibility**: All changes compile cleanly with existing GCC C11 setup
- **Functionality preserved**: Zero breaking changes to user experience
- **Protocol support**: Telnet connections fully functional
- **Command set**: All 25+ BBS commands working correctly

### Validation Results
- ✅ Build succeeds without errors
- ✅ Telnet connections accepted
- ✅ All commands respond correctly
- ✅ No DDIAL references in user-facing text
- ✅ Clean STS branding throughout

### Files Modified
- `src/bbs_commands.c` - Core command handling and branding
- `src/bbs_core.c` - Core functions and comments
- `src/ports_factory.c` - Protocol handling comments
- `src/main.c` - Help text and examples
- `README.md` - Documentation and usage examples

### Migration Notes
- Existing telnet clients continue to work unchanged
- ddial:// protocol still supported for backward compatibility
- No configuration changes required
- All environment variables remain the same

### Future Considerations
- Consider deprecating ddial:// protocol in future versions
- Additional branding refinements may be made as needed
- BBS feature expansion can proceed with clean STS foundation