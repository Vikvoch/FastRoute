#include "core/importers/CompressedFile.h"

#include "core/Foundation.h"

#include <QFile>

#ifdef FR_HAVE_MINIZ
#include <miniz.h>
#endif

namespace fr::importers {

bool CompressedFile::isGzip(const QByteArray& data) {
    return data.size() >= 2 && static_cast<unsigned char>(data[0]) == 0x1F && static_cast<unsigned char>(data[1]) == 0x8B;
}

QByteArray CompressedFile::decompressIfGzip(const QByteArray& data) {
    if (!isGzip(data)) return data;
#ifndef FR_HAVE_MINIZ
    throw Exception(QStringLiteral("Gzip-compressed files are not supported (FastRoute was built without miniz)."));
#else
    const auto* bytes = reinterpret_cast<const unsigned char*>(data.constData());
    const qsizetype size = data.size();
    QByteArray result;
    qsizetype pos = 0;
    // A gzip file may consist of several concatenated members (RFC 1952, 2.2).
    while (pos + 2 <= size && bytes[pos] == 0x1F && bytes[pos + 1] == 0x8B) {
        if (pos + 10 > size) throw Exception(QStringLiteral("Corrupt gzip data (truncated header)."));
        if (bytes[pos + 2] != 8) throw Exception(QStringLiteral("Unsupported gzip compression method."));
        const unsigned char flags = bytes[pos + 3];
        qsizetype p = pos + 10;
        if (flags & 0x04) {  // FEXTRA
            if (p + 2 > size) throw Exception(QStringLiteral("Corrupt gzip data (truncated header)."));
            p += 2 + (bytes[p] | (bytes[p + 1] << 8));
        }
        if (flags & 0x08) {  // FNAME
            while (p < size && bytes[p] != 0) p++;
            p++;
        }
        if (flags & 0x10) {  // FCOMMENT
            while (p < size && bytes[p] != 0) p++;
            p++;
        }
        if (flags & 0x02) p += 2;  // FHCRC
        if (p > size) throw Exception(QStringLiteral("Corrupt gzip data (truncated header)."));

        mz_stream stream{};
        if (mz_inflateInit2(&stream, -MZ_DEFAULT_WINDOW_BITS) != MZ_OK)
            throw Exception(QStringLiteral("Could not initialize gzip decompression."));
        stream.next_in = bytes + p;
        stream.avail_in = static_cast<unsigned int>(size - p);
        const qsizetype memberStart = result.size();
        char buffer[65536];
        int status = MZ_OK;
        while (status == MZ_OK) {
            stream.next_out = reinterpret_cast<unsigned char*>(buffer);
            stream.avail_out = sizeof(buffer);
            status = mz_inflate(&stream, MZ_NO_FLUSH);
            if (status != MZ_OK && status != MZ_STREAM_END) {
                mz_inflateEnd(&stream);
                throw Exception(QStringLiteral("Corrupt gzip data."));
            }
            result.append(buffer, static_cast<qsizetype>(sizeof(buffer) - stream.avail_out));
            if (status == MZ_OK && stream.avail_in == 0 && stream.avail_out != 0) {
                mz_inflateEnd(&stream);
                throw Exception(QStringLiteral("Corrupt gzip data (unexpected end of data)."));
            }
        }
        p += static_cast<qsizetype>(stream.total_in);
        mz_inflateEnd(&stream);

        // Trailer: CRC32 and ISIZE (little endian).
        if (p + 8 > size) throw Exception(QStringLiteral("Corrupt gzip data (truncated trailer)."));
        const uint32_t crc = bytes[p] | (bytes[p + 1] << 8) | (bytes[p + 2] << 16) | (static_cast<uint32_t>(bytes[p + 3]) << 24);
        const auto* memberData = reinterpret_cast<const unsigned char*>(result.constData() + memberStart);
        const uint32_t actualCrc =
            static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, memberData, static_cast<size_t>(result.size() - memberStart)));
        if (crc != actualCrc) throw Exception(QStringLiteral("Corrupt gzip data (CRC mismatch)."));
        pos = p + 8;
        // Skip zero padding some tools append.
        while (pos < size && bytes[pos] == 0) pos++;
    }
    return result;
#endif
}

QString CompressedFile::stripGzExtension(const QString& fileName) {
    if (fileName.endsWith(QStringLiteral(".gz"), Qt::CaseInsensitive)) return fileName.left(fileName.size() - 3);
    return fileName;
}

QByteArray CompressedFile::readFile(const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) throw Exception(QStringLiteral("Could not open the file %1.").arg(fileName));
    return decompressIfGzip(file.readAll());
}

}  // namespace fr::importers
