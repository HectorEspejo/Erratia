# Erratia - Advanced Text Editor

A modern, feature-rich text editor for Linux with integrated terminal, markdown support, and powerful development tools.

![Erratia Logo](logo.png)

## ✨ Key Features

### 📝 Advanced Editing
- **Syntax Highlighting** - Automatic language detection for 100+ programming languages
- **Multi-tab Interface** - Work with multiple files simultaneously
- **Smart Editing** - Auto-indentation, bracket matching, smart backspace
- **Line Features** - Line numbers, current line highlighting, code folding support
- **Search & Replace** - Powerful find/replace with regex support and match highlighting

### 📄 Markdown Excellence
- **Live Preview** - Real-time markdown rendering in split-pane view (Ctrl+Shift+P)
- **Markdown Toolbar** - Quick formatting buttons for all markdown elements
- **Table Support** - Full markdown table rendering with proper styling
- **Wiki Links** - Support for [[wiki-style]] cross-references
- **Export** - Export markdown to HTML

### 💻 Integrated Terminal
- **Multiple Terminals** - Create and manage multiple terminal tabs
- **Smart Directory** - Terminal opens in current file or project directory
- **Full VTE Support** - Complete terminal emulator with all standard features
- **Quick Access** - Toggle with Ctrl+Shift+T

### 📁 File Management
- **Dual Sidebar Modes**:
  - **File Explorer** - Tree view for project folders
  - **Outline/Tags** - Function navigation and code structure
- **Smart Navigation**:
  - Single-click to preview files
  - Double-click to open in new tab
  - Right-click context menus

### 🔧 Development Tools
- **Code Navigation** - Function outline, tags extraction for C/C++/Python
- **Project Support** - Open folders as projects with file monitoring
- **Logging System** - Built-in debug logging with multiple levels

## 🚀 Installation

### Quick Install
```bash
chmod +x install.sh
./install.sh          # User installation
sudo ./install.sh     # System-wide installation
```

### Prerequisites
```bash
sudo apt-get update
sudo apt-get install build-essential libgtk-3-dev libgtksourceview-3.0-dev \
                     libwebkit2gtk-4.0-dev libsqlite3-dev libvte-2.91-dev
```

### Manual Build
```bash
make clean
make
./erratia
```

### System Installation
```bash
sudo make install
```

## ⌨️ Keyboard Shortcuts

### File Operations
- `Ctrl+N` - New file
- `Ctrl+O` - Open file
- `Ctrl+Shift+O` - Open folder
- `Ctrl+S` - Save
- `Ctrl+Shift+S` - Save as
- `Ctrl+W` - Close tab

### Editing
- `Ctrl+F` - Find
- `Ctrl+H` - Replace
- `Ctrl+G` - Go to line
- `Ctrl+Z` - Undo
- `Ctrl+Y` - Redo

### View
- `Ctrl+Shift+P` - Toggle markdown preview
- `Ctrl+B` - Toggle sidebar
- `Ctrl+Shift+T` - Toggle terminal
- `F11` - Fullscreen

### Markdown (when editing .md files)
- `Ctrl+B` - Bold
- `Ctrl+I` - Italic
- `Ctrl+K` - Insert link
- `Ctrl+Shift+C` - Code block
- `Ctrl+1/2/3` - Headers

### Terminal
- `Ctrl+Shift+T` - Toggle terminal panel
- `Ctrl+Shift+N` - New terminal tab
- `Ctrl+Shift+W` - Close terminal tab

## 📁 Project Structure

```
erratia/
├── src/
│   ├── main.c                 # Application entry
│   ├── window.c/h             # Main window management
│   ├── editor.c/h             # Editor core
│   ├── file_manager.c/h       # File operations
│   ├── file_explorer.c/h      # File tree view
│   ├── markdown_preview.c/h   # Markdown rendering
│   ├── markdown_toolbar.c/h   # Markdown formatting
│   ├── terminal.c/h           # Integrated terminal
│   ├── search_replace.c/h     # Search functionality
│   ├── outline.c/h            # Code outline
│   ├── tags.c/h               # Tags system
│   └── logger.c/h             # Logging system
├── logo.png                   # Application icon
├── erratia.desktop           # Desktop entry
├── install.sh                # Installation script
└── Makefile                  # Build configuration
```

## 🛠️ Configuration

Erratia stores its configuration and data in:
- `~/.erratia/` - User configuration directory
- `~/.erratia/debug.log` - Debug log file
- `~/.erratia/erratia.db` - Tags database

## 🐛 Troubleshooting

### Build Issues
1. Ensure all dependencies are installed
2. Check library versions:
   ```bash
   pkg-config --modversion gtk+-3.0
   pkg-config --modversion gtksourceview-3.0
   pkg-config --modversion webkit2gtk-4.0
   pkg-config --modversion vte-2.91
   ```

### Terminal Not Working
If terminal features are unavailable, install VTE:
```bash
sudo apt-get install libvte-2.91-dev
make clean && make
```

## 📝 License

This project is open source and available for educational and personal use.

## 🤝 Contributing

Contributions are welcome! Please feel free to submit issues and pull requests.

## 📞 Support

For issues and feature requests, please use the GitHub issue tracker.

---

**Erratia** - Powerful text editing for Linux developers and writers.