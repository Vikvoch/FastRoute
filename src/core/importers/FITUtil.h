// Port of QuickRoute.BusinessEntities.Importers.FIT.FITUtil.
#pragma once

#include "core/Foundation.h"

#include <cstdint>
#include <map>

namespace fr::importers {

class FITUtil {
public:
    // architecture 0 = little endian (value unchanged), otherwise the byte order is reversed.
    static uint16_t changeEndianness(uint16_t value, uint8_t architecture);
    static uint32_t changeEndianness(uint32_t value, uint8_t architecture);
    static int32_t changeEndianness(int32_t value, uint8_t architecture);

    template <typename K, typename V>
    static void addOrReplace(std::map<K, V>& source, const K& key, const V& value) {
        source[key] = value;
    }

    // Seconds since 1989-12-31 00:00:00 UTC.
    static DateTime toDateTime(uint32_t timestamp);
    // Applies a 5-bit compressed timestamp offset to the last full timestamp.
    static uint32_t addCompressedTimestamp(uint32_t timestamp, uint8_t offset);
};

}  // namespace fr::importers
