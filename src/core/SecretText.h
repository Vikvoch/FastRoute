// FastRoute: text that only the current Windows user can read again, for secrets in the settings file.
#pragma once

#include <QString>

namespace fr::secret {

// Encrypted with the Windows user's key (DPAPI), as Base64. Empty if the text is empty or cannot be encrypted.
QString protect(const QString& text);
// Empty if it was protected by another user or on another computer.
QString unprotect(const QString& protectedText);

}  // namespace fr::secret
