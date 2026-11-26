// FastRoute - QuickRoute document file formats (.qrt BinaryFormatter files and QuickRoute JPEG files).
//
// Contract with core/Document.cpp (which ports Document.Open/Save/GetFileFormat):
//  * openQrt only deserializes the file (C# BinaryFormatter.Deserialize): it returns a Document whose
//    map, settings (Document::setSettingsRaw), sessions (Session() + setters, Session::handleCollection(),
//    Session::setSettingsRaw), projection origin and properties are filled in. Document::openFromQrt then
//    sets FileName / FileFormat, calls Document::initialize() and Document::updateDocumentToCurrentVersion().
//  * saveQrt serializes the document (C# BinaryFormatter.Serialize); Document::save sets FileFormat/FileName.
//  * openJpeg is the complete port of Document.OpenFromJpeg (including FileName, FileFormat = Jpeg,
//    ProjectionOrigin and Initialize()).
#pragma once

#include "core/Fwd.h"

#include <QByteArray>
#include <QRect>
#include <QString>

#include <optional>

namespace fr::io {

DocumentPtr openQrt(const QString& fileName);  // BinaryFormatter .qrt
void saveQrt(Document& doc, const QString& fileName);
DocumentPtr openJpeg(const QString& fileName, const DocumentSettingsPtr& settings);  // nullptr if not a QuickRoute JPEG
std::optional<QRect> quickRouteJpegMapRect(const QByteArray& fileBytes);  // map rect from embedded QuickRoute data, if present

}  // namespace fr::io
