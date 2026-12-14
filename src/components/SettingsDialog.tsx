import { useEffect, useState } from 'react';
import { ChevronLeft, ChevronRight, X } from 'lucide-react';

export type AccentPaletteId = 'cobalt' | 'teal' | 'sage' | 'indigo';

export interface AccentPaletteOption {
  id: AccentPaletteId;
  label: string;
  accent: string;
  hover: string;
  tonalLight: string;
  tonalDark: string;
  borderLight: string;
  borderDark: string;
}

export const ACCENT_PALETTES: AccentPaletteOption[] = [
  {
    id: 'cobalt',
    label: 'Cobalt Blue',
    accent: '#2563EB',
    hover: '#1D4ED8',
    tonalLight: '#EFF6FF',
    tonalDark: 'rgba(37, 99, 235, 0.22)',
    borderLight: '#BFDBFE',
    borderDark: 'rgba(96, 165, 250, 0.45)',
  },
  {
    id: 'teal',
    label: 'Deep Teal',
    accent: '#0F766E',
    hover: '#115E59',
    tonalLight: '#CCFBF1',
    tonalDark: 'rgba(20, 184, 166, 0.22)',
    borderLight: '#99F6E4',
    borderDark: 'rgba(45, 212, 191, 0.45)',
  },
  {
    id: 'sage',
    label: 'Pine Sage',
    accent: '#15803D',
    hover: '#166534',
    tonalLight: '#DCFCE7',
    tonalDark: 'rgba(34, 197, 94, 0.22)',
    borderLight: '#BBF7D0',
    borderDark: 'rgba(74, 222, 128, 0.45)',
  },
  {
    id: 'indigo',
    label: 'Slate Indigo',
    accent: '#4F46E5',
    hover: '#4338CA',
    tonalLight: '#EEF2FF',
    tonalDark: 'rgba(99, 102, 241, 0.22)',
    borderLight: '#C7D2FE',
    borderDark: 'rgba(129, 140, 248, 0.45)',
  },
];

type SettingsTab = 'appearance' | 'about';
type AboutDetailPage = null | 'protocol' | 'about' | 'license';

interface SettingsDialogProps {
  open: boolean;
  useSystemPalette: boolean;
  darkTheme: boolean;
  effectiveDarkTheme: boolean;
  accentPalette: AccentPaletteId;
  onClose: () => void;
  onToggleSystemPalette: (enabled: boolean) => void;
  onSelectAccentPalette: (id: AccentPaletteId) => void;
  onToggleDarkTheme: (enabled: boolean) => void;
}

export function SettingsDialog({
  open,
  useSystemPalette,
  darkTheme,
  effectiveDarkTheme,
  accentPalette,
  onClose,
  onToggleSystemPalette,
  onSelectAccentPalette,
  onToggleDarkTheme,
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

  const handleClose = () => {
    onClose();
  };

  return (
    <div
      className={`fixed inset-0 z-50 flex items-end justify-center bg-black/45 backdrop-blur-[2px] transition-opacity duration-200 sm:items-center sm:p-4 ${
        shown ? 'opacity-100' : 'opacity-0 pointer-events-none'
      }`}
      role="dialog"
      aria-modal="true"
      aria-labelledby="fitlink-settings-title"
      onClick={(e) => {
        if (e.target === e.currentTarget) handleClose();
      }}
    >
      <div
        className={`flex max-h-[88vh] w-full max-w-md flex-col overflow-hidden rounded-t-3xl border border-[#E2E8F0] bg-white shadow-2xl transition-all sm:rounded-3xl ${
          shown
            ? 'translate-y-0 opacity-100 duration-300 ease-out'
            : 'translate-y-full opacity-0 duration-200 ease-in sm:translate-y-12'
        }`}
      >
        {/* Mobile grab handle */}
        <div className="flex justify-center pt-2.5 sm:hidden">
          <div className="h-1 w-10 rounded-full bg-[#CBD5E1]" />
        </div>

        {/* Header */}
        <div className="flex items-start justify-between gap-4 px-6 pt-4 pb-3">
          <div className="min-w-0">
            <h2
              id="fitlink-settings-title"
              className="text-xl font-bold tracking-tight text-[#0F172A]"
            >
              FitLink Settings
            </h2>
            <p className="mt-0.5 text-xs text-[#64748B]">
              Customize appearance, protocol overview, and license
            </p>
          </div>
          <button
            type="button"
            onClick={handleClose}
            aria-label="Close settings"
            className="flex h-8 w-8 shrink-0 items-center justify-center rounded-full text-[#64748B] transition-colors hover:bg-[#F1F5F9] hover:text-[#0F172A]"
          >
            <X className="h-5 w-5" />
          </button>
        </div>

        {/* 2-Tab Segmented Switcher: Appearance | About */}
        <div className="px-6 pb-4">
          <div
            role="tablist"
            aria-label="Settings sections"
            className="grid grid-cols-2 rounded-full border border-[#CBD5E1] bg-[#F8FAFC] p-1"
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
                  className={`h-9 rounded-full text-sm font-semibold transition-colors ${
                    selected
                      ? 'bg-[#EFF6FF] text-[#2563EB]'
                      : 'text-[#475569] hover:text-[#0F172A]'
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
              {/* System Palette Toggle Card */}
              <div className="flex items-center justify-between gap-4 rounded-2xl bg-[#F8FAFC] p-4 border border-[#E2E8F0]">
                <div className="min-w-0">
                  <div className="text-sm font-semibold text-[#0F172A]">
                    Follow System Theme &amp; Accent
                  </div>
                  <p className="mt-0.5 text-xs leading-relaxed text-[#64748B]">
                    Uses OS light/dark mode &amp; accent palette (xdg-desktop-portal on Linux,
                    Material You on Android, system scheme on Web)
                  </p>
                </div>
                <button
                  type="button"
                  role="switch"
                  aria-checked={useSystemPalette}
                  aria-label="Follow System Theme and Accent"
                  onClick={() => onToggleSystemPalette(!useSystemPalette)}
                  className={`relative inline-flex h-6 w-11 shrink-0 items-center rounded-full transition-colors ${
                    useSystemPalette ? 'bg-[#2563EB]' : 'bg-[#CBD5E1]'
                  }`}
                >
                  <span
                    className={`inline-block h-4 w-4 transform rounded-full bg-white shadow transition-transform ${
                      useSystemPalette ? 'translate-x-6' : 'translate-x-1'
                    }`}
                  />
                </button>
              </div>

              {/* Custom Color Palettes */}
              <div>
                <div className="mb-2.5 text-sm font-semibold text-[#0F172A]">
                  Color Palette
                </div>
                <div className="grid grid-cols-2 gap-2.5">
                  {ACCENT_PALETTES.map((palette) => {
                    const isSelected = !useSystemPalette && accentPalette === palette.id;
                    return (
                      <button
                        key={palette.id}
                        type="button"
                        onClick={() => onSelectAccentPalette(palette.id)}
                        className={`flex items-center gap-2.5 rounded-2xl border px-3.5 py-3 text-left text-sm font-medium transition-colors ${
                          isSelected
                            ? 'border-[#BFDBFE] bg-[#EFF6FF] text-[#0F172A]'
                            : 'border-[#E2E8F0] bg-[#F8FAFC] text-[#475569] hover:text-[#0F172A]'
                        }`}
                      >
                        <span
                          className="h-4 w-4 shrink-0 rounded-full"
                          style={{ backgroundColor: palette.accent }}
                        />
                        <span className="truncate">{palette.label}</span>
                      </button>
                    );
                  })}
                </div>
              </div>

              {/* Dedicated Dark Theme Switch Card */}
              <div className="flex items-center justify-between gap-4 rounded-2xl bg-[#F8FAFC] p-4 border border-[#E2E8F0]">
                <div className="min-w-0">
                  <div className="text-sm font-semibold text-[#0F172A]">Dark Theme</div>
                  <p className="mt-0.5 text-xs text-[#64748B]">
                    {useSystemPalette
                      ? `Following system (${effectiveDarkTheme ? 'Dark' : 'Light'}) — toggle to override`
                      : 'Switch between light and dark surface appearance'}
                  </p>
                </div>
                <button
                  type="button"
                  role="switch"
                  aria-checked={useSystemPalette ? effectiveDarkTheme : darkTheme}
                  aria-label="Dark Theme"
                  onClick={() => onToggleDarkTheme(!(useSystemPalette ? effectiveDarkTheme : darkTheme))}
                  className={`relative inline-flex h-6 w-11 shrink-0 items-center rounded-full transition-colors ${
                    (useSystemPalette ? effectiveDarkTheme : darkTheme)
                      ? 'bg-[#2563EB]'
                      : 'bg-[#CBD5E1]'
                  }`}
                >
                  <span
                    className={`inline-block h-4 w-4 transform rounded-full bg-white shadow transition-transform ${
                      (useSystemPalette ? effectiveDarkTheme : darkTheme)
                        ? 'translate-x-6'
                        : 'translate-x-1'
                    }`}
                  />
                </button>
              </div>
            </div>
          ) : aboutDetail === null ? (
            /* About Tab: Grouped Interactive Rows (Protocol Information, About FitLink, License) */
            <div className="overflow-hidden rounded-2xl border border-[#E2E8F0] bg-[#F8FAFC] divide-y divide-[#E2E8F0]">
              <button
                type="button"
                onClick={() => setAboutDetail('protocol')}
                className="flex w-full items-center justify-between gap-4 px-4 py-4 text-left transition-colors hover:bg-[#F1F5F9]"
              >
                <div className="min-w-0">
                  <div className="text-sm font-semibold text-[#0F172A]">
                    Protocol Information
                  </div>
                  <p className="mt-0.5 text-xs leading-relaxed text-[#64748B]">
                    BLE GATT 0xFEEA framing, V1/V2 command packets, and standard health services.
                  </p>
                </div>
                <ChevronRight className="h-4 w-4 shrink-0 text-[#64748B]" />
              </button>

              <button
                type="button"
                onClick={() => setAboutDetail('about')}
                className="flex w-full items-center justify-between gap-4 px-4 py-4 text-left transition-colors hover:bg-[#F1F5F9]"
              >
                <div className="min-w-0">
                  <div className="text-sm font-semibold text-[#0F172A]">About FitLink</div>
                  <p className="mt-0.5 text-xs leading-relaxed text-[#64748B]">
                    Cross-platform BLE smartwatch companion for Web, Debian/Droidian, and Android.
                  </p>
                </div>
                <ChevronRight className="h-4 w-4 shrink-0 text-[#64748B]" />
              </button>

              <button
                type="button"
                onClick={() => setAboutDetail('license')}
                className="flex w-full items-center justify-between gap-4 px-4 py-4 text-left transition-colors hover:bg-[#F1F5F9]"
              >
                <div className="min-w-0">
                  <div className="text-sm font-semibold text-[#0F172A]">License</div>
                  <p className="mt-0.5 text-xs leading-relaxed text-[#64748B]">
                    GNU General Public License v3.0 (GPLv3)
                  </p>
                </div>
                <ChevronRight className="h-4 w-4 shrink-0 text-[#64748B]" />
              </button>
            </div>
          ) : (
            /* About Tab Detail Sub-View */
            <div className="space-y-3 rounded-2xl border border-[#E2E8F0] bg-[#F8FAFC] p-4">
              <button
                type="button"
                onClick={() => setAboutDetail(null)}
                className="inline-flex items-center gap-1 text-xs font-semibold text-[#2563EB] hover:underline"
              >
                <ChevronLeft className="h-4 w-4" />
                <span>Back to About</span>
              </button>

              {aboutDetail === 'protocol' && (
                <div className="space-y-2.5 text-xs leading-relaxed text-[#475569]">
                  <h3 className="text-sm font-bold text-[#0F172A]">
                    BLE 0xFEEA Protocol Overview
                  </h3>
                  <p>
                    FitLink communicates over Bluetooth Low Energy using GATT service{' '}
                    <span className="font-mono font-semibold text-[#0F172A]">0xFEEA</span>:
                    characteristic <span className="font-mono text-[#0F172A]">0xFEE1</span>{' '}
                    (activity telemetry), <span className="font-mono text-[#0F172A]">0xFEE2</span>{' '}
                    (command TX), and <span className="font-mono text-[#0F172A]">0xFEE3</span>{' '}
                    (response &amp; vitals RX).
                  </p>
                  <p>
                    Command frames use the{' '}
                    <span className="font-mono text-[#0F172A]">0xFE 0xEA</span> header with V1 (
                    <span className="font-mono text-[#0F172A]">0x10</span>) or V2 (
                    <span className="font-mono text-[#0F172A]">0x20</span>) length framing,
                    auto-chunked to the negotiated ATT MTU (default 20 bytes) with paced writes.
                  </p>
                  <p>
                    Standard BLE GATT services are also used when exposed: Device Information (
                    <span className="font-mono text-[#0F172A]">0x180A</span>), Battery (
                    <span className="font-mono text-[#0F172A]">0x180F</span>), Immediate Alert (
                    <span className="font-mono text-[#0F172A]">0x1802</span>), Heart Rate (
                    <span className="font-mono text-[#0F172A]">0x180D</span>), Pulse Oximeter (
                    <span className="font-mono text-[#0F172A]">0x1822</span>), and Alert
                    Notification (<span className="font-mono text-[#0F172A]">0x1811</span>).
                  </p>
                </div>
              )}

              {aboutDetail === 'about' && (
                <div className="space-y-2.5 text-xs leading-relaxed text-[#475569]">
                  <h3 className="text-sm font-bold text-[#0F172A]">FitLink v1.0.0</h3>
                  <p>
                    FitLink is an independent, local-first smartwatch companion for BLE{' '}
                    <span className="font-mono text-[#0F172A]">0xFEEA</span> wearables. It syncs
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
                <div className="space-y-2.5 text-xs leading-relaxed text-[#475569]">
                  <h3 className="text-sm font-bold text-[#0F172A]">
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
