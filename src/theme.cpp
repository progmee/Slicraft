#include "theme.h"

#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QRegularExpression>
#include <QSettings>
#include <QStyleHints>

#include <algorithm>

namespace {

const QString sheetPath = QStringLiteral(":/assets/styles/customStyle.qss");
const QString settingsKey = QStringLiteral("appearance/mode");

QString modeToString(Theme::Mode __mode)
{
    switch (__mode) {
    case Theme::Mode::Dark:  return QStringLiteral("dark");
    case Theme::Mode::Light: return QStringLiteral("light");
    case Theme::Mode::System: break;
    }
    return QStringLiteral("system");
}

Theme::Mode modeFromString(const QString& __value)
{
    if (__value == QStringLiteral("dark"))  return Theme::Mode::Dark;
    if (__value == QStringLiteral("light")) return Theme::Mode::Light;
    return Theme::Mode::System;
}

} // namespace

QHash<QString, QString> ThemePalette::tokens() const
{
    return {
        { QStringLiteral("textPrimary"),      textPrimary },
        { QStringLiteral("textSecondary"),    textSecondary },
        { QStringLiteral("textMuted"),        textMuted },
        { QStringLiteral("textDisabled"),     textDisabled },
        { QStringLiteral("bgBase"),           bgBase },
        { QStringLiteral("bgPanel"),          bgPanel },
        { QStringLiteral("bgElevated"),       bgElevated },
        { QStringLiteral("bgHover"),          bgHover },
        { QStringLiteral("bgActive"),         bgActive },
        { QStringLiteral("bgTooltip"),        bgTooltip },
        { QStringLiteral("border"),           border },
        { QStringLiteral("borderStrong"),     borderStrong },
        { QStringLiteral("accent"),           accent },
        { QStringLiteral("accentHover"),      accentHover },
        { QStringLiteral("accentActive"),     accentActive },
        { QStringLiteral("onAccent"),         onAccent },
        { QStringLiteral("scrollThumb"),      scrollThumb },
        { QStringLiteral("scrollThumbHover"), scrollThumbHover },
        { QStringLiteral("canvasBase"),       canvasBase },
        { QStringLiteral("canvasAlt"),        canvasAlt },
    };
}

QString ThemePalette::expand(const QString& __sheet) const
{
    const QHash<QString, QString> map = tokens();

    // Longest name first: "@accent" is a prefix of "@accentHover", and
    // replacing it first would leave a dangling "Hover" in the sheet.
    QStringList names = map.keys();
    std::sort(names.begin(), names.end(), [](const QString& a, const QString& b) {
        return a.size() > b.size();
    });

    QString sheet = __sheet;
    for (const QString& name : names) {
        sheet.replace(QLatin1Char('@') + name, map.value(name));
    }

    // Dropped before the check below, because the comments in the template
    // talk *about* the tokens and would otherwise trip it every time.
    static const QRegularExpression comment(
        QStringLiteral("/\\*.*?\\*/"),
        QRegularExpression::DotMatchesEverythingOption);

    sheet.remove(comment);

    if (sheet.contains(QLatin1Char('@'))) {
        qWarning() << "Theme: stylesheet still contains unexpanded tokens;"
                   << "Qt will drop those declarations silently.";
    }

    return sheet;
}

ThemePalette Theme::darkPalette()
{
    ThemePalette p;

    p.textPrimary      = QStringLiteral("#F2F3F5");
    p.textSecondary    = QStringLiteral("#B5BAC1");
    p.textMuted        = QStringLiteral("#80848E");
    p.textDisabled     = QStringLiteral("#5C5E66");

    p.bgBase           = QStringLiteral("#313338");
    p.bgPanel          = QStringLiteral("#2B2D31");
    p.bgElevated       = QStringLiteral("#383A40");
    p.bgHover          = QStringLiteral("#3F4248");
    p.bgActive         = QStringLiteral("#4A4D55");
    p.bgTooltip        = QStringLiteral("#111214");

    p.border           = QStringLiteral("#26282C");
    p.borderStrong     = QStringLiteral("#4E5058");

    p.accent           = QStringLiteral("#5865F2");
    p.accentHover      = QStringLiteral("#4752C4");
    p.accentActive     = QStringLiteral("#3C45A5");
    p.onAccent         = QStringLiteral("#FFFFFF");

    p.scrollThumb      = QStringLiteral("#1E1F22");
    p.scrollThumbHover = QStringLiteral("#16171A");

    p.canvasBase       = QStringLiteral("#1E1F22");
    p.canvasAlt        = QStringLiteral("#232428");

    return p;
}

ThemePalette Theme::lightPalette()
{
    ThemePalette p;

    p.textPrimary      = QStringLiteral("#060607");
    p.textSecondary    = QStringLiteral("#4E5058");
    p.textMuted        = QStringLiteral("#6D6F78");
    p.textDisabled     = QStringLiteral("#A3A6AD");

    p.bgBase           = QStringLiteral("#FFFFFF");
    p.bgPanel          = QStringLiteral("#F2F3F5");
    p.bgElevated       = QStringLiteral("#FFFFFF");
    p.bgHover          = QStringLiteral("#E9EAEE");
    p.bgActive         = QStringLiteral("#DFE0E5");
    p.bgTooltip        = QStringLiteral("#FFFFFF");

    p.border           = QStringLiteral("#E3E5E8");
    p.borderStrong     = QStringLiteral("#C7CAD1");

    p.accent           = QStringLiteral("#5865F2");
    p.accentHover      = QStringLiteral("#4752C4");
    p.accentActive     = QStringLiteral("#3C45A5");
    p.onAccent         = QStringLiteral("#FFFFFF");

    p.scrollThumb      = QStringLiteral("#C7CAD1");
    p.scrollThumbHover = QStringLiteral("#B1B5BD");

    p.canvasBase       = QStringLiteral("#E3E5E8");
    p.canvasAlt        = QStringLiteral("#DADCE0");

    return p;
}

Theme::Theme(QObject* __parent)
    : QObject(__parent)
{
    QFile file(sheetPath);

    if (file.open(QFile::ReadOnly | QFile::Text)) {
        sheetTemplate = QString::fromUtf8(file.readAll());
    }
    else {
        qWarning() << "Theme: failed to read" << sheetPath << "- running unstyled.";
    }

    currentMode = modeFromString(QSettings().value(settingsKey).toString());

    // Only meaningful in Mode::System, but staying connected means a later
    // switch back to System picks up whatever the desktop reports by then.
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, [this]() {
                if (currentMode == Mode::System) {
                    reload();
                }
            });

    reload();
}

bool Theme::resolveDark() const
{
    switch (currentMode) {
    case Mode::Dark:  return true;
    case Mode::Light: return false;
    case Mode::System: break;
    }

    // Unknown is what a session without an XDG appearance portal reports --
    // WSLg among them -- so dark stands in as the product default.
    return QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
}

void Theme::reload()
{
    dark = resolveDark();
    currentPalette = dark ? darkPalette() : lightPalette();

    qApp->setStyleSheet(currentPalette.expand(sheetTemplate));

    emit changed();
}

void Theme::setMode(Mode __mode)
{
    if (__mode == currentMode) {
        return;
    }

    currentMode = __mode;
    QSettings().setValue(settingsKey, modeToString(__mode));

    reload();
}
