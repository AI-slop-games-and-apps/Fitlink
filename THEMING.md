# FitLink Theming Architecture

FitLink shares a lean, unified semantic theming engine across its **native Qt 6 / QML application** (Debian, Droidian, Android) and its **React / Tailwind CSS v4 web application**.

---

## 1. Two Independent User Settings

Appearance is controlled by two orthogonal preferences — changing one never resets or overrides the other:

1. **Theme Mode (`themeMode`):** `"system"` *(default)* | `"light"` | `"dark"`
2. **Accent Color (`accentId`):** `"system"` | `"cobalt"` | `"teal"` | `"sage"` | `"indigo"`

### Built-in Base Accents

Every derived token (`accentPressed`/`hover`, `accentTonal`, `accentBorder`, and accent-tinted surfaces/borders) is computed automatically from a single base accent hex:

| ID | Label | Base Hex |
| :--- | :--- | :--- |
| `cobalt` | Cobalt Blue | `#2563EB` |
| `teal` | Deep Teal | `#0F766E` |
| `sage` | Pine Sage | `#15803D` |
| `indigo` | Slate Indigo | `#4F46E5` |

When `accentId` is `"system"`, FitLink resolves the OS / Material You / browser `AccentColor` (falling back to `#2563EB` when unavailable) and feeds it into the exact same token formula.

### Semantic Color Tokens

| Token (Qt / Web Tailwind) | Light Formula | Dark Formula |
| :--- | :--- | :--- |
| `accentColor` / `accent` | Base accent | Base accent |
| `accentPressedColor` / `accent-hover` | 14–16% darker than accent | 14–16% darker than accent |
| `accentTonalColor` / `accent-tonal` | 90% `#FFFFFF` + 10% accent | 78% `#121722` + 22% accent |
| `accentBorderColor` / `accent-border` | 70% `#FFFFFF` + 30% accent | 55% `#121722` + 45% accent |
| `canvasColor` / `canvas` | 96% `#F6F7F9` + 4% accent | 96% `#0B0F17` + 4% accent |
| `surfaceColor` / `surface` | 97.5% `#FFFFFF` + 2.5% accent | 95.5% `#121722` + 4.5% accent |
| `surfaceSubtleColor` / `surface-subtle` | 95.5% `#F8F9FA` + 4.5% accent | 94% `#181F2C` + 6% accent |
| `surfaceMutedColor` / `surface-muted` | 94% `#F1F3F5` + 6% accent | 92.5% `#202938` + 7.5% accent |
| `borderColor` / `border` | 92% `#E4E7EC` + 8% accent | 90% `#252E3F` + 10% accent |
| `borderStrongColor` / `border-strong` | 92% `#CFD5DE` + 8% accent | 90% `#344055` + 10% accent |
| `textPrimaryColor` / `ink` | `#0F172A` | `#F1F5F9` |
| `textSecondaryColor` / `ink-muted` | `#475569` | `#CBD5E1` |
| `textMutedColor` / `ink-subtle` | `#64748B` | `#94A3B8` |

---

## 2. Native Qt 6 / QML (`fitlink::ThemeManager`)

Implemented in `qt/src/theme/ThemeManager.h` and `qt/src/theme/ThemeManager.cpp` and exposed as the `themeManager` QML root context property:

- **Precomputed Opaque Tokens:** `ThemeManager::rebuildPalette()` computes all 13 `QColor` tokens once into `ThemeManager::PaletteTokens` and emits `themeChanged()` only when values actually change. Every `Q_PROPERTY` getter is an O(1) inline struct field read, and pre-mixed opaque tonal/border colors keep QML `Rectangle` items in Qt Quick's opaque GPU scene-graph batch.
- **Qt Quick Controls Style:** `ThemeManager::applyStyle()` selects `Material` by default (with `Basic` fallback), while honoring `QT_QUICK_CONTROLS_STYLE` if explicitly set in the user's desktop environment.
- **Live OS Tracking:** Listens to `QStyleHints::colorSchemeChanged`, `QEvent::ApplicationPaletteChange`, and `Qt::ApplicationActive` to refresh system dark mode, Material You / `QPalette::Accent` colors, Android status/navigation bar contrast, and edge-to-edge safe-area insets.
- **Persistence:** Saved in `QSettings` under `appearance/themeMode` and `appearance/accentId` (with automatic migration from legacy `appearance/useSystemPalette`, `appearance/darkTheme`, and `appearance/colorPaletteId` keys).

---

## 3. Web App (React + Tailwind CSS v4)

Implemented in `src/index.css`, `src/App.tsx`, and `src/components/SettingsDialog.tsx`:

- **Pure CSS Token Engine (`src/index.css`):** Maps `--fl-*` custom properties into Tailwind v4 `@theme inline` semantic utilities (`bg-canvas`, `bg-surface`, `bg-surface-subtle`, `bg-surface-muted`, `border-border`, `border-border-strong`, `text-ink`, `text-ink-muted`, `text-ink-subtle`, `bg-accent`, `hover:bg-accent-hover`, `text-accent`, `bg-accent-tonal`, `border-accent-border`) using native `color-mix(in srgb, ...)` without `!important` selector overrides.
- **HTML Attributes:** `src/App.tsx` sets `data-theme="light|dark"` and `data-accent="system|cobalt|teal|sage|indigo"` on `<html>`. Built-in accents are 1-line `[data-accent="<id>"]` rules in CSS; `"system"` probes CSS `AccentColor` once and caches the result.
- **Persistence:** Stored in `localStorage` (`fitlink.state.v1`) as `themeMode` and `accentId` (with automatic migration from legacy keys).

---

## 4. Extending Accents

To add a new built-in accent:

1. **Qt 6 (`qt/src/theme/ThemeManager.cpp` & `qt/qml/components/SettingsDialog.qml`):** Add `{ "<id>", "#HEX" }` to `kBuiltinAccents` and add `{ id, label, swatch }` to `accentOptions`.
2. **Web (`src/index.css` & `src/components/SettingsDialog.tsx`):** Add `html[data-accent="<id>"] { --fl-accent: #HEX; }`, extend `AccentId`, and add `{ id, label, swatch }` to `BUILTIN_ACCENTS`.
