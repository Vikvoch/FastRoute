#include "core/SecretText.h"

#include <QByteArray>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

namespace fr::secret {

#ifdef Q_OS_WIN
namespace {
template <typename Function>
QByteArray convert(const Function& function, QByteArray in) {
    DATA_BLOB source{static_cast<DWORD>(in.size()), reinterpret_cast<BYTE*>(in.data())}, result{};
    if (!function(&source, &result)) return QByteArray();
    const QByteArray out(reinterpret_cast<const char*>(result.pbData), static_cast<qsizetype>(result.cbData));
    LocalFree(result.pbData);
    return out;
}
}  // namespace

QString protect(const QString& text) {
    if (text.isEmpty()) return QString();
    const auto encrypt = [](DATA_BLOB* in, DATA_BLOB* out) {
        return CryptProtectData(in, L"FastRoute", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, out);
    };
    return QString::fromLatin1(convert(encrypt, text.toUtf8()).toBase64());
}

QString unprotect(const QString& protectedText) {
    if (protectedText.isEmpty()) return QString();
    const auto decrypt = [](DATA_BLOB* in, DATA_BLOB* out) {
        return CryptUnprotectData(in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, out);
    };
    return QString::fromUtf8(convert(decrypt, QByteArray::fromBase64(protectedText.toLatin1())));
}
#else
// Nothing is stored in plain text; the token has to be entered again.
QString protect(const QString&) { return QString(); }
QString unprotect(const QString&) { return QString(); }
#endif

}  // namespace fr::secret
