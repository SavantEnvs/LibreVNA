// Calibration file (.cal JSON): Calibration::fromFile, the path of the GUI's --cal option,
// "Load calibration" and VNA::LoadCalibration. It parses the embedded calibration kit and its
// standards, every CalibrationMeasurement, and computes the calibration it describes, then toJSON.
// fromFile first tries a sibling "<name>.calkit"; the scratch name is unique, so there is none.
#include "fuzz_common.h"
#include "Calibration/calibration.h"
#include <exception>

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    std::string path = fuzz_write_tmp(data, size, ".cal");
    if (path.empty()) return 0;
    try {
        Calibration c;
        if (c.fromFile(QString::fromStdString(path))) {
            (void)c.toJSON();
        }
    } catch (const std::exception &) {
    }
    unlink(path.c_str());
    return 0;
}
