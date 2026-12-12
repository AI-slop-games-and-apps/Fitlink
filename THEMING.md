# FitLink Theming Architecture

FitLink uses a unified semantic theming system across both its **native Qt 6 / QML application** (Debian, Droidian, Android) and its **React / Tailwind CSS web application**. Both platforms share the same accent palettes, light/dark surface ramps, subtle accent-tinted containers, and OS theme/accent tracking.

---

## 1. Color System & Subtle Accent Tinting

### Built-in Accent Palettes

Users can either follow their operating system's theme and accent color or choose one of four built-in palettes:

| ID | Label | Accent | Pressed / Hover | Tonal (Light) | Tonal (Dark) | Border (Light) | Border (Dark) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `cobalt` *(default)* | Cobalt Blue | `#2563EB` | `#1D4ED8` | `#EFF6FF` | `rgba(37, 99, 235, 0.22)` | `#BFDBFE` | `rgba(96, 165, 250, 0.45)` |
| `teal` | Deep Teal | `#0F766E` | `#115E59` | `#CCFBF1` | `rgba(20, 184, 166, 0.22)` | `#99F6E4` | `rgba(45, 212, 191, 0.45)` |
| `sage` | Pine Sage | `#15803D` | `#166534` | `#DCFCE7` | `rgba(34, 197, 94, 0.22)` | `#BBF7D0` | `rgba(74, 222, 128, 0.45)` |
| `indigo` | Slate Indigo | `#4F46E5` | `#4338CA` | `#EEF2FF` | `rgba(99, 102, 241, 0.22)` | `#C7D2FE` | `rgba(129, 140, 248, 0.45)` |

*(In Qt C++, dark tonal alpha is `56/255` ≈ `0.22`, and dark accent border alpha is `115/255` ≈ `0.45`.)*

### Accent-Tinted Surfaces & Borders

Rather than using flat neutral grays, every container surface, canvas background, and hairline border is subtly blended with the active accent color (`mixColor()` in Qt C++ and `color-mix(in srgb, ...)` in Web CSS):

| Semantic Token | Light Base | Light Accent Tint | Dark Base | Dark Accent Tint |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas** | `#F6F7F9` | 4.0% | `#0B0F17` | 4.0% |
| **Surface** (cards, dialogs, nav rail) | `#FFFFFF` | 2.5% | `#121722` | 4.5% |
| **Surface Subtle** (nested panels, rows) | `#F8F9FA` | 4.5% | `#181F2C` | 6.0% |
| **Surface Muted** (hover / pressed fills) | `#F1F3F5` | 6.0% | `#202938` | 7.5% |
| **Border** (hairlines, dividers) | `#E4E7EC` | 8.0% | `#252E3F` | 10.0% |
| **Border Strong** (inputs, outlines) | `#CFD5DE` | 8.0% | `#344055` | 10.0% |

### Typography Tokens

| Semantic Token | Light | Dark |
| :--- | :--- | :--- |
| **Text Primary** | `#0F172A` | `#F1F5F9` |
| **Text Secondary** | `#475569` | `#CBD5E1` |
| **Text Muted** | `#64748B` | `#94A3B8` |

---

## 2. Native Qt 6 / QML Theming (`ThemeManager`)

All native appearance logic is encapsulated in `fitlink::ThemeManager` (`qt/src/theme/ThemeManager.h`, `qt/src/theme/ThemeManager.cpp`).

### Startup Lifecycle

In `qt/src/main.cpp`, `ThemeManager` is created **after** `QGuiApplication` is constructed and **before** `QQmlApplicationEngine` loads any QML:

1. `ThemeManager` detects the host desktop environment (`detectDesktopEnvironment()`) and loads saved settings from `QSettings`.
2. `themeManager.applyStyle()` resolves and applies the Qt Quick Controls style via `QQuickStyle::setStyle()` and sets the fallback style to `Basic` via `QQuickStyle::setFallbackStyle("Basic")` so partial styles (such as Cutie) fall back cleanly for unstyled controls.
3. The instance is exposed to QML as the `themeManager` root context property.

### Desktop Environment Detection

`ThemeManager::detectDesktopEnvironment()` returns one of:

- Platform-specific: `"android"`, `"windows"`, `"macos"`
- Linux (`XDG_CURRENT_DESKTOP`, `XDG_SESSION_DESKTOP`, `DESKTOP_SESSION` tokens):
  - `"cutie"` — Cutie Shell (Droidian)
  - `"kde"` — KDE / Plasma
  - `"gtk"` — GNOME, Ubuntu, Unity, Budgie, Cinnamon, Pantheon, MATE, XFCE, LXDE, LXQt, Phosh
  - `"other"` — Any unrecognized environment

### Qt Quick Controls Style Resolution

Style selection runs once at startup in `ThemeManager::resolveStyle()`:

- **Android:** Always returns `"Material"` (skips desktop detection, overrides, and filesystem lookups).
- **Desktop / Linux:** Evaluated in strict priority order:
  1. **Force Material toggle** (`forceMaterial == true`) → `"Material"`.
  2. **Explicit Settings override** (`styleOverride != "auto"` and style is installed) → `styleOverride`.
  3. **Environment variable** (`QT_QUICK_CONTROLS_STYLE` if non-empty) → value from env.
  4. **Desktop environment auto-detection:**
     - `cutie` → `"Cutie"` if installed, otherwise `"Material"`
     - `kde` → `"org.kde.desktop"` (Breeze) if installed, else `"Fusion"` if installed, else `"Material"`
     - `gtk` / `other` → `"Material"`

Style availability (`styleAvailable()`) checks `QLibraryInfo::QmlImportsPath`, `QML_IMPORT_PATH`, `QML2_IMPORT_PATH`, and static Qt resource paths (`:/qt-project.org/imports`) for both built-in (`QtQuick/Controls/<name>/qmldir`) and standalone/dotted third-party styles (`<name>/qmldir`, such as `Cutie` or `org/kde/desktop`). `Material` and `Basic` are always considered available.

Because Qt Quick Controls styles cannot be hot-swapped after QML loads, `restartRequired` becomes `true` whenever `resolveStyle() != activeStyle`, prompting the user in Settings to restart FitLink.

### System Theme & Accent Tracking

- **Default:** `useSystemPalette` defaults to `true` on `cutie`, `kde`, and `gtk` desktops, and `false` elsewhere (when no saved preference exists).
- **Dark Mode Resolution (`effectiveDarkMode()`):** When `useSystemPalette` is enabled, checks `QGuiApplication::styleHints()->colorScheme()` (`Qt::ColorScheme::Dark` / `Light`), falling back to `QPalette::Window` lightness `< 0.5`.
- **Accent Color Resolution (`resolveSystemAccentColor()`):** Reads `QPalette::Accent` on Qt ≥ 6.6 (falling back to `QPalette::Highlight` on Qt 6.5 or when `Accent` is invalid/desaturated). Accepts colors with saturation `≥ 20` and lightness between `35` and `220`; otherwise falls back to Cobalt Blue (`#2563EB`).
- **System Surface, Border & Text Roles:** When `useSystemPalette` is enabled, `canvasColor`, `surfaceColor`, `surfaceSubtleColor`, `textPrimaryColor`, `textSecondaryColor`, and `textMutedColor` read directly from `QGuiApplication::palette()` (`Window`, `Base`, `AlternateBase`, `WindowText`, and `PlaceholderText`), while `surfaceMutedColor`, `borderColor`, and `borderStrongColor` use `Midlight`/`Mid`/`Dark` with contrast-aware fallbacks so borders and hover fills remain legible on dark desktop themes. When `useSystemPalette` is off, FitLink uses its accent-tinted surface and border ramp.
- **Live Reactivity:** `ThemeManager` installs an event filter on `qGuiApp` for `QEvent::ApplicationPaletteChange` and connects to `QStyleHints::colorSchemeChanged`, emitting `themeChanged()` automatically whenever OS appearance changes while `useSystemPalette` is active.

### QML Context API (`themeManager`)

| Property / Method | Type | Signal | Description |
| :--- | :--- | :--- | :--- |
| `useSystemPalette` | `bool` (R/W) | `themeChanged` | Follow OS light/dark scheme and accent palette |
| `darkMode` | `bool` (R/W) | `themeChanged` | Manual dark mode preference (disables `useSystemPalette` when set) |
| `effectiveDarkMode` | `bool` (R) | `themeChanged` | Active resolved dark mode (system or manual) |
| `colorPaletteId` | `QString` (R/W) | `themeChanged` | `"cobalt"`, `"teal"`, `"sage"`, or `"indigo"` (disables `useSystemPalette` when set) |
| `toggleDarkMode()` | `Q_INVOKABLE` | `themeChanged` | Flips `effectiveDarkMode` and disables `useSystemPalette` |
| `accentColor`, `accentPressedColor`, `accentTonalColor`, `accentBorderColor` | `QColor` (R) | `themeChanged` | Active accent ramp |
| `canvasColor`, `surfaceColor`, `surfaceSubtleColor`, `surfaceMutedColor` | `QColor` (R) | `themeChanged` | Active surface ramp (system `QPalette` or accent-tinted) |
| `borderColor`, `borderStrongColor` | `QColor` (R) | `themeChanged` | Active border ramp (system `QPalette` with contrast guard or accent-tinted) |
| `textPrimaryColor`, `textSecondaryColor`, `textMutedColor` | `QColor` (R) | `themeChanged` | Foreground typography ramp |
| `desktopEnvironment` | `QString` (R) | `CONSTANT` | Detected DE identifier |
| `activeStyle` | `QString` (R) | `CONSTANT` | Qt Quick Controls style active for this session |
| `styleOverride` | `QString` (R/W) | `styleSettingsChanged` | `"auto"` or one of `availableStyles` |
| `forceMaterial` | `bool` (R/W) | `styleSettingsChanged` | Always force `"Material"` style |
| `availableStyles` | `QStringList` (R) | `CONSTANT` | Installed styles available in Settings |
| `restartRequired` | `bool` (R) | `styleSettingsChanged` | `true` when saved style settings differ from `activeStyle` |

### QML Usage & Persistence

- `qt/qml/Main.qml` sets `ApplicationWindow.color` to `themeManager.canvasColor` and binds standard Qt 6 `ApplicationWindow.palette.*` roles (`window`, `windowText`, `base`, `alternateBase`, `text`, `button`, `buttonText`, `highlight`, `highlightedText`, `placeholderText`) to `themeManager` so native controls across **all** Qt Quick Controls styles stay synchronized live without hard-importing `QtQuick.Controls.Material`. When the `Material` style is selected at startup, `ThemeManager::applyStyle()` also seeds `QT_QUICK_CONTROLS_MATERIAL_THEME`, `QT_QUICK_CONTROLS_MATERIAL_ACCENT`, and `QT_QUICK_CONTROLS_MATERIAL_PRIMARY` if unset in the environment.
- Settings are persisted via `QSettings` under the `appearance/` group:
  - `appearance/useSystemPalette`
  - `appearance/darkTheme`
  - `appearance/colorPaletteId`
  - `appearance/styleOverride`
  - `appearance/forceMaterial`

### Diagnostics & `journalctl` Logging

`ThemeManager` logs detected desktop, selected Qt Quick Controls style, and active theme/accent at startup using `qDebug()`:

```bash
sudo journalctl -g "\[FitLink\]" -f
```

---

## 3. Web App Theming (React + Tailwind CSS)

Web theming is driven by CSS custom properties in `src/index.css` and synchronized by React state in `src/App.tsx` and `src/components/SettingsDialog.tsx`.

### CSS Tokens & Dark Mode

- `src/App.tsx` sets `document.documentElement.setAttribute('data-theme', effectiveDarkTheme ? 'dark' : 'light')` and writes four dynamic accent variables onto `:root`:
  - `--fl-accent`
  - `--fl-accent-hover`
  - `--fl-accent-tonal`
  - `--fl-accent-border`
- `src/index.css` computes all surface and border variables (`--fl-canvas`, `--fl-surface`, `--fl-surface-subtle`, `--fl-surface-muted`, `--fl-border`, `--fl-border-strong`) directly from `--fl-accent` using `color-mix(in srgb, ...)` for both light (`:root`) and dark (`html[data-theme="dark"]`) themes.
- Shared Tailwind utility classes (`.bg-white`, `.bg-[#F5F7FA]`, `.bg-[#F8FAFC]`, `.bg-[#2563EB]`, `.border-[#E2E8F0]`, dark text/input rules, etc.) are bound to `--fl-*` variables so all views automatically inherit accent tinting and dark mode. Toggle switch thumbs are explicitly preserved as pure white via `[role="switch"] > span.bg-white`.

### System Scheme & Accent Probing

- **Light/Dark tracking:** Subscribes to `window.matchMedia('(prefers-color-scheme: dark)')` change events.
- **System Accent probing:** When `useSystemPalette` is enabled, creates a temporary probe element with `color: AccentColor` and reads `getComputedStyle(probe).color`. If the browser returns a valid non-black RGB value, it uses that as `--fl-accent` and derives `--fl-accent-tonal` and `--fl-accent-border` with `color-mix()`; otherwise it falls back to Cobalt Blue (`#2563EB`).

### Persistence

Appearance state (`useSystemPalette`, `darkTheme`, `accentPalette`) is stored alongside other web preferences in `localStorage` under `fitlink.state.v1`.

---

## 4. User Controls & Interaction Rules

Users can adjust theming from two places on both Web and Qt 6:

1. **Top App Bar Theme Button:** Toggles immediately between light and dark mode (`toggleDarkMode()`).
2. **Settings Dialog → Appearance Tab** (`SettingsDialog.qml` / `SettingsDialog.tsx`):
   - **Follow System Theme & Accent:** Tracks OS dark/light mode and accent color dynamically.
   - **Color Palette (2×2 Grid):** Selects `Cobalt Blue`, `Deep Teal`, `Pine Sage`, or `Slate Indigo`.
   - **Dark Theme Switch:** Explicitly overrides light/dark mode.
   - **Interface Style *(Qt 6 only)*:** Displays detected desktop and active style, lets users pick a specific Qt Quick Controls style override or enable **Force Material Theme**, and shows a restart notice when a style change is pending.

**Override Rule:** Selecting a custom palette or toggling Dark Theme manually turns off `useSystemPalette` so the explicit user choice takes effect immediately without fighting the system palette.

---

## 5. Extending the Theme System

### Adding a New Custom Palette

Update both platforms to keep parity:

1. **Qt 6 (`qt/src/theme/ThemeManager.cpp`):**
   - Accept the new palette ID in `load()` and `setColorPaletteId()`.
   - Add color entries in `accentColor()`, `accentPressedColor()`, `accentTonalColor()`, and `accentBorderColor()`.
2. **Qt 6 Settings UI (`qt/qml/components/SettingsDialog.qml`):**
   - Add `{ id, label, swatch }` to `paletteOptions`.
3. **Web (`src/components/SettingsDialog.tsx`):**
   - Add the ID to `AccentPaletteId` and add the full palette object to `ACCENT_PALETTES`.

### Adding a New Semantic Surface or Text Token

1. **Qt 6:** Add a `Q_PROPERTY` (`NOTIFY themeChanged`) and getter to `qt/src/theme/ThemeManager.h` and `ThemeManager.cpp`, using `mixColor()` if the token should carry the subtle accent tint.
2. **Web:** Add a matching `--fl-*` custom property to both `:root` and `html[data-theme="dark"]` in `src/index.css`. 
