#include "core/importers/FITUtil.h"

namespace fr::importers {

uint16_t FITUtil::changeEndianness(uint16_t value, uint8_t architecture) {
    if (architecture == 0) return value;
    return static_cast<uint16_t>((value >> 8) | (value << 8));
}

uint32_t FITUtil::changeEndianness(uint32_t value, uint8_t architecture) {
    if (architecture == 0) return value;
    return ((value & 0xFFu) << 24) | ((value & 0xFF00u) << 8) | ((value >> 8) & 0xFF00u) | (value >> 24);
}

int32_t FITUtil::changeEndianness(int32_t value, uint8_t architecture) {
    return static_cast<int32_t>(changeEndianness(static_cast<uint32_t>(value), architecture));
}

DateTime FITUtil::toDateTime(uint32_t timestamp) {
    return DateTime(1989, 12, 31, 0, 0, 0, 0, DateTimeKind::Utc).addSeconds(static_cast<double>(timestamp));
}

uint32_t FITUtil::addCompressedTimestamp(uint32_t timestamp, uint8_t offset) {
    if (offset > (timestamp & 0x1Fu)) return (timestamp & 0xFFFFFFE0u) + offset;
    return (timestamp & 0xFFFFFFE0u) + offset + 32;
}

}  // namespace fr::importers
