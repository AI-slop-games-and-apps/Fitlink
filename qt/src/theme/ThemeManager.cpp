#include "ThemeManager.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLibraryInfo>
#include <QPalette>
#include <QQuickStyle>
#include <QSettings>
#include <QStyleHints>

#include <algorithm>

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
#include <syslog.h>
#endif

namespace fitlink {

namespace {

void logTheme(const QString &msg) {
    qInfo().noquote() << "[FitLink]" << msg;
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    ::syslog(LOG_INFO, "[FitLink] %s", msg.toUtf8().constData());
#endif
}

const QString kStyleCutie = QStringLiteral("Cutie");
const QString kStyleKde = QStringLiteral("org.kde.desktop");
const QString kStyleMaterial = QStringLiteral("Material");
const QString kStyleFusion = QStringLiteral("Fusion");
const QString kStyleBasic = QStringLiteral("Basic");

// Styles the user may pick in Settings (besides "auto").
const QStringList kSelectableStyles = {
    kStyleCutie, kStyleKde, kStyleMaterial, kStyleFusion, kStyleBasic,
    QStringLiteral("Universal"), QStringLiteral("Imagine")
};

QStringList qmlImportPaths() {
    QStringList paths;
    paths << QLibraryInfo::path(QLibraryInfo::QmlImportsPath);
    for (const char *var : {"QML_IMPORT_PATH", "QML2_IMPORT_PATH"}) {
        const QString value = qEnvironmentVariable(var);
        if (!value.isEmpty()) {
            paths << value.split(QDir::listSeparator(), Qt::SkipEmptyParts);
        }
    }
    return paths;
}

bool styleAvailable(const QString &name) {
    // Material and Basic ship with Qt Quick Controls everywhere (including static Android builds).
    if (name == kStyleMaterial || name == kStyleBasic) {
        return true;
    }
    if (name == kStyleKde) {
        for (const QString &base : qmlImportPaths()) {
            if (QFileInfo::exists(base + QStringLiteral("/org/kde/desktop/qmldir"))) {
                return true;
            }
        }
        return false;
    }
    // Built-in and third-party styles live in <import path>/QtQuick/Controls/<name>/
    // (QQuickStyle has no public API to list them in Qt 6).
    const QString rel = QStringLiteral("/QtQuick/Controls/") + name + QStringLiteral("/qmldir");
    for (const QString &base : qmlImportPaths()) {
        if (QFileInfo::exists(base + rel)) {
            return true;
        }
    }
    // Statically linked Qt keeps its QML modules in the resource system.
    return QFileInfo::exists(QStringLiteral(":/qt-project.org/imports") + rel);
}

QColor resolveSystemAccentColor() {
    if (qGuiApp) {
        const QPalette pal = qGuiApp->palette();
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        QColor c = pal.color(QPalette::Active, QPalette::Accent);
        if (!c.isValid() || c.saturation() < 20) {
            c = pal.color(QPalette::Active, QPalette::Highlight);
        }
#else
        QColor c = pal.color(QPalette::Active, QPalette::Highlight);
#endif
        if (c.isValid() && c.saturation() >= 20 && c.lightness() >= 35 && c.lightness() <= 220) {
            return c;
        }
    }
    return QColor(QStringLiteral("#2563EB"));
}

QColor mixColor(const QColor &base, const QColor &tint, double tintRatio) {
    const double t = std::clamp(tintRatio, 0.0, 1.0);
    const double inv = 1.0 - t;
    const int r = static_cast<int>(base.red() * inv + tint.red() * t + 0.5);
    const int g = static_cast<int>(base.green() * inv + tint.green() * t + 0.5);
    const int b = static_cast<int>(base.blue() * inv + tint.blue() * t + 0.5);
    return QColor(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255));
}

} // namespace

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
    , m_desktop(detectDesktopEnvironment()) {
    logTheme(QStringLiteral("Detected desktop: %1 (XDG_CURRENT_DESKTOP=%2, DESKTOP_SESSION=%3)")
                 .arg(m_desktop,
                      qEnvironmentVariable("XDG_CURRENT_DESKTOP"),
                      qEnvironmentVariable("DESKTOP_SESSION")));
    load();

    if (qGuiApp) {
        qGuiApp->installEventFilter(this);
        if (auto *hints = qGuiApp->styleHints()) {
            connect(hints, &QStyleHints::colorSchemeChanged, this, [this]() {
                if (m_useSystemPalette) {
                    emit themeChanged();
                }
            });
        }
    }
}

// ---------------------------------------------------------------------------
// Desktop environment & style selection
// ---------------------------------------------------------------------------

QString ThemeManager::detectDesktopEnvironment() {
#if defined(Q_OS_ANDROID)
    return QStringLiteral("android");
#elif defined(Q_OS_WIN)
    return QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macos");
#else
    const QString raw = qEnvironmentVariable("XDG_CURRENT_DESKTOP") + QLatin1Char(':')
        + qEnvironmentVariable("XDG_SESSION_DESKTOP") + QLatin1Char(':')
        + qEnvironmentVariable("DESKTOP_SESSION");
    const QStringList tokens = raw.toLower().split(QLatin1Char(':'), Qt::SkipEmptyParts);

    auto has = [&tokens](const QStringList &names) {
        for (const QString &t : tokens) {
            for (const QString &n : names) {
                if (t == n || t.startsWith(n)) {
                    return true;
                }
            }
        }
        return false;
    };

    if (has({QStringLiteral("cutie")})) {
        return QStringLiteral("cutie");
    }
    if (has({QStringLiteral("kde"), QStringLiteral("plasma")})) {
        return QStringLiteral("kde");
    }
    if (has({QStringLiteral("gnome"), QStringLiteral("ubuntu"), QStringLiteral("unity"),
             QStringLiteral("budgie"), QStringLiteral("cinnamon"), QStringLiteral("x-cinnamon"),
             QStringLiteral("pantheon"), QStringLiteral("mate"), QStringLiteral("xfce"),
             QStringLiteral("lxde"), QStringLiteral("lxqt"), QStringLiteral("phosh")})) {
        return QStringLiteral("gtk");
    }
    return QStringLiteral("other");
#endif
}

QString ThemeManager::resolveStyle() const {
#if defined(Q_OS_ANDROID)
    // Android always uses Material: no desktop detection, overrides or style lookups.
    return kStyleMaterial;
#else
    // 1. Explicit "force Material" switch always wins.
    if (m_forceMaterial) {
        return kStyleMaterial;
    }
    // 2. Explicit user choice in Settings.
    if (m_styleOverride != QLatin1String("auto") && styleAvailable(m_styleOverride)) {
        return m_styleOverride;
    }
    // 3. Style chosen by the user through the environment.
    const QString envStyle = qEnvironmentVariable("QT_QUICK_CONTROLS_STYLE");
    if (!envStyle.isEmpty()) {
        return envStyle;
    }
    // 4. Follow the desktop environment.
    if (m_desktop == QLatin1String("cutie")) {
        return styleAvailable(kStyleCutie) ? kStyleCutie : kStyleMaterial;
    }
    if (m_desktop == QLatin1String("kde")) {
        if (styleAvailable(kStyleKde)) {
            return kStyleKde;
        }
        return styleAvailable(kStyleFusion) ? kStyleFusion : kStyleMaterial;
    }
    // GNOME/GTK desktops have no Qt Quick Controls style; Material together with the
    // system colour scheme and accent (see useSystemPalette) fits best.
    return kStyleMaterial;
#endif
}

void ThemeManager::applyStyle() {
    m_activeStyle = resolveStyle();
    if (m_activeStyle == kStyleMaterial && qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_THEME")) {
        qputenv("QT_QUICK_CONTROLS_MATERIAL_THEME", effectiveDarkMode() ? "Dark" : "Light");
    }
    QQuickStyle::setStyle(m_activeStyle);
    // Controls not implemented by a partial style (e.g. Cutie) fall back to Basic.
    QQuickStyle::setFallbackStyle(kStyleBasic);

    logTheme(QStringLiteral("Style selected: %1 (available: %2)")
                 .arg(m_activeStyle, availableStyles().join(QStringLiteral(", "))));
    logTheme(QStringLiteral("Theme selected: %1, palette: %2, accent: %3")
                 .arg(effectiveDarkMode() ? QStringLiteral("dark") : QStringLiteral("light"),
                      m_useSystemPalette ? QStringLiteral("system") : m_colorPaletteId,
                      accentColor().name()));
}

bool ThemeManager::useCutiePalette() const {
    return m_hasCutieAtmosphere && m_activeStyle == kStyleCutie;
}

void ThemeManager::setCutieAtmosphere(const QString &variant,
                                      const QString &primary,
                                      const QString &primaryAlpha,
                                      const QString &secondary,
                                      const QString &secondaryAlpha,
                                      const QString &accent,
                                      const QString &text) {
    m_cutieDark = variant.compare(QLatin1String("light"), Qt::CaseInsensitive) != 0;
    m_cutiePrimary = QColor(primary);
    m_cutiePrimaryAlpha = QColor(primaryAlpha);
    m_cutieSecondary = QColor(secondary);
    m_cutieSecondaryAlpha = QColor(secondaryAlpha);
    m_cutieAccent = QColor(accent);
    m_cutieText = QColor(text);
    m_hasCutieAtmosphere = true;

    logTheme(QStringLiteral("Cutie Atmosphere applied: variant=%1, primary=%2, accent=%3, text=%4")
                 .arg(variant, primary, accent, text));
    emit themeChanged();
}

QStringList ThemeManager::availableStyles() const {
#if defined(Q_OS_ANDROID)
    return {kStyleMaterial};
#else
    QStringList result;
    for (const QString &s : kSelectableStyles) {
        if (styleAvailable(s)) {
            result << s;
        }
    }
    return result;
#endif
}

bool ThemeManager::restartRequired() const {
    return !m_activeStyle.isEmpty() && resolveStyle() != m_activeStyle;
}

void ThemeManager::setStyleOverride(const QString &style) {
    const QString normalized = (style == QLatin1String("auto") || kSelectableStyles.contains(style))
        ? style : QStringLiteral("auto");
    if (m_styleOverride == normalized) {
        return;
    }
    m_styleOverride = normalized;
    save();
    emit styleSettingsChanged();
}

void ThemeManager::setForceMaterial(bool force) {
    if (m_forceMaterial == force) {
        return;
    }
    m_forceMaterial = force;
    save();
    emit styleSettingsChanged();
}

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------

void ThemeManager::load() {
    QSettings settings;
    m_styleOverride = settings.value(QStringLiteral("appearance/styleOverride"), QStringLiteral("auto")).toString();
    if (m_styleOverride != QLatin1String("auto") && !kSelectableStyles.contains(m_styleOverride)) {
        m_styleOverride = QStringLiteral("auto");
    }
    m_forceMaterial = settings.value(QStringLiteral("appearance/forceMaterial"), false).toBool();

    // On a native desktop style, follow the system colour scheme and accent by default.
    const bool defaultSystemPalette = (m_desktop == QLatin1String("cutie")
                                       || m_desktop == QLatin1String("kde")
                                       || m_desktop == QLatin1String("gtk"));
    m_useSystemPalette = settings.value(QStringLiteral("appearance/useSystemPalette"), defaultSystemPalette).toBool();
    m_darkMode = settings.value(QStringLiteral("appearance/darkTheme"), false).toBool();
    const QString savedPalette = settings.value(QStringLiteral("appearance/colorPaletteId"), QStringLiteral("cobalt")).toString();
    if (savedPalette == QLatin1String("teal") || savedPalette == QLatin1String("sage")
        || savedPalette == QLatin1String("indigo")) {
        m_colorPaletteId = savedPalette;
    } else {
        m_colorPaletteId = QStringLiteral("cobalt");
    }
}

void ThemeManager::save() const {
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/styleOverride"), m_styleOverride);
    settings.setValue(QStringLiteral("appearance/forceMaterial"), m_forceMaterial);
    settings.setValue(QStringLiteral("appearance/useSystemPalette"), m_useSystemPalette);
    settings.setValue(QStringLiteral("appearance/darkTheme"), m_darkMode);
    settings.setValue(QStringLiteral("appearance/colorPaletteId"), m_colorPaletteId);
}

// ---------------------------------------------------------------------------
// Palette
// ---------------------------------------------------------------------------

bool ThemeManager::eventFilter(QObject *watched, QEvent *event) {
    if (watched == qGuiApp && event && event->type() == QEvent::ApplicationPaletteChange) {
        if (m_useSystemPalette) {
            emit themeChanged();
        }
    }
    return QObject::eventFilter(watched, event);
}

void ThemeManager::setUseSystemPalette(bool enabled) {
    if (m_useSystemPalette == enabled) {
        return;
    }
    m_useSystemPalette = enabled;
    emit themeChanged();
    save();
}

void ThemeManager::setDarkMode(bool enabled) {
    if (!m_useSystemPalette && m_darkMode == enabled) {
        return;
    }
    m_useSystemPalette = false;
    m_darkMode = enabled;
    emit themeChanged();
    save();
}

void ThemeManager::toggleDarkMode() {
    const bool nextDark = !effectiveDarkMode();
    m_useSystemPalette = false;
    m_darkMode = nextDark;
    emit themeChanged();
    save();
}

bool ThemeManager::effectiveDarkMode() const {
    if (useCutiePalette()) {
        return m_cutieDark;
    }
    if (!m_useSystemPalette) {
        return m_darkMode;
    }
    if (qGuiApp) {
        if (auto *hints = qGuiApp->styleHints()) {
            const auto scheme = hints->colorScheme();
            if (scheme == Qt::ColorScheme::Dark) {
                return true;
            }
            if (scheme == Qt::ColorScheme::Light) {
                return false;
            }
        }
        const QColor winBg = qGuiApp->palette().color(QPalette::Window);
        if (winBg.isValid()) {
            return winBg.lightnessF() < 0.5;
        }
    }
    return m_darkMode;
}

void ThemeManager::setColorPaletteId(const QString &paletteId) {
    QString normalized = QStringLiteral("cobalt");
    if (paletteId == QLatin1String("teal") || paletteId == QLatin1String("sage")
        || paletteId == QLatin1String("indigo") || paletteId == QLatin1String("cobalt")) {
        normalized = paletteId;
    }
    if (!m_useSystemPalette && m_colorPaletteId == normalized) {
        return;
    }
    m_useSystemPalette = false;
    m_colorPaletteId = normalized;
    emit themeChanged();
    save();
}

QColor ThemeManager::accentColor() const {
    if (useCutiePalette() && m_cutieAccent.isValid()) {
        return m_cutieAccent;
    }
    if (m_useSystemPalette) {
        return resolveSystemAccentColor();
    }
    if (m_colorPaletteId == QLatin1String("teal")) return QColor(QStringLiteral("#0F766E"));
    if (m_colorPaletteId == QLatin1String("sage")) return QColor(QStringLiteral("#15803D"));
    if (m_colorPaletteId == QLatin1String("indigo")) return QColor(QStringLiteral("#4F46E5"));
    return QColor(QStringLiteral("#2563EB"));
}

QColor ThemeManager::accentPressedColor() const {
    if (useCutiePalette()) {
        return accentColor().darker(118);
    }
    if (m_useSystemPalette) {
        return resolveSystemAccentColor().darker(118);
    }
    if (m_colorPaletteId == QLatin1String("teal")) return QColor(QStringLiteral("#115E59"));
    if (m_colorPaletteId == QLatin1String("sage")) return QColor(QStringLiteral("#166534"));
    if (m_colorPaletteId == QLatin1String("indigo")) return QColor(QStringLiteral("#4338CA"));
    return QColor(QStringLiteral("#1D4ED8"));
}

QColor ThemeManager::accentTonalColor() const {
    if (useCutiePalette()) {
        QColor c = accentColor();
        c.setAlpha(64);
        return c;
    }
    const bool dark = effectiveDarkMode();
    if (m_useSystemPalette) {
        QColor c = resolveSystemAccentColor();
        c.setAlpha(dark ? 56 : 32);
        return c;
    }
    if (m_colorPaletteId == QLatin1String("teal")) {
        return dark ? QColor(20, 184, 166, 56) : QColor(QStringLiteral("#CCFBF1"));
    }
    if (m_colorPaletteId == QLatin1String("sage")) {
        return dark ? QColor(34, 197, 94, 56) : QColor(QStringLiteral("#DCFCE7"));
    }
    if (m_colorPaletteId == QLatin1String("indigo")) {
        return dark ? QColor(99, 102, 241, 56) : QColor(QStringLiteral("#EEF2FF"));
    }
    return dark ? QColor(37, 99, 235, 56) : QColor(QStringLiteral("#EFF6FF"));
}

QColor ThemeManager::accentBorderColor() const {
    if (useCutiePalette()) {
        QColor c = accentColor();
        c.setAlpha(140);
        return c;
    }
    const bool dark = effectiveDarkMode();
    if (m_useSystemPalette) {
        QColor c = resolveSystemAccentColor();
        c.setAlpha(dark ? 115 : 95);
        return c;
    }
    if (m_colorPaletteId == QLatin1String("teal")) {
        return dark ? QColor(45, 212, 191, 115) : QColor(QStringLiteral("#99F6E4"));
    }
    if (m_colorPaletteId == QLatin1String("sage")) {
        return dark ? QColor(74, 222, 128, 115) : QColor(QStringLiteral("#BBF7D0"));
    }
    if (m_colorPaletteId == QLatin1String("indigo")) {
        return dark ? QColor(129, 140, 248, 115) : QColor(QStringLiteral("#C7D2FE"));
    }
    return dark ? QColor(96, 165, 250, 115) : QColor(QStringLiteral("#BFDBFE"));
}

QColor ThemeManager::canvasColor() const {
    if (useCutiePalette()) {
        return QColor(Qt::transparent);
    }
    const QColor base = effectiveDarkMode() ? QColor(QStringLiteral("#0B0F17")) : QColor(QStringLiteral("#F6F7F9"));
    return mixColor(base, accentColor(), 0.04);
}

QColor ThemeManager::surfaceColor() const {
    if (useCutiePalette()) {
        if (m_cutieSecondaryAlpha.isValid()) return m_cutieSecondaryAlpha;
        if (m_cutiePrimaryAlpha.isValid()) return m_cutiePrimaryAlpha;
    }
    const bool dark = effectiveDarkMode();
    const QColor base = dark ? QColor(QStringLiteral("#121722")) : QColor(QStringLiteral("#FFFFFF"));
    return mixColor(base, accentColor(), dark ? 0.045 : 0.025);
}

QColor ThemeManager::surfaceSubtleColor() const {
    if (useCutiePalette()) {
        if (m_cutiePrimaryAlpha.isValid()) return m_cutiePrimaryAlpha;
        if (m_cutieSecondaryAlpha.isValid()) return m_cutieSecondaryAlpha;
    }
    const bool dark = effectiveDarkMode();
    const QColor base = dark ? QColor(QStringLiteral("#181F2C")) : QColor(QStringLiteral("#F8F9FA"));
    return mixColor(base, accentColor(), dark ? 0.06 : 0.045);
}

QColor ThemeManager::surfaceMutedColor() const {
    if (useCutiePalette()) {
        QColor c = m_cutieSecondary.isValid() ? m_cutieSecondary : m_cutiePrimary;
        if (c.isValid()) {
            c.setAlpha(180);
            return c;
        }
    }
    const bool dark = effectiveDarkMode();
    const QColor base = dark ? QColor(QStringLiteral("#202938")) : QColor(QStringLiteral("#F1F3F5"));
    return mixColor(base, accentColor(), dark ? 0.075 : 0.06);
}

QColor ThemeManager::borderColor() const {
    if (useCutiePalette()) {
        QColor c = textPrimaryColor();
        c.setAlpha(38);
        return c;
    }
    const bool dark = effectiveDarkMode();
    const QColor base = dark ? QColor(QStringLiteral("#252E3F")) : QColor(QStringLiteral("#E4E7EC"));
    return mixColor(base, accentColor(), dark ? 0.10 : 0.08);
}

QColor ThemeManager::borderStrongColor() const {
    if (useCutiePalette()) {
        QColor c = textPrimaryColor();
        c.setAlpha(76);
        return c;
    }
    const bool dark = effectiveDarkMode();
    const QColor base = dark ? QColor(QStringLiteral("#344055")) : QColor(QStringLiteral("#CFD5DE"));
    return mixColor(base, accentColor(), dark ? 0.10 : 0.08);
}

QColor ThemeManager::textPrimaryColor() const {
    if (useCutiePalette() && m_cutieText.isValid()) {
        return m_cutieText;
    }
    return effectiveDarkMode() ? QColor(QStringLiteral("#F1F5F9")) : QColor(QStringLiteral("#0F172A"));
}

QColor ThemeManager::textSecondaryColor() const {
    if (useCutiePalette()) {
        QColor c = textPrimaryColor();
        c.setAlpha(205);
        return c;
    }
    return effectiveDarkMode() ? QColor(QStringLiteral("#CBD5E1")) : QColor(QStringLiteral("#475569"));
}

QColor ThemeManager::textMutedColor() const {
    if (useCutiePalette()) {
        QColor c = textPrimaryColor();
        c.setAlpha(155);
        return c;
    }
    return effectiveDarkMode() ? QColor(QStringLiteral("#94A3B8")) : QColor(QStringLiteral("#64748B"));
}

} // namespace fitlink
