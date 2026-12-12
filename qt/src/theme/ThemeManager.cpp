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
#include <cmath>

namespace fitlink {

namespace {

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
    // Check both built-in (<import path>/QtQuick/Controls/<name>/qmldir) and standalone /
    // dotted third-party styles (<import path>/<name with '.' as '/'>/qmldir, e.g. Cutie or org/kde/desktop).
    const QString controlsRel = QStringLiteral("/QtQuick/Controls/") + name + QStringLiteral("/qmldir");
    QString modulePath = name;
    modulePath.replace(QLatin1Char('.'), QLatin1Char('/'));
    const QString directRel = QLatin1Char('/') + modulePath + QStringLiteral("/qmldir");

    for (const QString &base : qmlImportPaths()) {
        if (QFileInfo::exists(base + controlsRel) || QFileInfo::exists(base + directRel)) {
            return true;
        }
    }
    // Statically linked Qt keeps its QML modules in the resource system.
    return QFileInfo::exists(QStringLiteral(":/qt-project.org/imports") + controlsRel)
        || QFileInfo::exists(QStringLiteral(":/qt-project.org/imports") + directRel);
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
    qDebug() << "[FitLink] Detected desktop:" << m_desktop;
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
    if (m_activeStyle == kStyleMaterial) {
        if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_THEME")) {
            qputenv("QT_QUICK_CONTROLS_MATERIAL_THEME", effectiveDarkMode() ? "Dark" : "Light");
        }
        const QByteArray accentHex = accentColor().name().toUtf8();
        if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_ACCENT")) {
            qputenv("QT_QUICK_CONTROLS_MATERIAL_ACCENT", accentHex);
        }
        if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_PRIMARY")) {
            qputenv("QT_QUICK_CONTROLS_MATERIAL_PRIMARY", accentHex);
        }
    }
    QQuickStyle::setStyle(m_activeStyle);
    // Controls not implemented by a partial style (e.g. Cutie) fall back to Basic.
    QQuickStyle::setFallbackStyle(kStyleBasic);

    qDebug() << "[FitLink] Style selected:" << m_activeStyle << "available:" << availableStyles();
    qDebug() << "[FitLink] Theme selected:" << (effectiveDarkMode() ? "dark" : "light")
             << "palette:" << (m_useSystemPalette ? QStringLiteral("system") : m_colorPaletteId)
             << "accent:" << accentColor().name();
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
    if (m_useSystemPalette) {
        return resolveSystemAccentColor();
    }
    if (m_colorPaletteId == QLatin1String("teal")) return QColor(QStringLiteral("#0F766E"));
    if (m_colorPaletteId == QLatin1String("sage")) return QColor(QStringLiteral("#15803D"));
    if (m_colorPaletteId == QLatin1String("indigo")) return QColor(QStringLiteral("#4F46E5"));
    return QColor(QStringLiteral("#2563EB"));
}

QColor ThemeManager::accentPressedColor() const {
    if (m_useSystemPalette) {
        return resolveSystemAccentColor().darker(118);
    }
    if (m_colorPaletteId == QLatin1String("teal")) return QColor(QStringLiteral("#115E59"));
    if (m_colorPaletteId == QLatin1String("sage")) return QColor(QStringLiteral("#166534"));
    if (m_colorPaletteId == QLatin1String("indigo")) return QColor(QStringLiteral("#4338CA"));
    return QColor(QStringLiteral("#1D4ED8"));
}

QColor ThemeManager::accentTonalColor() const {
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
    if (m_useSystemPalette && qGuiApp) {
        const QColor win = qGuiApp->palette().color(QPalette::Window);
        if (win.isValid()) {
            return win;
        }
    }
    const QColor base = effectiveDarkMode() ? QColor(QStringLiteral("#0B0F17")) : QColor(QStringLiteral("#F6F7F9"));
    return mixColor(base, accentColor(), 0.04);
}

QColor ThemeManager::surfaceColor() const {
    if (m_useSystemPalette && qGuiApp) {
        const QColor base = qGuiApp->palette().color(QPalette::Base);
        if (base.isValid()) {
            return base;
        }
    }
    const bool dark = effectiveDarkMode();
    const QColor base = dark ? QColor(QStringLiteral("#121722")) : QColor(QStringLiteral("#FFFFFF"));
    return mixColor(base, accentColor(), dark ? 0.045 : 0.025);
}

QColor ThemeManager::surfaceSubtleColor() const {
    if (m_useSystemPalette && qGuiApp) {
        const QColor alt = qGuiApp->palette().color(QPalette::AlternateBase);
        if (alt.isValid()) {
            return alt;
        }
    }
    const bool dark = effectiveDarkMode();
    const QColor base = dark ? QColor(QStringLiteral("#181F2C")) : QColor(QStringLiteral("#F8F9FA"));
    return mixColor(base, accentColor(), dark ? 0.06 : 0.045);
}

QColor ThemeManager::surfaceMutedColor() const {
    const bool dark = effectiveDarkMode();
    if (m_useSystemPalette && qGuiApp) {
        const QColor surf = surfaceColor();
        const QColor midlight = qGuiApp->palette().color(QPalette::Midlight);
        if (midlight.isValid()) {
            const double diff = midlight.lightnessF() - surf.lightnessF();
            // On dark themes muted hover fills should be slightly lighter than surface;
            // on light themes slightly darker. Fall back to a subtle blend if QPalette::Midlight
            // has poor contrast or inverted direction.
            if (dark ? (diff >= 0.03 && diff <= 0.18) : (diff <= -0.02 && diff >= -0.15)) {
                return midlight;
            }
        }
        return mixColor(surf, textPrimaryColor(), dark ? 0.09 : 0.06);
    }
    const QColor base = dark ? QColor(QStringLiteral("#202938")) : QColor(QStringLiteral("#F1F3F5"));
    return mixColor(base, accentColor(), dark ? 0.075 : 0.06);
}

QColor ThemeManager::borderColor() const {
    const bool dark = effectiveDarkMode();
    if (m_useSystemPalette && qGuiApp) {
        const QColor surf = surfaceColor();
        const QColor mid = qGuiApp->palette().color(QPalette::Mid);
        if (mid.isValid() && std::abs(mid.lightnessF() - surf.lightnessF()) >= 0.06) {
            return mid;
        }
        return mixColor(surf, textPrimaryColor(), dark ? 0.16 : 0.12);
    }
    const QColor base = dark ? QColor(QStringLiteral("#252E3F")) : QColor(QStringLiteral("#E4E7EC"));
    return mixColor(base, accentColor(), dark ? 0.10 : 0.08);
}

QColor ThemeManager::borderStrongColor() const {
    const bool dark = effectiveDarkMode();
    if (m_useSystemPalette && qGuiApp) {
        const QColor surf = surfaceColor();
        if (!dark) {
            const QColor darkRole = qGuiApp->palette().color(QPalette::Dark);
            if (darkRole.isValid() && std::abs(darkRole.lightnessF() - surf.lightnessF()) >= 0.10) {
                return darkRole;
            }
        }
        // On dark desktop themes QPalette::Dark is often darker than the surface (nearly invisible),
        // so blend toward WindowText for reliable input/card border contrast.
        return mixColor(surf, textPrimaryColor(), dark ? 0.26 : 0.20);
    }
    const QColor base = dark ? QColor(QStringLiteral("#344055")) : QColor(QStringLiteral("#CFD5DE"));
    return mixColor(base, accentColor(), dark ? 0.10 : 0.08);
}

QColor ThemeManager::textPrimaryColor() const {
    if (m_useSystemPalette && qGuiApp) {
        const QColor text = qGuiApp->palette().color(QPalette::WindowText);
        if (text.isValid()) {
            return text;
        }
    }
    return effectiveDarkMode() ? QColor(QStringLiteral("#F1F5F9")) : QColor(QStringLiteral("#0F172A"));
}

QColor ThemeManager::textSecondaryColor() const {
    if (m_useSystemPalette && qGuiApp) {
        QColor text = qGuiApp->palette().color(QPalette::WindowText);
        if (text.isValid()) {
            text.setAlpha(205);
            return text;
        }
    }
    return effectiveDarkMode() ? QColor(QStringLiteral("#CBD5E1")) : QColor(QStringLiteral("#475569"));
}

QColor ThemeManager::textMutedColor() const {
    if (m_useSystemPalette && qGuiApp) {
        const QColor placeholder = qGuiApp->palette().color(QPalette::PlaceholderText);
        if (placeholder.isValid()) {
            return placeholder;
        }
    }
    return effectiveDarkMode() ? QColor(QStringLiteral("#94A3B8")) : QColor(QStringLiteral("#64748B"));
}

} // namespace fitlink
