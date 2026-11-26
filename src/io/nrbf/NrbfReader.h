// FastRoute - MS-NRBF (.NET BinaryFormatter) stream reader.
#pragma once

#include "io/nrbf/Nrbf.h"

#include <QByteArray>
#include <QIODevice>

namespace fr::io::nrbf {

// Parses a complete BinaryFormatter stream (SerializationHeader ... MessageEnd) and
// returns the root object (or array/string) with all references resolved.
// Throws fr::Exception on malformed input.
Value readStream(QIODevice& device);
Value readBytes(const QByteArray& bytes);

// True when `bytes` starts with the 16 header bytes Document.GetFileFormat checks for
// (00 01 00 00 00 FF FF FF FF 01 00 00 00 00 00 00).
bool hasQuickRouteHeader(const QByteArray& bytes);

}  // namespace fr::io::nrbf
