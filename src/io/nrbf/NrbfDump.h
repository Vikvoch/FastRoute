// FastRoute - text dumps and structural comparison of NRBF object graphs
// (debugging aid and the tool used to write docs/qrt-format.md).
#pragma once

#include "io/nrbf/Nrbf.h"

#include <QString>

#include <vector>

namespace fr::io::nrbf {

struct DumpOptions {
    int maxArrayItems = 8;    // items printed per array / list (rest summarised)
    int maxDepth = 64;
    bool showTypes = true;    // print declared member types
};

// Indented tree. Shared nodes are printed once and referenced as "@n" afterwards.
QString dumpTree(const Value& root, const DumpOptions& opts = {});

// Class inventory over one or more graphs: for every (class, library) the number of
// instances, whether it was serialised inline (value type), and every member with its
// declared type and the value kinds / classes observed in it.
QString dumpSchema(const std::vector<Value>& roots);

// Deep structural comparison (class/library names, member names and declared types,
// values, array shapes, sharing topology is not required to match).
// Returns true when equal; otherwise *difference describes the first mismatch (with a path).
bool structurallyEqual(const Value& a, const Value& b, QString* difference = nullptr);

}  // namespace fr::io::nrbf
