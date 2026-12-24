#include "ThemeManager.h"

#include <QEvent>
#include <QGuiApplication>
#include <QPalette>
#include <QQuickStyle>
#include <QSettings>
#include <QStyleHints>
#include <QTimer>

#if defined(Q_OS_ANDROID)
#include <QJniEnvironment>
#include <QJniObject>
#include <jni.h>
#endif

#include <algorithm>

namespace fitlink {

namespace {

struct BuiltinAccent {
    const char *id;
    const char *hex;
};

constexpr BuiltinAccent kBuiltinAccents[] = {
    { "cobalt", "#2563EB" },
    { "teal",   "#0F766E" },
    { "sage",   "#15803D" },
    { "indigo", "#4F46E5" }
};

QString normalizeThemeMode(const QString &mode) {
    if (mode == QLatin1String("light") || mode == QLatin1String("dark")) {
        return mode;
    }
    return QStringLiteral("system");
}

QString normalizeAccentId(const QString &id) {
    for (const auto &entry : kBuiltinAccents) {
        if (id == QLatin1String(entry.id)) {
            return id;
        }
    }
    return QStringLiteral("system");
}

QColor mixColor(const QColor &base, const QColor &tint, double tintRatio) {
    const double t = std::clamp(tintRatio, 0.0, 1.0);
    const double inv = 1.0 - t;
    const int r = static_cast<int>(base.red() * inv + tint.red() * t + 0.5);
    const int g = static_cast<int>(base.green() * inv + tint.green() * t + 0.5);
    const int b = static_cast<int>(base.blue() * inv + tint.blue() * t + 0.5);
    return QColor(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255));
}

QColor querySystemAccentColor(bool darkTheme) {
#if defined(Q_OS_ANDROID)
    QJniEnvironment env;
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (context.isValid()) {
        const jint argb = QJniObject::callStaticMethod<jint>(
            "org/fitlink/watch/FitLinkSystemHelper",
            "resolveMaterialYouAccentArgb",
            "(Landroid/content/Context;Z)I",
            context.object<jobject>(),
            static_cast<jboolean>(darkTheme ? JNI_TRUE : JNI_FALSE)
        );
        if (!env.checkAndClearExceptions() && argb != 0) {
            const QColor dynamicAccent = QColor::fromRgba(static_cast<QRgb>(argb));
            if (dynamicAccent.isValid()) {
                return dynamicAccent;
            }
        }
    } else {
        env.checkAndClearExceptions();
    }
#else
    Q_UNUSED(darkTheme);
#endif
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

ThemeManager::PaletteTokens buildTokens(bool dark, const QColor &accent) {
    const QColor canvasBase(dark ? QStringLiteral("#0B0F17") : QStringLiteral("#F6F7F9"));
    const QColor surfaceBase(dark ? QStringLiteral("#121722") : QStringLiteral("#FFFFFF"));
    const QColor subtleBase(dark ? QStringLiteral("#181F2C") : QStringLiteral("#F8F9FA"));
    const QColor mutedBase(dark ? QStringLiteral("#202938") : QStringLiteral("#F1F3F5"));
    const QColor borderBase(dark ? QStringLiteral("#252E3F") : QStringLiteral("#E4E7EC"));
    const QColor borderStrongBase(dark ? QStringLiteral("#344055") : QStringLiteral("#CFD5DE"));

    ThemeManager::PaletteTokens t;
    t.dark = dark;
    t.accent = accent;
    t.accentPressed = accent.darker(116);
    // Pre-mixed opaque tonal & border colors keep QML Rectangles in Qt's fast opaque scene-graph batch
    t.accentTonal = mixColor(surfaceBase, accent, dark ? 0.22 : 0.10);
    t.accentBorder = mixColor(surfaceBase, accent, dark ? 0.45 : 0.30);
    t.canvas = mixColor(canvasBase, accent, 0.04);
    t.surface = mixColor(surfaceBase, accent, dark ? 0.045 : 0.025);
    t.surfaceSubtle = mixColor(subtleBase, accent, dark ? 0.06 : 0.045);
    t.surfaceMuted = mixColor(mutedBase, accent, dark ? 0.075 : 0.06);
    t.border = mixColor(borderBase, accent, dark ? 0.10 : 0.08);
    t.borderStrong = mixColor(borderStrongBase, accent, dark ? 0.10 : 0.08);
    t.textPrimary = QColor(dark ? QStringLiteral("#F1F5F9") : QStringLiteral("#0F172A"));
    t.textSecondary = QColor(dark ? QStringLiteral("#CBD5E1") : QStringLiteral("#475569"));
    t.textMuted = QColor(dark ? QStringLiteral("#94A3B8") : QStringLiteral("#64748B"));
    return t;
}

} // namespace

bool ThemeManager::PaletteTokens::operator==(const PaletteTokens &o) const {
    return dark == o.dark
        && accent == o.accent
        && accentPressed == o.accentPressed
        && accentTonal == o.accentTonal
        && accentBorder == o.accentBorder
        && canvas == o.canvas
        && surface == o.surface
        && surfaceSubtle == o.surfaceSubtle
        && surfaceMuted == o.surfaceMuted
        && border == o.border
        && borderStrong == o.borderStrong
        && textPrimary == o.textPrimary
        && textSecondary == o.textSecondary
        && textMuted == o.textMuted;
}

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent) {
    load();
    rebuildPalette(false);

    connect(this, &ThemeManager::themeChanged, this, [this]() {
        syncAndroidSystemBars();
    });

    if (qGuiApp) {
        qGuiApp->installEventFilter(this);
        if (auto *hints = qGuiApp->styleHints()) {
            connect(hints, &QStyleHints::colorSchemeChanged, this, [this]() {
                if (m_themeMode == QLatin1String("system") || m_accentId == QLatin1String("system")) {
                    rebuildPalette(true);
                }
            });
        }
        connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) {
                refreshSafeAreaInsets();
                if (m_themeMode == QLatin1String("system") || m_accentId == QLatin1String("system")) {
                    rebuildPalette(true);
                }
                syncAndroidSystemBars();
            }
        });
    }

#if defined(Q_OS_ANDROID)
    QTimer::singleShot(150, this, [this]() {
        refreshSafeAreaInsets();
        syncAndroidSystemBars();
    });
#endif
}

void ThemeManager::applyStyle() {
#if defined(Q_OS_ANDROID)
    const QString style = QStringLiteral("Material");
#else
    const QString envStyle = qEnvironmentVariable("QT_QUICK_CONTROLS_STYLE");
    const QString style = envStyle.isEmpty() ? QStringLiteral("Material") : envStyle;
#endif
    if (style == QLatin1String("Material")) {
        if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_THEME")) {
            qputenv("QT_QUICK_CONTROLS_MATERIAL_THEME", m_tokens.dark ? "Dark" : "Light");
        }
        const QByteArray accentHex = m_tokens.accent.name().toUtf8();
        if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_ACCENT")) {
            qputenv("QT_QUICK_CONTROLS_MATERIAL_ACCENT", accentHex);
        }
        if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_PRIMARY")) {
            qputenv("QT_QUICK_CONTROLS_MATERIAL_PRIMARY", accentHex);
        }
    }
    QQuickStyle::setStyle(style);
    QQuickStyle::setFallbackStyle(QStringLiteral("Basic"));
}

bool ThemeManager::eventFilter(QObject *watched, QEvent *event) {
    if (watched == qGuiApp && event && event->type() == QEvent::ApplicationPaletteChange) {
        if (m_themeMode == QLatin1String("system") || m_accentId == QLatin1String("system")) {
            rebuildPalette(true);
        }
    }
    return QObject::eventFilter(watched, event);
}

void ThemeManager::setThemeMode(const QString &mode) {
    const QString normalized = normalizeThemeMode(mode);
    if (m_themeMode == normalized) {
        return;
    }
    m_themeMode = normalized;
    save();
    rebuildPalette(true);
}

void ThemeManager::setAccentId(const QString &id) {
    const QString normalized = normalizeAccentId(id);
    if (m_accentId == normalized) {
        return;
    }
    m_accentId = normalized;
    save();
    rebuildPalette(true);
}

void ThemeManager::toggleDarkMode() {
    setThemeMode(m_tokens.dark ? QStringLiteral("light") : QStringLiteral("dark"));
}

bool ThemeManager::resolveDarkMode() const {
    if (m_themeMode == QLatin1String("dark")) {
        return true;
    }
    if (m_themeMode == QLatin1String("light")) {
        return false;
    }
    if (qGuiApp) {
        if (auto *hints = qGuiApp->styleHints()) {
            const auto scheme = hints->colorScheme();
            if (scheme == Qt::ColorScheme::Dark) return true;
            if (scheme == Qt::ColorScheme::Light) return false;
        }
        const QColor winBg = qGuiApp->palette().color(QPalette::Window);
        if (winBg.isValid()) {
            return winBg.lightnessF() < 0.5;
        }
    }
    return false;
}

QColor ThemeManager::resolveAccentColor(bool dark) const {
    for (const auto &entry : kBuiltinAccents) {
        if (m_accentId == QLatin1String(entry.id)) {
            return QColor(QLatin1String(entry.hex));
        }
    }
    return querySystemAccentColor(dark);
}

void ThemeManager::rebuildPalette(bool emitIfChanged) {
    const bool dark = resolveDarkMode();
    const QColor accent = resolveAccentColor(dark);
    const PaletteTokens next = buildTokens(dark, accent);
    if (next != m_tokens) {
        m_tokens = next;
        if (emitIfChanged) {
            emit themeChanged();
        }
    }
}

void ThemeManager::load() {
    QSettings settings;
    if (settings.contains(QStringLiteral("appearance/themeMode"))) {
        m_themeMode = normalizeThemeMode(settings.value(QStringLiteral("appearance/themeMode")).toString());
    } else {
        // Migrate seamlessly from legacy useSystemPalette + darkTheme keys
        const bool legacySystem = settings.value(QStringLiteral("appearance/useSystemPalette"), true).toBool();
        const bool legacyDark = settings.value(QStringLiteral("appearance/darkTheme"), false).toBool();
        m_themeMode = legacySystem ? QStringLiteral("system") : (legacyDark ? QStringLiteral("dark") : QStringLiteral("light"));
    }

    if (settings.contains(QStringLiteral("appearance/accentId"))) {
        m_accentId = normalizeAccentId(settings.value(QStringLiteral("appearance/accentId")).toString());
    } else {
        const bool legacySystem = settings.value(QStringLiteral("appearance/useSystemPalette"), true).toBool();
        const QString legacyColor = settings.value(QStringLiteral("appearance/colorPaletteId"), QStringLiteral("cobalt")).toString();
        m_accentId = legacySystem ? QStringLiteral("system") : normalizeAccentId(legacyColor);
    }
}

void ThemeManager::save() const {
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/themeMode"), m_themeMode);
    settings.setValue(QStringLiteral("appearance/accentId"), m_accentId);
}

void ThemeManager::refreshSafeAreaInsets() {
#if defined(Q_OS_ANDROID)
    QJniEnvironment env;
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        env.checkAndClearExceptions();
        return;
    }

    QJniObject insetsObj = QJniObject::callStaticObjectMethod(
        "org/fitlink/watch/FitLinkSystemHelper",
        "getSafeAreaInsetsDp",
        "(Landroid/content/Context;)[I",
        context.object<jobject>()
    );
    if (env.checkAndClearExceptions() || !insetsObj.isValid()) {
        return;
    }

    jintArray arr = insetsObj.object<jintArray>();
    if (!arr || env->GetArrayLength(arr) < 4) {
        return;
    }
    jint vals[4] = {0, 0, 0, 0};
    env->GetIntArrayRegion(arr, 0, 4, vals);
    if (env.checkAndClearExceptions()) {
        return;
    }

    const int top = std::max(0, static_cast<int>(vals[0]));
    const int bottom = std::max(0, static_cast<int>(vals[1]));
    const int left = std::max(0, static_cast<int>(vals[2]));
    const int right = std::max(0, static_cast<int>(vals[3]));

    if (top != m_safeTopInset || bottom != m_safeBottomInset
        || left != m_safeLeftInset || right != m_safeRightInset) {
        m_safeTopInset = top;
        m_safeBottomInset = bottom;
        m_safeLeftInset = left;
        m_safeRightInset = right;
        emit safeAreaChanged();
    }
#endif
}

void ThemeManager::syncAndroidSystemBars() const {
#if defined(Q_OS_ANDROID)
    QJniEnvironment env;
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        env.checkAndClearExceptions();
        return;
    }
    QJniObject::callStaticMethod<void>(
        "org/fitlink/watch/FitLinkSystemHelper",
        "applySystemBarAppearance",
        "(Landroid/content/Context;ZI)V",
        context.object<jobject>(),
        static_cast<jboolean>(m_tokens.dark ? JNI_TRUE : JNI_FALSE),
        static_cast<jint>(m_tokens.surface.rgba())
    );
    env.checkAndClearExceptions();
#endif
}

} // namespace fitlink
