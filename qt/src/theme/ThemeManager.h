#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>

namespace fitlink {

// Owns everything related to appearance:
//  * palette / dark mode / accent colors exposed to QML as the `themeManager` context property
//  * detection of the desktop environment (Cutie, KDE, GNOME/GTK, ...)
//  * selection of the Qt Quick Controls style (must happen before QML is loaded)
class ThemeManager : public QObject {
    Q_OBJECT

    // Palette & colors
    Q_PROPERTY(bool useSystemPalette READ useSystemPalette WRITE setUseSystemPalette NOTIFY themeChanged)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY themeChanged)
    Q_PROPERTY(bool effectiveDarkMode READ effectiveDarkMode NOTIFY themeChanged)
    Q_PROPERTY(QString colorPaletteId READ colorPaletteId WRITE setColorPaletteId NOTIFY themeChanged)
    Q_PROPERTY(QColor accentColor READ accentColor NOTIFY themeChanged)
    Q_PROPERTY(QColor accentPressedColor READ accentPressedColor NOTIFY themeChanged)
    Q_PROPERTY(QColor accentTonalColor READ accentTonalColor NOTIFY themeChanged)
    Q_PROPERTY(QColor accentBorderColor READ accentBorderColor NOTIFY themeChanged)
    Q_PROPERTY(QColor canvasColor READ canvasColor NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceColor READ surfaceColor NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceSubtleColor READ surfaceSubtleColor NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceMutedColor READ surfaceMutedColor NOTIFY themeChanged)
    Q_PROPERTY(QColor borderColor READ borderColor NOTIFY themeChanged)
    Q_PROPERTY(QColor borderStrongColor READ borderStrongColor NOTIFY themeChanged)
    Q_PROPERTY(QColor textPrimaryColor READ textPrimaryColor NOTIFY themeChanged)
    Q_PROPERTY(QColor textSecondaryColor READ textSecondaryColor NOTIFY themeChanged)
    Q_PROPERTY(QColor textMutedColor READ textMutedColor NOTIFY themeChanged)

    // Style selection (takes effect on next start)
    Q_PROPERTY(QString desktopEnvironment READ desktopEnvironment CONSTANT)
    Q_PROPERTY(QString activeStyle READ activeStyle CONSTANT)
    Q_PROPERTY(QString styleOverride READ styleOverride WRITE setStyleOverride NOTIFY styleSettingsChanged)
    Q_PROPERTY(QStringList availableStyles READ availableStyles CONSTANT)
    Q_PROPERTY(bool restartRequired READ restartRequired NOTIFY styleSettingsChanged)

    // Android 9–17 edge-to-edge safe area insets (DIPs; always 0 on Linux/Windows/macOS)
    Q_PROPERTY(int safeTopInset READ safeTopInset NOTIFY safeAreaChanged)
    Q_PROPERTY(int safeBottomInset READ safeBottomInset NOTIFY safeAreaChanged)
    Q_PROPERTY(int safeLeftInset READ safeLeftInset NOTIFY safeAreaChanged)
    Q_PROPERTY(int safeRightInset READ safeRightInset NOTIFY safeAreaChanged)
    Q_PROPERTY(int androidApiLevel READ androidApiLevel CONSTANT)
    Q_PROPERTY(bool legacyBleLocationRequired READ legacyBleLocationRequired NOTIFY platformStateChanged)

public:
    explicit ThemeManager(QObject *parent = nullptr);

    // Resolves the style from settings + environment and applies it through QQuickStyle.
    // Call after QGuiApplication exists and before any QML is loaded.
    void applyStyle();

    // "cutie", "kde", "gtk" (GNOME and other GTK desktops), "android", "windows", "macos" or "other"
    static QString detectDesktopEnvironment();

    bool useSystemPalette() const { return m_useSystemPalette; }
    void setUseSystemPalette(bool enabled);
    bool darkMode() const { return m_darkMode; }
    void setDarkMode(bool enabled);
    bool effectiveDarkMode() const;
    QString colorPaletteId() const { return m_colorPaletteId; }
    void setColorPaletteId(const QString &paletteId);
    Q_INVOKABLE void toggleDarkMode();

    QColor accentColor() const;
    QColor accentPressedColor() const;
    QColor accentTonalColor() const;
    QColor accentBorderColor() const;
    QColor canvasColor() const;
    QColor surfaceColor() const;
    QColor surfaceSubtleColor() const;
    QColor surfaceMutedColor() const;
    QColor borderColor() const;
    QColor borderStrongColor() const;
    QColor textPrimaryColor() const;
    QColor textSecondaryColor() const;
    QColor textMutedColor() const;

    QString desktopEnvironment() const { return m_desktop; }
    QString activeStyle() const { return m_activeStyle; }
    QString styleOverride() const { return m_styleOverride; }
    void setStyleOverride(const QString &style);
    QStringList availableStyles() const;
    bool restartRequired() const;

    int safeTopInset() const { return m_safeTopInset; }
    int safeBottomInset() const { return m_safeBottomInset; }
    int safeLeftInset() const { return m_safeLeftInset; }
    int safeRightInset() const { return m_safeRightInset; }
    int androidApiLevel() const { return m_androidApiLevel; }
    bool legacyBleLocationRequired() const { return m_legacyBleLocationRequired; }

    Q_INVOKABLE void refreshSafeAreaInsets();
    Q_INVOKABLE void refreshPlatformState();
    Q_INVOKABLE void openLocationSettings();

signals:
    void themeChanged();
    void styleSettingsChanged();
    void safeAreaChanged();
    void platformStateChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QString resolveStyle() const;
    void syncAndroidSystemBars() const;
    void load();
    void save() const;

    QString m_desktop;
    QString m_activeStyle;
    QString m_styleOverride = QStringLiteral("auto");

    bool m_useSystemPalette = false;
    bool m_darkMode = false;
    QString m_colorPaletteId = QStringLiteral("cobalt");

    int m_safeTopInset = 0;
    int m_safeBottomInset = 0;
    int m_safeLeftInset = 0;
    int m_safeRightInset = 0;
    int m_androidApiLevel = 0;
    bool m_legacyBleLocationRequired = false;
};

} // namespace fitlink
