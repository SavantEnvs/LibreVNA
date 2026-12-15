// Shared helpers for the LibreVNA-GUI harnesses (Mayhem integration).
#pragma once
#include <QApplication>
#include <QString>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

#include "CustomWidgets/informationbox.h"
#include "preferences.h"

// Headless Qt: the offscreen platform plugin, settings under a private scratch dir so the
// harness never touches the real $HOME. InformationBox::setGUI(false) makes error boxes
// non-modal, as the GUI's own --no-gui switch does.
static inline void fuzz_qt_init() {
    static QApplication *app = nullptr;
    if (app) return;
    const char *tmp = getenv("TMPDIR");
    std::string dir = std::string(tmp && *tmp ? tmp : "/tmp") + "/librevna-fuzz-XXXXXX";
    char *d = mkdtemp(&dir[0]);
    if (d) {
        setenv("HOME", d, 1);
        setenv("XDG_CONFIG_HOME", d, 1);
    }
    setenv("QT_QPA_PLATFORM", "offscreen", 1);
    static int argc = 1;
    static char arg0[] = "librevna-fuzz";
    static char *argv[] = {arg0, nullptr};
    app = new QApplication(argc, argv);
    InformationBox::setGUI(false);
    // Default preferences, as the GUI's --reset-preferences sets them; several singletons
    // (e.g. DevicePacketLog's size limit) read them when first constructed.
    Preferences::getInstance().setDefault();
}

// The parsers open files by name: write the input to a fresh scratch file with the given
// suffix (format sniffing goes by extension) and return its path; "" on failure.
static inline std::string fuzz_write_tmp(const uint8_t *data, size_t size, const char *suffix) {
    const char *tmp = getenv("TMPDIR");
    std::string path = std::string(tmp && *tmp ? tmp : "/tmp") + "/librevna-in-XXXXXX" + suffix;
    int fd = mkstemps(&path[0], (int)strlen(suffix));
    if (fd < 0) return "";
    size_t off = 0;
    while (off < size) {
        ssize_t n = write(fd, data + off, size - off);
        if (n <= 0) { close(fd); unlink(path.c_str()); return ""; }
        off += (size_t)n;
    }
    close(fd);
    return path;
}
