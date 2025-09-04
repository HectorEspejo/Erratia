# Terminal Integration Setup

## Prerequisites

Before compiling Erratia with terminal support, you need to install the VTE development library:

```bash
sudo apt-get update
sudo apt-get install libvte-2.91-dev
```

## Features Implemented

The integrated terminal feature includes:

1. **Terminal Panel**: Located at the bottom of the editor window
2. **Multiple Terminal Tabs**: Support for multiple terminal instances
3. **Keyboard Shortcuts**:
   - `Ctrl+Shift+T`: Toggle terminal visibility
   - `Ctrl+\`` : Toggle terminal (when not in markdown files)
   - `Ctrl+Shift+C`: Copy from terminal
   - `Ctrl+Shift+V`: Paste to terminal
   - `Ctrl+Shift+W`: Close current terminal tab

4. **Menu Items** (View menu):
   - Toggle Terminal
   - Clear Terminal

5. **Terminal Features**:
   - Automatic shell respawn on exit
   - Scrollback buffer (10000 lines)
   - Dark theme by default
   - Working directory synchronization with current file

## Building with Terminal Support

After installing VTE:

```bash
make clean
make
```

## Testing the Terminal

1. Launch Erratia
2. Press `Ctrl+Shift+T` to show the terminal
3. The terminal should appear at the bottom with a shell prompt
4. You can run commands, compile code, use git, etc.
5. Click the toolbar buttons to:
   - Create new terminal tabs
   - Clear the terminal
   - Hide the terminal

## Architecture

The terminal integration consists of:

- `src/terminal.c`: Main terminal implementation using VTE
- `src/terminal.h`: Terminal API declarations
- Modified `src/window.c`: Layout restructuring with vertical paned
- Modified `src/erratia.h`: Added terminal-related fields
- Modified `Makefile`: Added VTE library to compilation flags

## Troubleshooting

If compilation fails with "Package vte-2.91 was not found":
1. Ensure VTE is installed: `sudo apt-get install libvte-2.91-dev`
2. Check pkg-config: `pkg-config --modversion vte-2.91`
3. If still not found, you may need to set PKG_CONFIG_PATH

## Future Enhancements

Possible improvements:
- Terminal color scheme customization
- Font size adjustment
- Split terminal panes
- Terminal profiles/presets
- Command history persistence
- Integration with build system