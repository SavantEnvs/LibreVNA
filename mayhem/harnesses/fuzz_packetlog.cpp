// Device packet log file (.vnalog): the path of the packet log dialog's "Open" button
// (devicepacketlogview.cpp): parse the JSON, DevicePacketLog::fromJSON, then show the log in a
// DevicePacketLogView, whose constructor decodes every entry into the tree.
#include "fuzz_common.h"
#include "Device/LibreVNA/devicepacketlog.h"
#include "Device/LibreVNA/devicepacketlogview.h"
#include "json.hpp"
#include <exception>

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(data, data + size);
    } catch (const std::exception &) {
        return 0;  // the GUI shows an error and stops here
    }
    auto &log = DevicePacketLog::getInstance();
    // No try/catch here: devicepacketlogview.cpp calls fromJSON outside its try (which only covers
    // the parse), and DevicePacketLog has none, so an exception from here terminates the GUI too.
    log.fromJSON(j);
    auto *view = new DevicePacketLogView();
    delete view;
    log.reset();  // no state carried to the next input
    return 0;
}
