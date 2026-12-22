#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QHash>
#include <QObject>
#include <QString>

// One complete set of colour tokens.
//
// The QString fields are substituted into assets/styles/customStyle.qss, which
// is a template rather than a finished sheet. canvasBase/canvasAlt are also
// read directly by ImageView, which paints its chequerboard by hand because
// QSS cannot express it.
struct ThemePalette {
    QString textPrimary;
    QString textSecondary;
    QString textMuted;
    QString textDisabled;

    QString bgBase;
    QString bgPanel;
    QString bgElevated;
    QString bgHover;
    QString bgActive;
    QString bgTooltip;

    QString border;
    QString borderStrong;

    QString accent;
    QString accentHover;
    QString accentActive;
    QString onAccent;

    QString scrollThumb;
    QString scrollThumbHover;

    QString canvasBase;
    QString canvasAlt;

    QHash<QString, QString> tokens() const;
    QString expand(const QString& __sheet) const;
};

// Owns the application stylesheet: resolves which palette is active, expands
// the template into it, and re-applies on demand. Follows the desktop light/
// dark preference in Mode::System, which is also the default.
class Theme : public QObject
{
    Q_OBJECT

public:
    enum class Mode { System, Dark, Light };
    Q_ENUM(Mode)

    explicit Theme(QObject* __parent = nullptr);

    Mode mode() const { return currentMode; }
    void setMode(Mode __mode);

    bool isDark() const { return dark; }
    const ThemePalette& palette() const { return currentPalette; }

    static ThemePalette darkPalette();
    static ThemePalette lightPalette();

signals:
    void changed();

private:
    void reload();
    bool resolveDark() const;

    Mode currentMode = Mode::System;
    bool dark = true;
    ThemePalette currentPalette;
    QString sheetTemplate;
};

#endif // THEME_H
