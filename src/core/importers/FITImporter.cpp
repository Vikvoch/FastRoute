#include "core/importers/FITImporter.h"

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"
#include "core/importers/FITUtil.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteImporterUtil.h"

#include <cstring>
#include <map>

namespace fr::importers {

namespace {

constexpr double positionFactor = 8.381903175442434E-08;  // 180 / 2^31
constexpr int32_t invalidInt32 = 0x7FFFFFFF;
constexpr uint16_t invalidUInt16 = 0xFFFF;
constexpr uint32_t invalidUInt32 = 0xFFFFFFFF;
constexpr uint8_t invalidByte = 0xFF;

enum MesgNum : uint16_t { file_id = 0, session = 18, lap = 19, record = 20, event = 21 };
enum FileType : uint8_t { activity = 4 };

class ByteReader {
public:
    ByteReader(const char* data, qsizetype size) : data_(reinterpret_cast<const uint8_t*>(data)), size_(size) {}
    bool atEnd() const { return pos_ >= size_; }
    qsizetype remaining() const { return size_ - pos_; }
    uint8_t readByte() {
        if (pos_ >= size_) throw Exception(QStringLiteral("Unexpected end of FIT data."));
        return data_[pos_++];
    }
    const uint8_t* readBytes(qsizetype n) {
        if (n < 0 || pos_ + n > size_) throw Exception(QStringLiteral("Unexpected end of FIT data."));
        const uint8_t* p = data_ + pos_;
        pos_ += n;
        return p;
    }
    uint16_t readUInt16LE() {
        const uint8_t* p = readBytes(2);
        return static_cast<uint16_t>(p[0] | (p[1] << 8));
    }

private:
    const uint8_t* data_;
    qsizetype size_;
    qsizetype pos_ = 0;
};

struct RecordHeader {
    bool isDefinitionMessage = false;
    bool isNormalHeader = true;
    bool hasDeveloperData = false;
    uint8_t localMessageType = 0;
    uint8_t timeOffset = 0;

    explicit RecordHeader(ByteReader& reader) {
        const uint8_t b = reader.readByte();
        isNormalHeader = ((b >> 7) & 1) == 0;
        if (isNormalHeader) {
            isDefinitionMessage = ((b >> 6) & 1) == 1;
            hasDeveloperData = ((b >> 5) & 1) == 1;
            localMessageType = static_cast<uint8_t>(b & 0xF);
            return;
        }
        // Compressed timestamp header: always a data message (FastRoute: the original read bit 6 here too).
        localMessageType = static_cast<uint8_t>((b >> 5) & 3);
        timeOffset = static_cast<uint8_t>(b & 0x1F);
    }
};

struct Field {
    uint8_t fieldDefinitionNumber = 0;
    uint8_t size = 0;
    uint8_t baseType = 0;
    int position = 0;
};

struct DefinitionMessage {
    uint8_t architecture = 0;
    uint16_t globalMessageNumber = 0;
    std::vector<Field> fields;
    int dataLength = 0;

    DefinitionMessage() = default;
    DefinitionMessage(ByteReader& reader, bool hasDeveloperData) {
        reader.readByte();  // reserved
        architecture = reader.readByte();
        globalMessageNumber = FITUtil::changeEndianness(reader.readUInt16LE(), architecture);
        const uint8_t count = reader.readByte();
        fields.reserve(count);
        for (int i = 0; i < count; i++) {
            Field f;
            f.fieldDefinitionNumber = reader.readByte();
            f.size = reader.readByte();
            f.baseType = reader.readByte();
            f.position = dataLength;
            dataLength += f.size;
            fields.push_back(f);
        }
        if (hasDeveloperData) {
            // FastRoute: developer fields (field number, size, developer data index) - only their size matters.
            const uint8_t developerFieldCount = reader.readByte();
            for (int i = 0; i < developerFieldCount; i++) {
                reader.readByte();
                dataLength += reader.readByte();
                reader.readByte();
            }
        }
    }
};

class DataMessage {
public:
    DataMessage(ByteReader& reader, const DefinitionMessage& definition) : definition_(definition) {
        data_ = reader.readBytes(definition.dataLength);
    }

    std::optional<uint8_t> getByte(int fieldDefinitionNumber) const {
        const Field* f = getField(fieldDefinitionNumber, 1);
        if (!f) return std::nullopt;
        return data_[f->position];
    }
    std::optional<uint16_t> getUInt16(int fieldDefinitionNumber) const {
        const Field* f = getField(fieldDefinitionNumber, 2);
        if (!f) return std::nullopt;
        uint16_t v;
        std::memcpy(&v, data_ + f->position, 2);
        return FITUtil::changeEndianness(v, definition_.architecture);
    }
    std::optional<uint32_t> getUInt32(int fieldDefinitionNumber) const {
        const Field* f = getField(fieldDefinitionNumber, 4);
        if (!f) return std::nullopt;
        uint32_t v;
        std::memcpy(&v, data_ + f->position, 4);
        return FITUtil::changeEndianness(v, definition_.architecture);
    }
    std::optional<int32_t> getInt32(int fieldDefinitionNumber) const {
        const auto v = getUInt32(fieldDefinitionNumber);
        if (!v) return std::nullopt;
        return static_cast<int32_t>(*v);
    }

private:
    // FastRoute: fields smaller than the requested type are treated as absent (the original read past them).
    const Field* getField(int fieldDefinitionNumber, int minSize) const {
        for (const Field& field : definition_.fields)
            if (field.fieldDefinitionNumber == fieldDefinitionNumber) return field.size >= minSize ? &field : nullptr;
        return nullptr;
    }

    const DefinitionMessage& definition_;
    const uint8_t* data_ = nullptr;
};

}  // namespace

FITImporter::FITData FITImporter::decode(const QByteArray& bytes) {
    FITData result;
    ByteReader fileReader(bytes.constData(), bytes.size());
    // Header (12 or 14 bytes): size, protocol version, profile version, data size, ".FIT", [crc].
    const uint8_t headerSize = fileReader.readByte();
    if (headerSize < 12) throw Exception(QStringLiteral("Invalid FIT file header."));
    const uint8_t* header = fileReader.readBytes(headerSize - 1);
    const uint32_t dataSize = static_cast<uint32_t>(header[3]) | (static_cast<uint32_t>(header[4]) << 8) |
                              (static_cast<uint32_t>(header[5]) << 16) | (static_cast<uint32_t>(header[6]) << 24);
    if (std::memcmp(header + 7, ".FIT", 4) != 0) throw Exception(QStringLiteral("Not a FIT file."));
    // FastRoute: tolerate a data size larger than the file (truncated files).
    const qsizetype available = fileReader.remaining();
    const qsizetype size = std::min<qsizetype>(static_cast<qsizetype>(dataSize), available);
    ByteReader reader(bytes.constData() + headerSize, size);

    std::map<uint8_t, DefinitionMessage> definitions;
    uint32_t timestamp = 0;
    bool fileIdChecked = false;
    while (!reader.atEnd()) {
        const RecordHeader recordHeader(reader);
        if (recordHeader.isDefinitionMessage) {
            FITUtil::addOrReplace(definitions, recordHeader.localMessageType, DefinitionMessage(reader, recordHeader.hasDeveloperData));
            continue;
        }
        const auto it = definitions.find(recordHeader.localMessageType);
        if (it == definitions.end()) throw Exception(QStringLiteral("Encountered a data message without a preceding definition message."));
        const DefinitionMessage& definition = it->second;
        if (definition.dataLength > reader.remaining()) break;  // FastRoute: truncated file
        const DataMessage dataMessage(reader, definition);

        if (definition.globalMessageNumber == file_id && !fileIdChecked) {
            fileIdChecked = true;
            const auto type = dataMessage.getByte(0);
            if (type != activity) throw Exception(QStringLiteral("Not a FIT activity file."));
        }

        std::optional<uint32_t> ts = dataMessage.getUInt32(253);
        if (ts == invalidUInt32) ts.reset();
        if (!ts) {
            // FastRoute: only compressed timestamp headers carry a time offset.
            ts = recordHeader.isNormalHeader ? timestamp : FITUtil::addCompressedTimestamp(timestamp, recordHeader.timeOffset);
        }
        const DateTime time = FITUtil::toDateTime(*ts);
        switch (definition.globalMessageNumber) {
            case record: {
                const auto lat = dataMessage.getInt32(0);
                const auto lon = dataMessage.getInt32(1);
                if (lat && lon && *lat != invalidInt32 && *lon != invalidInt32) {
                    FITWaypoint w;
                    w.time = time;
                    w.latitude = positionFactor * static_cast<double>(*lat);
                    w.longitude = positionFactor * static_cast<double>(*lon);
                    const auto altitude = dataMessage.getUInt16(2);
                    if (altitude && *altitude != invalidUInt16) {
                        w.altitude = static_cast<double>(*altitude) / 5.0 - 500.0;
                    } else {
                        const auto enhancedAltitude = dataMessage.getUInt32(78);
                        if (enhancedAltitude && *enhancedAltitude != invalidUInt32)
                            w.altitude = static_cast<double>(*enhancedAltitude) / 5.0 - 500.0;
                    }
                    const auto heartRate = dataMessage.getByte(3);
                    if (heartRate && *heartRate != invalidByte) w.heartRate = *heartRate;
                    result.waypoints.push_back(w);
                }
                break;
            }
            case lap:
                result.laps.push_back({time});
                break;
            default:  // session (18), event (21) and everything else: not used
                break;
        }
        timestamp = *ts;
    }
    return result;
}

void FITImporter::import() {
    importResult_ = std::make_shared<ImportResult>();
    raiseBeginWork();
    QByteArray data;
    try {
        data = RouteImporterUtil::readAllBytes(fileName_);
    } catch (...) {
        importResult_->setException(std::current_exception());
        raiseEndWork();
        return;
    }
    importFromData(data);
    raiseEndWork();
}

void FITImporter::importFromData(const QByteArray& bytes) {
    if (!importResult_) importResult_ = std::make_shared<ImportResult>();
    try {
        const FITData data = decode(bytes);
        auto routeSegment = std::make_shared<RouteSegment>();
        for (const FITWaypoint& waypoint : data.waypoints) {
            if (routeSegment->waypoints().empty() || routeSegment->lastWaypoint()->time() < waypoint.time) {
                std::optional<double> heartRate;
                if (waypoint.heartRate) heartRate = *waypoint.heartRate;
                routeSegment->waypoints().push_back(std::make_shared<Waypoint>(
                    waypoint.time, LongLat(waypoint.longitude, waypoint.latitude), waypoint.altitude, heartRate, std::nullopt));
            }
        }
        // FastRoute: the original reported success with an empty route.
        if (routeSegment->waypoints().empty()) {
            importResult_->setSucceeded(false);
            importResult_->setError(ImportError::NoWaypoints);
            return;
        }
        importResult_->setRoute(std::make_shared<Route>(std::vector<RouteSegmentPtr>{routeSegment}));
        if (routeSegment->waypoints().size() > 1) {
            auto laps = std::make_shared<LapCollection>();
            laps->add(std::make_shared<Lap>(routeSegment->firstWaypoint()->time(), LapType::Start));
            for (const FITLap& lap : data.laps) {
                if (lap.time > routeSegment->firstWaypoint()->time() && lap.time < routeSegment->lastWaypoint()->time())
                    laps->add(std::make_shared<Lap>(lap.time, LapType::Lap));
            }
            laps->add(std::make_shared<Lap>(routeSegment->lastWaypoint()->time(), LapType::Stop));
            importResult_->setLaps(laps);
        }
        importResult_->setSucceeded(true);
    } catch (...) {
        importResult_->setException(std::current_exception());
    }
}

}  // namespace fr::importers
