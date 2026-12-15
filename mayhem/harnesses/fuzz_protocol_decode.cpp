// Device packet protocol: Protocol::DecodeBuffer, as the USB/TCP drivers call it on the byte
// stream from the device (frame sync, length/CRC check, VNADatapoint decode).
#include <cstdint>
#include <cstring>
#include <vector>
#include "../../Software/VNA_embedded/Application/Communication/Protocol.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > 65535) return -1;  // DecodeBuffer takes a uint16_t length
    std::vector<uint8_t> buf(data, data + size);
    uint8_t *p = buf.data();
    uint16_t len = (uint16_t)size;
    while (len > 0) {
        Protocol::PacketInfo info;
        memset(&info, 0, sizeof(info));
        uint16_t used = Protocol::DecodeBuffer(p, len, &info);
        if (info.type == Protocol::PacketType::VNADatapoint) {
            delete info.VNAdatapoint;
        }
        if (used == 0) break;
        p += used;
        len -= used;
    }
    return 0;
}
