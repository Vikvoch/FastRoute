#include "core/importers/ImportResult.h"

#include "core/Foundation.h"

namespace fr::importers {

QString ImportResult::exceptionMessage() const {
    if (!exception_) return QString();
    try {
        std::rethrow_exception(exception_);
    } catch (const Exception& e) {
        return e.message();
    } catch (const std::exception& e) {
        return QString::fromLocal8Bit(e.what());
    } catch (...) {
        return QStringLiteral("Unknown error");
    }
}

}  // namespace fr::importers
