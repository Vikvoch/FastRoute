#include "io/ImageLoader.h"

#include "core/Foundation.h"
#include "core/Strings.h"
#include "io/KmzReader.h"

#include <QBuffer>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QPdfDocument>
#include <QTemporaryFile>
#include <QTransform>

#include <cmath>
#include <cstring>

#ifdef FR_HAVE_LIBHEIF
#include <libheif/heif.h>
#endif

#ifdef _WIN32
#include <windows.h>
#include <wincodec.h>
#include <propidl.h>
#include <wrl/client.h>
#endif

namespace fr::io {

namespace {

constexpr qint64 MaxRenderedPixels = 150'000'000;  // guard for huge PDF pages

bool startsWith(const QByteArray& b, const char* magic, qsizetype offset = 0) {
    const qsizetype len = static_cast<qsizetype>(std::strlen(magic));
    return b.size() >= offset + len && std::memcmp(b.constData() + offset, magic, static_cast<size_t>(len)) == 0;
}

bool isHeifContainer(const QByteArray& b) {
    if (b.size() < 16 || !startsWith(b, "ftyp", 4)) return false;
    static const char* const brands[] = {"heic", "heix", "hevc", "hevx", "heim", "heis", "hevm", "hevs", "mif1", "msf1", "mif2"};
    const quint32 boxSize = (quint32(uchar(b[0])) << 24) | (quint32(uchar(b[1])) << 16) | (quint32(uchar(b[2])) << 8) | uchar(b[3]);
    const qsizetype end = std::min<qsizetype>(b.size(), boxSize < 16 ? 16 : boxSize);
    bool avif = false, heif = false;
    for (qsizetype off = 8; off + 4 <= end; off += 4) {
        if (off == 12) continue;  // minor version
        for (const char* br : brands)
            if (std::memcmp(b.constData() + off, br, 4) == 0) heif = true;
        if (std::memcmp(b.constData() + off, "avif", 4) == 0 || std::memcmp(b.constData() + off, "avis", 4) == 0) avif = true;
    }
    // AVIF files also carry mif1; treat them as HEIF only if an HEVC brand is present.
    if (avif) {
        for (qsizetype off = 8; off + 4 <= end; off += 4) {
            if (off == 12) continue;
            for (const char* br : {"heic", "heix", "hevc", "hevx", "heim", "heis", "hevm", "hevs"})
                if (std::memcmp(b.constData() + off, br, 4) == 0) return true;
        }
        return false;
    }
    return heif;
}

QImage normalized(QImage img) {
    if (img.isNull()) return img;
    const QImage::Format target = img.hasAlphaChannel() ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32;
    if (img.format() != target) img = img.convertToFormat(target);
    return img;
}

QByteArray encode(const QImage& img, const char* format, int quality = -1) {
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    QImageWriter w(&buf, format);
    if (quality >= 0) w.setQuality(quality);
    if (qstrcmp(format, "jpeg") == 0 && img.hasAlphaChannel()) {
        // Flatten transparency onto white before JPEG encoding.
        QImage flat(img.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        QPainter p(&flat);
        p.drawImage(0, 0, img);
        p.end();
        if (!w.write(flat)) throw fr::Exception(QStringLiteral("Cannot encode image: %1").arg(w.errorString()));
    } else if (!w.write(img)) {
        throw fr::Exception(QStringLiteral("Cannot encode image: %1").arg(w.errorString()));
    }
    return out;
}

QImage decodeWithQt(const QByteArray& bytes, const char* format, QString* error) {
    QByteArray copy = bytes;
    QBuffer buf(&copy);
    buf.open(QIODevice::ReadOnly);
    QImageReader r(&buf, format);
    r.setAutoTransform(false);  // QuickRoute (GDI+) ignores EXIF orientation
    r.setAllocationLimit(0);    // map images can be very large
    QImage img = r.read();
    if (img.isNull() && error) *error = r.errorString();
    return img;
}

// QPdfDocument wrapper reading from a temporary file (synchronous load).
struct PdfLoader {
    QTemporaryFile file;
    QPdfDocument doc;
    bool ok = false;
    explicit PdfLoader(const QByteArray& bytes) {
        if (!file.open()) return;
        file.write(bytes);
        file.flush();
        ok = doc.load(file.fileName()) == QPdfDocument::Error::None;
    }
};

LoadedImage loadPdf(const QByteArray& bytes, const ImageLoadOptions& opts) {
    PdfLoader pdf(bytes);
    if (!pdf.ok) throw fr::Exception(QStringLiteral("Cannot open PDF document."));
    const int pages = pdf.doc.pageCount();
    if (opts.pdfPage < 0 || opts.pdfPage >= pages)
        throw fr::Exception(QStringLiteral("PDF page %1 does not exist (document has %2 pages).").arg(opts.pdfPage + 1).arg(pages));
    const QSizeF pt = pdf.doc.pagePointSize(opts.pdfPage);
    double dpi = opts.pdfDpi > 0 ? opts.pdfDpi : 300.0;
    double w = pt.width() * dpi / 72.0, h = pt.height() * dpi / 72.0;
    if (w * h > static_cast<double>(MaxRenderedPixels)) {
        const double f = std::sqrt(static_cast<double>(MaxRenderedPixels) / (w * h));
        w *= f;
        h *= f;
    }
    const QSize size(std::max(1, static_cast<int>(std::lround(w))), std::max(1, static_cast<int>(std::lround(h))));
    QPdfDocumentRenderOptions ro;
    ro.setRenderFlags(QPdfDocumentRenderOptions::RenderFlag::Annotations);
    const QImage rendered = pdf.doc.render(opts.pdfPage, size, ro);
    if (rendered.isNull()) throw fr::Exception(QStringLiteral("Cannot render PDF page."));
    QImage page(rendered.size(), QImage::Format_RGB32);
    page.fill(Qt::white);
    {
        QPainter p(&page);
        p.drawImage(0, 0, rendered);
    }
    LoadedImage r;
    r.image = page;
    r.compatibleBytes = encode(page, "png");
    r.format = QStringLiteral("pdf");
    return r;
}

bool webpIsLossy(const QByteArray& b) {
    // RIFF....WEBP + first chunk: "VP8 " lossy, "VP8L" lossless, "VP8X" extended (look for chunks).
    if (startsWith(b, "VP8 ", 12)) return true;
    if (startsWith(b, "VP8L", 12)) return false;
    return b.indexOf("VP8 ") >= 0 && b.indexOf("VP8L") < 0;
}

}  // namespace

// ---------------------------------------------------------------------------
// Format detection
// ---------------------------------------------------------------------------
QString detectImageFormat(const QByteArray& b, const QString& hint) {
    if (b.size() >= 3 && uchar(b[0]) == 0xFF && uchar(b[1]) == 0xD8 && uchar(b[2]) == 0xFF) return QStringLiteral("jpeg");
    if (startsWith(b, "\x89PNG")) return QStringLiteral("png");
    if (startsWith(b, "GIF87a") || startsWith(b, "GIF89a")) return QStringLiteral("gif");
    if (startsWith(b, "BM") && b.size() > 26) return QStringLiteral("bmp");
    if (startsWith(b, "II*") || (startsWith(b, "MM") && b.size() > 4 && b[2] == 0 && b[3] == 42)) return QStringLiteral("tiff");
    if (startsWith(b, "RIFF") && startsWith(b, "WEBP", 8)) return QStringLiteral("webp");
    if (isHeifContainer(b)) return QStringLiteral("heic");
    if (b.left(1024).contains("%PDF-")) return QStringLiteral("pdf");
    if (startsWith(b, "PK\x03\x04")) return QStringLiteral("kmz");
    const QString ext = QFileInfo(hint).suffix().toLower();
    if (ext == QLatin1String("jpg") || ext == QLatin1String("jpeg")) return QStringLiteral("jpeg");
    if (ext == QLatin1String("tif") || ext == QLatin1String("tiff")) return QStringLiteral("tiff");
    if (ext == QLatin1String("heif") || ext == QLatin1String("heic")) return QStringLiteral("heic");
    if (ext == QLatin1String("png") || ext == QLatin1String("gif") || ext == QLatin1String("bmp") || ext == QLatin1String("webp") ||
        ext == QLatin1String("pdf") || ext == QLatin1String("kmz"))
        return ext;
    return {};
}

bool isGdiPlusCompatibleFormat(const QString& f) {
    return f == QLatin1String("jpeg") || f == QLatin1String("png") || f == QLatin1String("gif") || f == QLatin1String("bmp") ||
           f == QLatin1String("tiff");
}

QStringList supportedMapImageExtensions(bool includeKmz) {
    QStringList r{QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("gif"), QStringLiteral("png"),
                  QStringLiteral("bmp"), QStringLiteral("tif"),  QStringLiteral("tiff"), QStringLiteral("webp"),
                  QStringLiteral("pdf")};
    if (!heicBackend().isEmpty()) r << QStringLiteral("heic") << QStringLiteral("heif");
    if (includeKmz && kmzSupported()) r << QStringLiteral("kmz");
    return r;
}

QString netFilterToQtFilter(const QString& netFilter) {
    const QStringList parts = netFilter.split(QLatin1Char('|'));
    QStringList out;
    for (int i = 0; i + 1 < parts.size(); i += 2) {
        QString desc = parts[i].trimmed();
        const int paren = desc.indexOf(QLatin1Char('('));
        if (paren > 0) desc = desc.left(paren).trimmed();
        QStringList pats = parts[i + 1].split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (auto& p : pats) p = p.trimmed();
        out << QStringLiteral("%1 (%2)").arg(desc, pats.join(QLatin1Char(' ')));
    }
    return out.join(QStringLiteral(";;"));
}

QString mapImageFileDialogFilter(bool includeKmz, bool includeAllFiles) {
    QStringList filters;
    QStringList pats;
    for (const QString& e : supportedMapImageExtensions(false)) pats << QStringLiteral("*.") + e;
    QString desc = Strings::FileFilter_ImageFiles().section(QLatin1Char('|'), 0, 0);
    const int paren = desc.indexOf(QLatin1Char('('));
    if (paren > 0) desc = desc.left(paren).trimmed();
    filters << QStringLiteral("%1 (%2)").arg(desc, pats.join(QLatin1Char(' ')));
    if (includeKmz && kmzSupported()) filters << netFilterToQtFilter(Strings::FileFilter_KmzFiles());
    if (includeAllFiles) filters << netFilterToQtFilter(Strings::FileFilter_AllFiles());
    return filters.join(QStringLiteral(";;"));
}

QString heicBackend() {
#ifdef FR_HAVE_LIBHEIF
    if (heif_have_decoder_for_format(heif_compression_HEVC)) return QStringLiteral("libheif");
#endif
#ifdef _WIN32
    return QStringLiteral("wic");
#else
    return {};
#endif
}

int pdfPageCount(const QByteArray& bytes) {
    PdfLoader pdf(bytes);
    return pdf.ok ? pdf.doc.pageCount() : 0;
}

// ---------------------------------------------------------------------------
// HEIC
// ---------------------------------------------------------------------------
namespace detail {

QImage decodeHeicLibheif(const QByteArray& bytes, QString* error) {
#ifdef FR_HAVE_LIBHEIF
    heif_context* ctx = heif_context_alloc();
    heif_image_handle* handle = nullptr;
    heif_image* img = nullptr;
    QImage result;
    auto fail = [&](const heif_error& e) {
        if (error) *error = QString::fromUtf8(e.message ? e.message : "libheif error");
    };
    heif_error err = heif_context_read_from_memory_without_copy(ctx, bytes.constData(), static_cast<size_t>(bytes.size()), nullptr);
    if (err.code == heif_error_Ok) err = heif_context_get_primary_image_handle(ctx, &handle);
    if (err.code == heif_error_Ok) {
        const bool alpha = heif_image_handle_has_alpha_channel(handle) != 0;
        // Default decoding options apply the irot/imir/clap transformations.
        err = heif_decode_image(handle, &img, heif_colorspace_RGB, alpha ? heif_chroma_interleaved_RGBA : heif_chroma_interleaved_RGB,
                                nullptr);
        if (err.code == heif_error_Ok) {
            const int w = heif_image_get_width(img, heif_channel_interleaved);
            const int h = heif_image_get_height(img, heif_channel_interleaved);
            size_t stride = 0;
            const uint8_t* data = heif_image_get_plane_readonly2(img, heif_channel_interleaved, &stride);
            if (data && w > 0 && h > 0) {
                QImage tmp(w, h, alpha ? QImage::Format_RGBA8888 : QImage::Format_RGB888);
                const size_t rowBytes = static_cast<size_t>(w) * (alpha ? 4 : 3);
                for (int y = 0; y < h; ++y) std::memcpy(tmp.scanLine(y), data + static_cast<size_t>(y) * stride, rowBytes);
                result = normalized(tmp);
            } else if (error) {
                *error = QStringLiteral("libheif returned no image data");
            }
        } else {
            fail(err);
        }
    } else {
        fail(err);
    }
    if (img) heif_image_release(img);
    if (handle) heif_image_handle_release(handle);
    heif_context_free(ctx);
    return result;
#else
    Q_UNUSED(bytes);
    if (error) *error = QStringLiteral("libheif not available");
    return {};
#endif
}

QByteArray encodeHeic(const QImage& image, int quality, int exifOrientation) {
#ifdef FR_HAVE_LIBHEIF
    if (!heif_have_encoder_for_format(heif_compression_HEVC)) return {};
    const QImage src = image.convertToFormat(QImage::Format_RGB888);
    heif_context* ctx = heif_context_alloc();
    heif_encoder* enc = nullptr;
    heif_image* img = nullptr;
    heif_image_handle* handle = nullptr;
    QByteArray out;
    heif_error err = heif_context_get_encoder_for_format(ctx, heif_compression_HEVC, &enc);
    if (err.code == heif_error_Ok) {
        heif_encoder_set_lossy_quality(enc, quality);
        err = heif_image_create(src.width(), src.height(), heif_colorspace_RGB, heif_chroma_interleaved_RGB, &img);
    }
    if (err.code == heif_error_Ok) err = heif_image_add_plane(img, heif_channel_interleaved, src.width(), src.height(), 8);
    if (err.code == heif_error_Ok) {
        size_t stride = 0;
        uint8_t* p = heif_image_get_plane2(img, heif_channel_interleaved, &stride);
        for (int y = 0; y < src.height(); ++y)
            std::memcpy(p + static_cast<size_t>(y) * stride, src.constScanLine(y), static_cast<size_t>(src.width()) * 3);
        heif_encoding_options* opts = heif_encoding_options_alloc();
        opts->image_orientation = static_cast<heif_orientation>(std::clamp(exifOrientation, 1, 8));
        err = heif_context_encode_image(ctx, img, enc, opts, &handle);
        heif_encoding_options_free(opts);
    }
    if (err.code == heif_error_Ok) {
        heif_writer writer;
        writer.writer_api_version = 1;
        writer.write = [](heif_context*, const void* data, size_t size, void* userdata) -> heif_error {
            static_cast<QByteArray*>(userdata)->append(static_cast<const char*>(data), static_cast<qsizetype>(size));
            return heif_error{heif_error_Ok, heif_suberror_Unspecified, "Success"};
        };
        err = heif_context_write(ctx, &writer, &out);
        if (err.code != heif_error_Ok) out.clear();
    }
    if (handle) heif_image_handle_release(handle);
    if (img) heif_image_release(img);
    if (enc) heif_encoder_release(enc);
    heif_context_free(ctx);
    return out;
#else
    Q_UNUSED(image);
    Q_UNUSED(quality);
    Q_UNUSED(exifOrientation);
    return {};
#endif
}

QImage decodeWithWic(const QByteArray& bytes, bool applyOrientation, QString* error) {
#ifdef _WIN32
    using Microsoft::WRL::ComPtr;
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool uninit = SUCCEEDED(init);
    QImage result;
    int orientation = 1;
    auto check = [&](HRESULT hr, const char* what) {
        if (FAILED(hr)) {
            if (error) *error = QStringLiteral("WIC %1 failed (0x%2)").arg(QLatin1String(what)).arg(static_cast<quint32>(hr), 8, 16, QLatin1Char('0'));
            return false;
        }
        return true;
    };
    {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        UINT w = 0, h = 0;
        if (check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)), "factory") &&
            check(factory->CreateStream(&stream), "CreateStream") &&
            check(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(bytes.constData())),
                                               static_cast<DWORD>(bytes.size())),
                  "InitializeFromMemory") &&
            check(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder), "decoder") &&
            check(decoder->GetFrame(0, &frame), "GetFrame") && check(frame->GetSize(&w, &h), "GetSize") &&
            check(factory->CreateFormatConverter(&converter), "converter") &&
            check(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                        WICBitmapPaletteTypeCustom),
                  "convert")) {
            QImage img(static_cast<int>(w), static_cast<int>(h), QImage::Format_ARGB32_Premultiplied);
            if (!img.isNull() && check(converter->CopyPixels(nullptr, static_cast<UINT>(img.bytesPerLine()),
                                                            static_cast<UINT>(img.sizeInBytes()), img.bits()),
                                       "CopyPixels")) {
                result = img;
            }
            if (applyOrientation) {
                ComPtr<IWICMetadataQueryReader> reader;
                if (SUCCEEDED(frame->GetMetadataQueryReader(&reader))) {
                    PROPVARIANT v;
                    PropVariantInit(&v);
                    if (SUCCEEDED(reader->GetMetadataByName(L"System.Photo.Orientation", &v)) && v.vt == VT_UI2) orientation = v.uiVal;
                    PropVariantClear(&v);
                }
            }
        }
    }
    if (uninit) CoUninitialize();
    if (!result.isNull() && applyOrientation && orientation >= 2 && orientation <= 8) {
        QTransform t;
        bool mirror = false;
        switch (orientation) {
        case 2: mirror = true; break;
        case 3: t.rotate(180); break;
        case 4: t.rotate(180); mirror = true; break;
        case 5: t.rotate(90); mirror = true; break;
        case 6: t.rotate(90); break;
        case 7: t.rotate(270); mirror = true; break;
        case 8: t.rotate(270); break;
        }
        if (mirror) result = result.mirrored(true, false);
        if (!t.isIdentity()) result = result.transformed(t);
    }
    return normalized(result);
#else
    Q_UNUSED(bytes);
    Q_UNUSED(applyOrientation);
    if (error) *error = QStringLiteral("WIC not available");
    return {};
#endif
}

}  // namespace detail

// ---------------------------------------------------------------------------
// loadImage
// ---------------------------------------------------------------------------
LoadedImage loadImage(const QByteArray& bytes, const QString& fileNameHint, const ImageLoadOptions& opts) {
    if (bytes.isEmpty()) throw fr::Exception(QStringLiteral("The image file is empty."));
    const QString format = detectImageFormat(bytes, fileNameHint);
    LoadedImage r;
    r.format = format;
    QString err;

    if (isGdiPlusCompatibleFormat(format)) {
        QImage img = decodeWithQt(bytes, format.toLatin1().constData(), &err);
        if (img.isNull()) img = decodeWithQt(bytes, nullptr, &err);
        if (img.isNull()) img = detail::decodeWithWic(bytes, false, nullptr);  // e.g. BMP variants Qt cannot read
        if (img.isNull()) throw fr::Exception(QStringLiteral("Cannot read %1 image: %2").arg(format, err));
        r.image = normalized(img);
        r.compatibleBytes = bytes;
        return r;
    }
    if (format == QLatin1String("webp")) {
        QImage img = decodeWithQt(bytes, "webp", &err);
        if (img.isNull()) throw fr::Exception(QStringLiteral("Cannot read WebP image: %1").arg(err));
        r.image = normalized(img);
        r.compatibleBytes = (!r.image.hasAlphaChannel() && webpIsLossy(bytes)) ? encode(r.image, "jpeg", 95) : encode(r.image, "png");
        return r;
    }
    if (format == QLatin1String("heic")) {
        QImage img = detail::decodeHeicLibheif(bytes, &err);
        if (img.isNull()) {
            QString wicErr;
            img = detail::decodeWithWic(bytes, true, &wicErr);
            if (img.isNull()) {
                if (!err.isEmpty()) err += QStringLiteral("; ");
                err += wicErr;
            }
        }
        if (img.isNull()) throw fr::Exception(QStringLiteral("Cannot read HEIC/HEIF image: %1").arg(err));
        r.image = img;
        r.compatibleBytes = img.hasAlphaChannel() ? encode(img, "png") : encode(img, "jpeg", 95);
        return r;
    }
    if (format == QLatin1String("pdf")) return loadPdf(bytes, opts);
    if (format == QLatin1String("kmz")) {
        const auto overlay = readKmzGroundOverlay(bytes);
        if (!overlay || overlay->imageBytes.isEmpty()) throw fr::Exception(QStringLiteral("The KMZ file contains no ground overlay image."));
        if (detectImageFormat(overlay->imageBytes, overlay->imageFileName) == QLatin1String("kmz"))
            throw fr::Exception(QStringLiteral("Nested KMZ files are not supported."));
        return loadImage(overlay->imageBytes, overlay->imageFileName, opts);
    }
    // Unknown signature: let Qt try anything it can decode, store as PNG.
    QImage img = decodeWithQt(bytes, nullptr, &err);
    if (img.isNull()) throw fr::Exception(QStringLiteral("Unsupported image format."));
    r.image = normalized(img);
    r.format = QStringLiteral("other");
    r.compatibleBytes = encode(r.image, "png");
    return r;
}

}  // namespace fr::io
