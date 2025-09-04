# Makefile with terminal support
# Use this after installing libvte-2.91-dev

CC = gcc
CFLAGS = -Wall -Wextra -O2 `pkg-config --cflags gtk+-3.0 gtksourceview-3.0 webkit2gtk-4.0 vte-2.91` -pthread
LDFLAGS = `pkg-config --libs gtk+-3.0 gtksourceview-3.0 webkit2gtk-4.0 vte-2.91` -lsqlite3 -lm -pthread

SRCDIR = src
OBJDIR = build
TARGET = erratia

SOURCES = $(wildcard $(SRCDIR)/*.c)
OBJECTS = $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(SOURCES))

all: $(OBJDIR) $(TARGET)

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -o $@ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

debug: CFLAGS += -g -DDEBUG
debug: clean all

clean:
	rm -rf $(OBJDIR) $(TARGET)

run: $(TARGET)
	./$(TARGET)

install: $(TARGET)
	install -m 755 $(TARGET) /usr/local/bin/
	install -m 644 logo.png /usr/local/share/pixmaps/erratia.png
	install -m 644 erratia.desktop /usr/local/share/applications/
	update-desktop-database /usr/local/share/applications/ 2>/dev/null || true

uninstall:
	rm -f /usr/local/bin/$(TARGET)
	rm -f /usr/local/share/pixmaps/erratia.png
	rm -f /usr/local/share/applications/erratia.desktop
	update-desktop-database /usr/local/share/applications/ 2>/dev/null || true

.PHONY: all clean debug run install uninstall