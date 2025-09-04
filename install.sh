#!/bin/bash

echo "==============================================="
echo "Erratia Installation Script"
echo "==============================================="
echo ""

# Check if running as root for system-wide install
if [ "$EUID" -eq 0 ]; then 
    echo "Installing Erratia system-wide..."
    PREFIX="/usr"
else
    echo "Installing Erratia for current user..."
    echo "Run with sudo for system-wide installation."
    PREFIX="$HOME/.local"
    mkdir -p "$PREFIX/bin"
    mkdir -p "$PREFIX/share/applications"
    mkdir -p "$PREFIX/share/pixmaps"
fi

# Build the application
echo ""
echo "Building Erratia..."
make clean
make

if [ $? -ne 0 ]; then
    echo "Build failed. Please check the error messages above."
    exit 1
fi

# Install binary
echo ""
echo "Installing binary..."
install -m 755 erratia "$PREFIX/bin/"

# Install icon
echo "Installing icon..."
install -m 644 logo.png "$PREFIX/share/pixmaps/erratia.png"

# Install desktop file
echo "Installing desktop file..."
sed "s|Exec=erratia|Exec=$PREFIX/bin/erratia|g" erratia.desktop > /tmp/erratia.desktop
install -m 644 /tmp/erratia.desktop "$PREFIX/share/applications/"
rm /tmp/erratia.desktop

# Update desktop database
echo "Updating desktop database..."
if [ "$EUID" -eq 0 ]; then
    update-desktop-database "$PREFIX/share/applications/" 2>/dev/null || true
else
    update-desktop-database "$HOME/.local/share/applications/" 2>/dev/null || true
fi

echo ""
echo "==============================================="
echo "Installation Complete!"
echo "==============================================="
echo ""
echo "Erratia has been installed to: $PREFIX/bin/erratia"
echo "Icon installed to: $PREFIX/share/pixmaps/erratia.png"
echo "Desktop entry: $PREFIX/share/applications/erratia.desktop"
echo ""
echo "You can now:"
echo "  • Run 'erratia' from the terminal"
echo "  • Find Erratia in your application menu"
echo "  • Open files with: erratia filename.txt"
echo ""
echo "Enjoy using Erratia!"