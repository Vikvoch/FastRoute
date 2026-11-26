// FastRoute - MS-NRBF (.NET BinaryFormatter) stream writer.
#pragma once

#include "io/nrbf/Nrbf.h"

#include <QByteArray>
#include <QIODevice>

namespace fr::io::nrbf {

// Serialises an object graph the way .NET BinaryFormatter does:
//  * SerializationHeader (root id 1, header id -1, version 1.0)
//  * reference-type objects, arrays and byte[] are written as top-level records in
//    breadth-first order and referenced with MemberReference (shared nodes are written once)
//  * objects with isValueType == true are written inline (negative object ids)
//  * strings are written inline on first use and referenced afterwards
//  * BinaryLibrary records precede the first class record that needs them
//  * repeated class layouts use ClassWithId
//  * all classes are written with member type information (…WithMembersAndTypes)
// Throws fr::Exception for values that cannot be represented.
QByteArray writeBytes(const Value& root);
void writeStream(QIODevice& device, const Value& root);

// Member type used when a Member has no explicit TypeInfo.
TypeInfo inferType(const Value& v);

}  // namespace fr::io::nrbf
