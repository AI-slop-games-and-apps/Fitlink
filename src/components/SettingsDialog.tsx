import { useEffect, useState } from 'react';
import { ChevronLeft, ChevronRight, X } from 'lucide-react';

export type ThemeMode = 'system' | 'light' | 'dark';
export type AccentId = 'system' | 'cobalt' | 'teal' | 'sage' | 'indigo';

export interface BuiltinAccentOption {
  id: Exclude<AccentId, 'system'>;
  label: string;
  swatch: string;
}

export const BUILTIN_ACCENTS: BuiltinAccentOption[] = [
  { id: 'cobalt', label: 'Cobalt Blue', swatch: '#2563EB' },
  { id: 'teal', label: 'Deep Teal', swatch: '#0F766E' },
  { id: 'sage', label: 'Pine Sage', swatch: '#15803D' },
  { id: 'indigo', label: 'Slate Indigo', swatch: '#4F46E5' },
];

const THEME_MODES: Array<{ id: ThemeMode; label: string }> = [
  { id: 'system', label: 'System' },
  { id: 'light', label: 'Light' },
  { id: 'dark', label: 'Dark' },
];

type SettingsTab = 'appearance' | 'about';
type AboutDetailPage = null | 'protocol' | 'about' | 'license';

interface SettingsDialogProps {
  open: boolean;
  themeMode: ThemeMode;
  accentId: AccentId;
  onClose: () => void;
  onChangeThemeMode: (mode: ThemeMode) => void;
  onChangeAccentId: (id: AccentId) => void;
}

export function SettingsDialog({
  open,
  themeMode,
  accentId,
  onClose,
  onChangeThemeMode,
  onChangeAccentId,
}: SettingsDialogProps) {
  const [activeTab, setActiveTab] = useState<SettingsTab>('appearance');
  const [aboutDetail, setAboutDetail] = useState<AboutDetailPage>(null);
  const [mounted, setMounted] = useState(open);
  const [shown, setShown] = useState(false);

  useEffect(() => {
    if (open) {
      setMounted(true);
      let raf2 = 0;
      const raf1 = requestAnimationFrame(() => {
        raf2 = requestAnimationFrame(() => setShown(true));
      });
      return () => {
        cancelAnimationFrame(raf1);
        cancelAnimationFrame(raf2);
      };
    }
    setShown(false);
    const timer = window.setTimeout(() => {
      setMounted(false);
      setAboutDetail(null);
    }, 230);
    return () => window.clearTimeout(timer);
  }, [open]);

  if (!mounted) return null;

  return (
    <div
      className={`fixed inset-0 z-50 flex items-end justify-center bg-black/45 backdrop-blur-[2px] transition-opacity duration-200 sm:items-center sm:p-4 ${
        shown ? 'opacity-100' : 'opacity-0 pointer-events-none'
      }`}
      role="dialog"
      aria-modal="true"
      aria-labelledby="fitlink-settings-title"
      onClick={(e) => {
        if (e.target === e.currentTarget) onClose();
      }}
    >
      <div
        className={`flex max-h-[88vh] w-full max-w-md flex-col overflow-hidden rounded-t-3xl border border-border bg-surface shadow-2xl transition-all sm:rounded-3xl ${
          shown
            ? 'translate-y-0 opacity-100 duration-300 ease-out'
            : 'translate-y-full opacity-0 duration-200 ease-in sm:translate-y-12'
        }`}
      >
        {/* Mobile grab handle */}
        <div className="flex justify-center pt-2.5 sm:hidden">
          <div className="h-1 w-10 rounded-full bg-border-strong" />
        </div>

        {/* Header */}
        <div className="flex items-start justify-between gap-4 px-6 pt-4 pb-3">
          <div className="min-w-0">
            <h2
              id="fitlink-settings-title"
              className="text-xl font-bold tracking-tight text-ink"
            >
              FitLink Settings
            </h2>
            <p className="mt-0.5 text-xs text-ink-subtle">
              Customize appearance, protocol overview, and license
            </p>
          </div>
          <button
            type="button"
            onClick={onClose}
            aria-label="Close settings"
            className="flex h-8 w-8 shrink-0 items-center justify-center rounded-full text-ink-subtle transition-colors hover:bg-surface-muted hover:text-ink"
          >
            <X className="h-5 w-5" />
          </button>
        </div>

        {/* 2-Tab Segmented Switcher: Appearance | About */}
        <div className="px-6 pb-4">
          <div
            role="tablist"
            aria-label="Settings sections"
            className="grid grid-cols-2 gap-1 rounded-full border border-border-strong bg-surface-subtle p-1"
          >
            {(
              [
                { id: 'appearance', label: 'Appearance' },
                { id: 'about', label: 'About' },
              ] as const
            ).map((tab) => {
              const selected = activeTab === tab.id;
              return (
                <button
                  key={tab.id}
                  type="button"
                  role="tab"
                  aria-selected={selected}
                  onClick={() => {
                    setActiveTab(tab.id);
                    setAboutDetail(null);
                  }}
                  className={`h-9 rounded-full border text-sm font-semibold transition-colors ${
                    selected
                      ? 'border-accent-border bg-accent-tonal text-accent'
                      : 'border-transparent text-ink-muted hover:bg-surface-muted hover:text-ink'
                  }`}
                >
                  {tab.label}
                </button>
              );
            })}
          </div>
        </div>

        {/* Scrollable Content */}
        <div className="flex-1 overflow-y-auto px-6 pb-6">
          {activeTab === 'appearance' ? (
            <div className="space-y-5">
              {/* 1. Independent Theme Mode (System / Light / Dark) */}
              <div>
                <div className="mb-2 text-sm font-semibold text-ink">Theme</div>
                <div
                  role="radiogroup"
                  aria-label="Theme mode"
                  className="grid grid-cols-3 gap-1 rounded-2xl border border-border bg-surface-subtle p-1"
                >
                  {THEME_MODES.map((m) => {
                    const selected = themeMode === m.id;
                    return (
                      <button
                        key={m.id}
                        type="button"
                        role="radio"
                        aria-checked={selected}
                        onClick={() => onChangeThemeMode(m.id)}
                        className={`h-9 rounded-xl border text-sm font-semibold transition-colors ${
                          selected
                            ? 'border-accent-border bg-accent-tonal text-accent'
                            : 'border-transparent text-ink-muted hover:bg-surface-muted hover:text-ink'
                        }`}
                      >
                        {m.label}
                      </button>
                    );
                  })}
                </div>
              </div>

              {/* 2. Independent Accent Color (System + 4 Built-in Palettes) */}
              <div>
                <div className="mb-2.5 text-sm font-semibold text-ink">Accent Color</div>
                <div className="space-y-2.5">
                  <button
                    type="button"
                    onClick={() => onChangeAccentId('system')}
                    className={`flex w-full items-center gap-2.5 rounded-2xl border px-3.5 py-3 text-left text-sm font-medium transition-colors ${
                      accentId === 'system'
                        ? 'border-accent-border bg-accent-tonal text-ink'
                        : 'border-border bg-surface-subtle text-ink-muted hover:bg-surface-muted hover:text-ink'
                    }`}
                  >
                    <span className="h-4 w-4 shrink-0 rounded-full border border-border-strong bg-accent" />
                    <span className="truncate">System Accent (Browser / OS)</span>
                  </button>

                  <div className="grid grid-cols-2 gap-2.5">
                    {BUILTIN_ACCENTS.map((palette) => {
                      const isSelected = accentId === palette.id;
                      return (
                        <button
                          key={palette.id}
                          type="button"
                          onClick={() => onChangeAccentId(palette.id)}
                          className={`flex items-center gap-2.5 rounded-2xl border px-3.5 py-3 text-left text-sm font-medium transition-colors ${
                            isSelected
                              ? 'border-accent-border bg-accent-tonal text-ink'
                              : 'border-border bg-surface-subtle text-ink-muted hover:bg-surface-muted hover:text-ink'
                          }`}
                        >
                          <span
                            className="h-4 w-4 shrink-0 rounded-full"
                            style={{ backgroundColor: palette.swatch }}
                          />
                          <span className="truncate">{palette.label}</span>
                        </button>
                      );
                    })}
                  </div>
                </div>
              </div>
            </div>
          ) : aboutDetail === null ? (
            /* About Tab: Grouped Interactive Rows */
            <div className="overflow-hidden rounded-2xl border border-border bg-surface-subtle divide-y divide-border">
              <button
                type="button"
                onClick={() => setAboutDetail('protocol')}
                className="flex w-full items-center justify-between gap-4 px-4 py-4 text-left transition-colors hover:bg-surface-muted"
              >
                <div className="min-w-0">
                  <div className="text-sm font-semibold text-ink">
                    Protocol Information
                  </div>
                  <p className="mt-0.5 text-xs leading-relaxed text-ink-subtle">
                    BLE GATT 0xFEEA framing, V1/V2 command packets, and standard health services.
                  </p>
                </div>
                <ChevronRight className="h-4 w-4 shrink-0 text-ink-subtle" />
              </button>

              <button
                type="button"
                onClick={() => setAboutDetail('about')}
                className="flex w-full items-center justify-between gap-4 px-4 py-4 text-left transition-colors hover:bg-surface-muted"
              >
                <div className="min-w-0">
                  <div className="text-sm font-semibold text-ink">About FitLink</div>
                  <p className="mt-0.5 text-xs leading-relaxed text-ink-subtle">
                    Cross-platform BLE smartwatch companion for Web, Debian/Droidian, and Android.
                  </p>
                </div>
                <ChevronRight className="h-4 w-4 shrink-0 text-ink-subtle" />
              </button>

              <button
                type="button"
                onClick={() => setAboutDetail('license')}
                className="flex w-full items-center justify-between gap-4 px-4 py-4 text-left transition-colors hover:bg-surface-muted"
              >
                <div className="min-w-0">
                  <div className="text-sm font-semibold text-ink">License</div>
                  <p className="mt-0.5 text-xs leading-relaxed text-ink-subtle">
                    GNU General Public License v3.0 (GPLv3)
                  </p>
                </div>
                <ChevronRight className="h-4 w-4 shrink-0 text-ink-subtle" />
              </button>
            </div>
          ) : (
            /* About Tab Detail Sub-View */
            <div className="space-y-3 rounded-2xl border border-border bg-surface-subtle p-4">
              <button
                type="button"
                onClick={() => setAboutDetail(null)}
                className="inline-flex items-center gap-1 text-xs font-semibold text-accent hover:underline"
              >
                <ChevronLeft className="h-4 w-4" />
                <span>Back to About</span>
              </button>

              {aboutDetail === 'protocol' && (
                <div className="space-y-2.5 text-xs leading-relaxed text-ink-muted">
                  <h3 className="text-sm font-bold text-ink">
                    BLE 0xFEEA Protocol Overview
                  </h3>
                  <p>
                    FitLink communicates over Bluetooth Low Energy using GATT service{' '}
                    <span className="font-mono font-semibold text-ink">0xFEEA</span>:
                    characteristic <span className="font-mono text-ink">0xFEE1</span>{' '}
                    (activity telemetry), <span className="font-mono text-ink">0xFEE2</span>{' '}
                    (command TX), and <span className="font-mono text-ink">0xFEE3</span>{' '}
                    (response &amp; vitals RX).
                  </p>
                  <p>
                    Command frames use the{' '}
                    <span className="font-mono text-ink">0xFE 0xEA</span> header with V1 (
                    <span className="font-mono text-ink">0x10</span>) or V2 (
                    <span className="font-mono text-ink">0x20</span>) length framing,
                    auto-chunked to the negotiated ATT MTU (default 20 bytes) with paced writes.
                  </p>
                  <p>
                    Standard BLE GATT services are also used when exposed: Device Information (
                    <span className="font-mono text-ink">0x180A</span>), Battery (
                    <span className="font-mono text-ink">0x180F</span>), Immediate Alert (
                    <span className="font-mono text-ink">0x1802</span>), Heart Rate (
                    <span className="font-mono text-ink">0x180D</span>), Pulse Oximeter (
                    <span className="font-mono text-ink">0x1822</span>), and Alert
                    Notification (<span className="font-mono text-ink">0x1811</span>).
                  </p>
                </div>
              )}

              {aboutDetail === 'about' && (
                <div className="space-y-2.5 text-xs leading-relaxed text-ink-muted">
                  <h3 className="text-sm font-bold text-ink">FitLink v1.0.0</h3>
                  <p>
                    FitLink is an independent, local-first smartwatch companion for BLE{' '}
                    <span className="font-mono text-ink">0xFEEA</span> wearables. It syncs
                    time, forwards notifications, monitors daily steps and distance, and triggers
                    on-demand vitals readings.
                  </p>
                  <p>
                    Built with Web Bluetooth for browsers and native Qt 6 / QML (C++17) for
                    Debian/Droidian Linux (BlueZ) and Android (BluetoothGatt). All data stays
                    locally on your device with zero cloud accounts or telemetry.
                  </p>
                </div>
              )}

              {aboutDetail === 'license' && (
                <div className="space-y-2.5 text-xs leading-relaxed text-ink-muted">
                  <h3 className="text-sm font-bold text-ink">
                    GNU General Public License v3.0 (GPLv3)
                  </h3>
                  <p>
                    FitLink is free software: you can redistribute it and/or modify it under the
                    terms of the GNU General Public License as published by the Free Software
                    Foundation, either version 3 of the License, or (at your option) any later
                    version.
                  </p>
                  <p>
                    This program is distributed in the hope that it will be useful, but WITHOUT ANY
                    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
                    PARTICULAR PURPOSE. See the GNU General Public License for more details.
                  </p>
                </div>
              )}
            </div>
          )}
        </div>
      </div>
    </div>
  );
}
