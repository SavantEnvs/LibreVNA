// Touchstone (.sNp) file import: Touchstone::fromFile, then the conversions the GUI runs on an
// imported file (reduceTo, JSON round trip).
#include "fuzz_common.h"
#include "touchstone.h"
#include <exception>

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return -1;
    // fromFile takes the port count from the file extension: let the first byte choose it.
    static const char *suffixes[] = {".s1p", ".s2p", ".s3p", ".s4p"};
    const char *suffix = suffixes[data[0] % 4];
    std::string path = fuzz_write_tmp(data + 1, size - 1, suffix);
    if (path.empty()) return 0;
    try {
        Touchstone t = Touchstone::fromFile(path);
        unsigned int n = t.points();
        for (unsigned int i = 0; i < n && i < 16; i++) {
            (void)t.point(i);
        }
        auto j = t.toJSON();
        Touchstone t2(1);
        t2.fromJSON(j);
        if (t.ports() > 2) {
            Touchstone two = t;
            two.reduceTo2Port(0, 1);
        }
        if (t.ports() > 1) {
            t.reduceTo1Port(0);
        }
    } catch (const std::exception &) {
    }
    unlink(path.c_str());
    return 0;
}
