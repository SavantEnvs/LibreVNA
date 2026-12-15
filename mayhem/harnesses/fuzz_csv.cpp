// CSV trace import: CSV::fromFile and the column accessors the CSV import dialog uses.
#include "fuzz_common.h"
#include "csv.h"
#include <exception>

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return -1;
    char sep = (data[0] & 1) ? ';' : ',';
    std::string path = fuzz_write_tmp(data + 1, size - 1, ".csv");
    if (path.empty()) return 0;
    try {
        CSV c = CSV::fromFile(QString::fromStdString(path), sep);
        for (unsigned int i = 0; i < c.columns(); i++) {
            QString h = c.getHeader(i);
            (void)c.getColumn(i);
            (void)c.getColumn(h);
        }
    } catch (const std::exception &) {
    }
    unlink(path.c_str());
    return 0;
}
