// FastRoute light theme: palette, application font, stylesheet and the line icon set.
#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

class QApplication;
class QWidget;

namespace fr::ui::theme {

// Design tokens (see the "FastRoute — New Look" design).
inline const QColor kInk(0x1B, 0x2A, 0x3A);          // primary text
inline const QColor kInkSoft(0x34, 0x46, 0x5A);      // icons, secondary controls
inline const QColor kMuted(0x5B, 0x66, 0x73);        // captions and labels
inline const QColor kAccent(0xF2, 0x6B, 0x1D);       // active tool, selection
inline const QColor kAccentText(0xB8, 0x48, 0x0B);   // orange that is readable as text
inline const QColor kAccentTint(0xFF, 0xF1, 0xE8);   // selected rows, checked buttons
inline const QColor kAccentBorder(0xF6, 0xD3, 0xBC);
inline const QColor kCanvas(0xF4, 0xF5, 0xF7);       // app background
inline const QColor kSurface(0xFF, 0xFF, 0xFF);      // cards
inline const QColor kSubtle(0xEE, 0xF0, 0xF3);       // hover, segmented group background, grid lines
inline const QColor kBorder(0xE2, 0xE5, 0xEA);
inline const QColor kFieldBorder(0xD5, 0xDA, 0xE0);
inline const QColor kMapWorkspace(0xE9, 0xEB, 0xEE);  // around the map image

// Applies the Fusion style, the light palette, the application font and the stylesheet.
void apply(QApplication& app);

// A line icon from :/icons/svg/<name>.svg, with the orange variant for the checked (On) state.
QIcon icon(const QString& name);
// Maps one of the original QuickRoute icon names (e.g. "toolStripSave") to the new icon set.
// Falls back to the original PNG when there is no new icon for it.
QIcon legacyIcon(const QString& legacyName);

}  // namespace fr::ui::theme
