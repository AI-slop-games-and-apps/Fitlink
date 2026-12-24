#pragma once

#include <QColor>
#include <QObject>
#include <QString>

namespace fitlink {

// Lean cross-platform appearance manager exposed to QML as `themeManager`:
//  * Independent `themeMode` ("system" | "light" | "dark") and
//    `accentId` ("system" | "cobalt" | "teal" | "sage" | "indigo")
//  * Precomputed opaque semantic color tokens updated only when mode/accent/OS theme changes
//  * Edge-to-edge Android safe-area window insets (0 on desktop)
class ThemeManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString themeMode READ themeMode WRITE setThemeMode NOTIFY themeChanged)
    Q_PROPERTY(QString accentId READ accentId WRITE setAccentId NOTIFY themeChanged)
    Q_PROPERTY(bool effectiveDarkMode READ effectiveDarkMode NOTIFY themeChanged)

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

    Q_PROPERTY(int safeTopInset READ safeTopInset NOTIFY safeAreaChanged)
    Q_PROPERTY(int safeBottomInset READ safeBottomInset NOTIFY safeAreaChanged)
    Q_PROPERTY(int safeLeftInset READ safeLeftInset NOTIFY safeAreaChanged)
    Q_PROPERTY(int safeRightInset READ safeRightInset NOTIFY safeAreaChanged)

public:
    struct PaletteTokens {
        bool dark = false;
        QColor accent;
        QColor accentPressed;
        QColor accentTonal;
        QColor accentBorder;
        QColor canvas;
        QColor surface;
        QColor surfaceSubtle;
        QColor surfaceMuted;
        QColor border;
        QColor borderStrong;
        QColor textPrimary;
        QColor textSecondary;
        QColor textMuted;

        bool operator==(const PaletteTokens &other) const;
        bool operator!=(const PaletteTokens &other) const { return !(*this == other); }
    };

    explicit ThemeManager(QObject *parent = nullptr);

    // Applies Qt Quick Controls Material style (or honors QT_QUICK_CONTROLS_STYLE on desktop).
    // Call after QGuiApplication exists and before QQmlApplicationEngine loads QML.
    void applyStyle();

    QString themeMode() const { return m_themeMode; }
    void setThemeMode(const QString &mode);

    QString accentId() const { return m_accentId; }
    void setAccentId(const QString &id);

    bool effectiveDarkMode() const { return m_tokens.dark; }
    Q_INVOKABLE void toggleDarkMode();

    QColor accentColor() const { return m_tokens.accent; }
    QColor accentPressedColor() const { return m_tokens.accentPressed; }
    QColor accentTonalColor() const { return m_tokens.accentTonal; }
    QColor accentBorderColor() const { return m_tokens.accentBorder; }
    QColor canvasColor() const { return m_tokens.canvas; }
    QColor surfaceColor() const { return m_tokens.surface; }
    QColor surfaceSubtleColor() const { return m_tokens.surfaceSubtle; }
    QColor surfaceMutedColor() const { return m_tokens.surfaceMuted; }
    QColor borderColor() const { return m_tokens.border; }
    QColor borderStrongColor() const { return m_tokens.borderStrong; }
    QColor textPrimaryColor() const { return m_tokens.textPrimary; }
    QColor textSecondaryColor() const { return m_tokens.textSecondary; }
    QColor textMutedColor() const { return m_tokens.textMuted; }

    int safeTopInset() const { return m_safeTopInset; }
    int safeBottomInset() const { return m_safeBottomInset; }
    int safeLeftInset() const { return m_safeLeftInset; }
    int safeRightInset() const { return m_safeRightInset; }

    Q_INVOKABLE void refreshSafeAreaInsets();

signals:
    void themeChanged();
    void safeAreaChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool resolveDarkMode() const;
    QColor resolveAccentColor(bool dark) const;
    void rebuildPalette(bool emitIfChanged);
    void syncAndroidSystemBars() const;
    void load();
    void save() const;

    QString m_themeMode = QStringLiteral("system"); // "system" | "light" | "dark"
    QString m_accentId = QStringLiteral("system");  // "system" | "cobalt" | "teal" | "sage" | "indigo"
    PaletteTokens m_tokens;

    int m_safeTopInset = 0;
    int m_safeBottomInset = 0;
    int m_safeLeftInset = 0;
    int m_safeRightInset = 0;
};

} // namespace fitlink
