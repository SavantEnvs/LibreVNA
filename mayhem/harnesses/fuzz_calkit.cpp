// Calibration kit file (.calkit, JSON in the current or the legacy format): Calkit::fromFile,
// which converts legacy files and builds every calibration standard, then toJSON.
#include "fuzz_common.h"
#include "Calibration/calkit.h"
#include <stdexcept>

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    std::string path = fuzz_write_tmp(data, size, ".calkit");
    if (path.empty()) return 0;
    try {
        Calkit k;
        if (k.fromFile(QString::fromStdString(path))) {
            (void)k.toJSON();
        }
    } catch (const std::runtime_error &) {
        // exactly what calkitdialog.cpp catches; nlohmann's exceptions are not runtime_errors and
        // the SCPI LOAD and calibration.cpp callers catch nothing, so those stay crashes
    }
    unlink(path.c_str());
    return 0;
}
