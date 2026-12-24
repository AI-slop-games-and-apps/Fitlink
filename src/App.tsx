import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import {
  Activity,
  Bell,
  Clock,
  Cpu,
  LayoutDashboard,
  Moon,
  Settings,
  Sun,
} from 'lucide-react';
import { ActivityView } from './components/ActivityView';
import { ConnectDialog } from './components/ConnectDialog';
import { DeviceProtocolView } from './components/DeviceProtocolView';
import { NotificationsView } from './components/NotificationsView';
import { OverviewView } from './components/OverviewView';
import {
  BUILTIN_ACCENTS,
  SettingsDialog,
  type AccentId,
  type ThemeMode,
} from './components/SettingsDialog';
import { TimeSyncView } from './components/TimeSyncView';
import {
  FEEA_DEVICE_INFO_SUBCMD,
  HISTORY_STEP_STRATEGIES,
  NOTIFICATION_FORMAT_OPTIONS,
  bytesToHex,
  detectProtocolFromManufacturer,
  encodeFindWatch,
  encodeGetDeviceInfo,
  encodeGetHistoryActivity,
  encodeGetTodayActivity,
  encodeMeasureBloodPressure,
  encodeMeasureHeartRate,
  encodeMeasureSpo2,
  encodeNotification,
  encodeStandardNewAlert,
  encodeSyncTime,
  encodeTimeFormat,
  formatProtocolLabel,
  historyStrategyCommandLabel,
  maxNotificationTextBytes,
  resolveProtocolVersion,
  type HistoryStepStrategy,
  type NotificationFormat,
  type ProtocolPreference,
} from './protocol/feeaCodec';
import { WebBleWatchSession } from './protocol/watchController';
import type {
  ActivityState,
  AppMirrorRule,
  DailyActivityRecord,
  NavTab,
  NotificationTemplate,
  PacketLogEntry,
  ScheduledAlert,
  WatchAlertBanner,
  WatchRuntimeState,
  WeeklyActivityDay,
} from './types/fitlink';

const STORAGE_KEY = 'fitlink.state.v1';

const DEFAULT_APP_FILTERS: AppMirrorRule[] = [
  { appId: 'whatsapp', displayName: 'WhatsApp', iconId: 0x06, enabled: true },
  { appId: 'telegram', displayName: 'Telegram', iconId: 0x0c, enabled: true },
  { appId: 'gmail', displayName: 'Gmail / Thunderbird', iconId: 0x0b, enabled: true },
  { appId: 'slack', displayName: 'Slack', iconId: 0x0d, enabled: true },
  { appId: 'calendar', displayName: 'Calendar', iconId: 0x0e, enabled: true },
  { appId: 'sms', displayName: 'SMS / Messages', iconId: 0x01, enabled: true },
];

const DEFAULT_TEMPLATES: NotificationTemplate[] = [
  {
    id: 'tpl-standup',
    iconId: 0x0e,
    title: 'Standup Reminder',
    body: 'Daily sync starts in 5 minutes',
  },
  {
    id: 'tpl-hydrate',
    iconId: 0x0f,
    title: 'Hydration Break',
    body: 'Drink a glass of water and stretch',
  },
];

const DEFAULT_ACTIVITY_STATE: ActivityState = {
  distanceUnit: 'km',
  dailyDistanceGoalMeters: 5000,
  dailyByDate: {},
  latestHeartRate: null,
  heartRateUpdatedAt: null,
  heartRateSamples: [],
  latestSpo2: null,
  spo2UpdatedAt: null,
  spo2Samples: [],
  latestSystolic: null,
  latestDiastolic: null,
  bloodPressureUpdatedAt: null,
  bloodPressureSamples: [],
  lastActivitySyncedAt: null,
};

interface PersistedConfig {
  use24Hour: boolean;
  autoSyncOnConnect: boolean;
  protocolPreference: ProtocolPreference;
  mtuSize: number;
  writeDelayMs: number;
  notificationFormat: NotificationFormat;
  preferWriteNoResponse: boolean;
  osMirroringEnabled: boolean;
  appFilters: AppMirrorRule[];
  templates: NotificationTemplate[];
  scheduledAlerts: ScheduledAlert[];
  activityState: ActivityState;
  themeMode: ThemeMode;
  accentId: AccentId;
  // Legacy keys accepted on load for seamless migration
  useSystemPalette?: boolean;
  darkTheme?: boolean;
  accentPalette?: string;
}

function normalizeThemeMode(raw: unknown, legacySystem?: boolean, legacyDark?: boolean): ThemeMode {
  if (raw === 'system' || raw === 'light' || raw === 'dark') return raw;
  if (typeof legacySystem === 'boolean') {
    return legacySystem ? 'system' : legacyDark ? 'dark' : 'light';
  }
  return 'system';
}

function normalizeAccentId(raw: unknown, legacySystem?: boolean, legacyPalette?: unknown): AccentId {
  if (raw === 'system' || BUILTIN_ACCENTS.some((p) => p.id === raw)) {
    return raw as AccentId;
  }
  if (legacySystem) return 'system';
  if (BUILTIN_ACCENTS.some((p) => p.id === legacyPalette)) {
    return legacyPalette as AccentId;
  }
  return 'cobalt';
}

function loadPersisted(): PersistedConfig {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (raw) {
      const parsed = JSON.parse(raw) as Partial<PersistedConfig>;
      const rawAct = parsed.activityState;
      const validFormat = NOTIFICATION_FORMAT_OPTIONS.some(
        (opt) => opt.id === parsed.notificationFormat
      )
        ? (parsed.notificationFormat as NotificationFormat)
        : 'standard';
      return {
        use24Hour: parsed.use24Hour ?? true,
        autoSyncOnConnect: parsed.autoSyncOnConnect ?? false,
        protocolPreference: parsed.protocolPreference ?? 'auto',
        mtuSize: parsed.mtuSize ?? 20,
        writeDelayMs: parsed.writeDelayMs ?? 50,
        notificationFormat: validFormat,
        preferWriteNoResponse: parsed.preferWriteNoResponse ?? true,
        osMirroringEnabled: parsed.osMirroringEnabled ?? true,
        appFilters: parsed.appFilters?.length ? parsed.appFilters : DEFAULT_APP_FILTERS,
        templates: parsed.templates ?? DEFAULT_TEMPLATES,
        scheduledAlerts: parsed.scheduledAlerts ?? [],
        activityState: rawAct
          ? {
              distanceUnit: rawAct.distanceUnit === 'mi' ? 'mi' : 'km',
              dailyDistanceGoalMeters:
                typeof rawAct.dailyDistanceGoalMeters === 'number' &&
                rawAct.dailyDistanceGoalMeters >= 1000
                  ? rawAct.dailyDistanceGoalMeters
                  : 5000,
              dailyByDate: pruneOldDailyRecords(rawAct.dailyByDate ?? {}),
              latestHeartRate:
                typeof rawAct.latestHeartRate === 'number' ? rawAct.latestHeartRate : null,
              heartRateUpdatedAt: rawAct.heartRateUpdatedAt ?? null,
              heartRateSamples: Array.isArray(rawAct.heartRateSamples)
                ? rawAct.heartRateSamples.slice(-12)
                : [],
              latestSpo2: typeof rawAct.latestSpo2 === 'number' ? rawAct.latestSpo2 : null,
              spo2UpdatedAt: rawAct.spo2UpdatedAt ?? null,
              spo2Samples: Array.isArray(rawAct.spo2Samples)
                ? rawAct.spo2Samples.slice(-12)
                : [],
              latestSystolic:
                typeof rawAct.latestSystolic === 'number' ? rawAct.latestSystolic : null,
              latestDiastolic:
                typeof rawAct.latestDiastolic === 'number' ? rawAct.latestDiastolic : null,
              bloodPressureUpdatedAt: rawAct.bloodPressureUpdatedAt ?? null,
              bloodPressureSamples: Array.isArray(rawAct.bloodPressureSamples)
                ? rawAct.bloodPressureSamples
                    .filter(
                      (s): s is { systolic: number; diastolic: number } =>
                        typeof s === 'object' &&
                        s !== null &&
                        typeof s.systolic === 'number' &&
                        typeof s.diastolic === 'number'
                    )
                    .slice(-12)
                : [],
              lastActivitySyncedAt: rawAct.lastActivitySyncedAt ?? null,
            }
          : DEFAULT_ACTIVITY_STATE,
        themeMode: normalizeThemeMode(parsed.themeMode, parsed.useSystemPalette, parsed.darkTheme),
        accentId: normalizeAccentId(parsed.accentId, parsed.useSystemPalette, parsed.accentPalette),
      };
    }
  } catch {
    // Fall back to defaults
  }
  return {
    use24Hour: true,
    autoSyncOnConnect: false,
    protocolPreference: 'auto',
    mtuSize: 20,
    writeDelayMs: 50,
    notificationFormat: 'standard',
    preferWriteNoResponse: true,
    osMirroringEnabled: true,
    appFilters: DEFAULT_APP_FILTERS,
    templates: DEFAULT_TEMPLATES,
    scheduledAlerts: [],
    activityState: DEFAULT_ACTIVITY_STATE,
    themeMode: 'system',
    accentId: 'cobalt',
  };
}

function getLocalDateKey(date: Date): string {
  const y = date.getFullYear();
  const m = String(date.getMonth() + 1).padStart(2, '0');
  const d = String(date.getDate()).padStart(2, '0');
  return `${y}-${m}-${d}`;
}

function pruneOldDailyRecords(
  records: Record<string, DailyActivityRecord>
): Record<string, DailyActivityRecord> {
  const cutoff = new Date();
  cutoff.setHours(0, 0, 0, 0);
  cutoff.setDate(cutoff.getDate() - 365);
  const cutoffKey = getLocalDateKey(cutoff);
  const cleaned: Record<string, DailyActivityRecord> = {};
  for (const [key, val] of Object.entries(records)) {
    if (/^\d{4}-\d{2}-\d{2}$/.test(key) && key >= cutoffKey && val) {
      cleaned[key] = {
        steps: Math.max(0, Math.round(Number(val.steps) || 0)),
        distanceMeters: Math.max(0, Math.round(Number(val.distanceMeters) || 0)),
      };
    }
  }
  return cleaned;
}

function dateOffsetFromToday(dayOffset: number): Date {
  const d = new Date();
  d.setHours(0, 0, 0, 0);
  d.setDate(d.getDate() - Math.max(0, Math.min(6, dayOffset)));
  return d;
}

function buildDemoActivitySeed(variant: 'v2' | 'v1'): Partial<ActivityState> {
  const dailyByDate: Record<string, DailyActivityRecord> = {};
  const today = new Date();
  today.setHours(0, 0, 0, 0);

  // Realistic multi-month step patterns (0 = rest/unrecorded day to preview empty ring states)
  const v2Pattern = [
    7840, 6420, 8910, 5340, 7210, 9680, 4180,
    8450, 10240, 6180, 7520, 0, 9120, 4950,
    7890, 6730, 8340, 11420, 5620, 7050, 3840,
    9280, 6910, 8150, 0, 7420, 10680, 5890,
    6310, 8760, 7290, 4520, 9840, 7610, 6080,
    8920, 5240, 7380, 10120, 0, 6840, 8290,
    7150, 9450, 5780, 6620, 8510, 4890,
  ];
  const v1Pattern = [
    5420, 6840, 4390, 7920, 5180, 8640, 3450,
    6210, 7580, 4920, 0, 6730, 8290, 5340,
    7120, 4680, 6050, 9140, 3920, 7450, 5810,
    6480, 8120, 0, 5290, 7640, 4410, 6890,
    5760, 7320, 8850, 4120, 6390, 5540, 7810,
    6120, 0, 4890, 7240, 8430, 5610, 6940,
    4720, 7590, 6180, 5320, 8040, 4560,
  ];
  const pattern = variant === 'v2' ? v2Pattern : v1Pattern;

  for (let offset = 0; offset < pattern.length; offset += 1) {
    const steps = pattern[offset];
    if (steps <= 0) continue;
    const d = new Date(today);
    d.setDate(today.getDate() - offset);
    const key = getLocalDateKey(d);
    // ~0.75 m average stride length
    const distanceMeters = Math.round(steps * 0.75);
    dailyByDate[key] = { steps, distanceMeters };
  }

  const nowShort = formatShortTime();
  if (variant === 'v2') {
    return {
      dailyByDate,
      latestHeartRate: 72,
      heartRateUpdatedAt: nowShort,
      heartRateSamples: [66, 70, 74, 68, 79, 84, 76, 71, 69, 72],
      latestSpo2: 98,
      spo2UpdatedAt: nowShort,
      spo2Samples: [97, 98, 99, 98, 97, 98, 99, 98],
      latestSystolic: 118,
      latestDiastolic: 76,
      bloodPressureUpdatedAt: nowShort,
      bloodPressureSamples: [
        { systolic: 116, diastolic: 74 },
        { systolic: 120, diastolic: 78 },
        { systolic: 115, diastolic: 75 },
        { systolic: 119, diastolic: 77 },
        { systolic: 118, diastolic: 76 },
      ],
      lastActivitySyncedAt: nowShort,
    };
  }

  return {
    dailyByDate,
    latestHeartRate: 76,
    heartRateUpdatedAt: nowShort,
    heartRateSamples: [72, 75, 78, 71, 82, 79, 74, 73, 77, 76],
    latestSpo2: 97,
    spo2UpdatedAt: nowShort,
    spo2Samples: [96, 97, 98, 97, 98, 97, 96, 97],
    latestSystolic: 122,
    latestDiastolic: 79,
    bloodPressureUpdatedAt: nowShort,
    bloodPressureSamples: [
      { systolic: 120, diastolic: 78 },
      { systolic: 124, diastolic: 81 },
      { systolic: 119, diastolic: 77 },
      { systolic: 123, diastolic: 80 },
      { systolic: 122, diastolic: 79 },
    ],
    lastActivitySyncedAt: nowShort,
  };
}

const WEEKDAY_SHORT = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun'];
const WEEKDAY_FULL = [
  'Monday',
  'Tuesday',
  'Wednesday',
  'Thursday',
  'Friday',
  'Saturday',
  'Sunday',
];

function buildCurrentWeekDays(
  dailyByDate: Record<string, DailyActivityRecord>
): WeeklyActivityDay[] {
  const today = new Date();
  today.setHours(0, 0, 0, 0);
  const todayKey = getLocalDateKey(today);
  // Monday-based index (0 = Mon ... 6 = Sun)
  const mondayOffset = (today.getDay() + 6) % 7;
  const monday = new Date(today);
  monday.setDate(today.getDate() - mondayOffset);

  return Array.from({ length: 7 }).map((_, idx) => {
    const dayDate = new Date(monday);
    dayDate.setDate(monday.getDate() + idx);
    const key = getLocalDateKey(dayDate);
    const rec = dailyByDate[key];
    return {
      dateKey: key,
      dayShort: WEEKDAY_SHORT[idx],
      dayFull: WEEKDAY_FULL[idx],
      dateLabel: dayDate.toLocaleDateString([], { month: 'short', day: 'numeric' }),
      steps: rec?.steps ?? 0,
      distanceMeters: rec?.distanceMeters ?? 0,
      isToday: key === todayKey,
    };
  });
}

function formatNowTime(): string {
  return new Date().toLocaleTimeString([], {
    hour: '2-digit',
    minute: '2-digit',
    second: '2-digit',
    hour12: false,
  });
}

function formatShortTime(): string {
  return new Date().toLocaleTimeString([], {
    hour: '2-digit',
    minute: '2-digit',
    hour12: false,
  });
}

function computeNextRunMs(mode: 'once' | 'interval', targetHHMM: string, intervalMinutes: number): number {
  const now = new Date();
  if (mode === 'interval') {
    return now.getTime() + Math.max(1, intervalMinutes) * 60_000;
  }
  const [hStr, mStr] = targetHHMM.split(':');
  const target = new Date(now);
  target.setHours(Number(hStr) || 0, Number(mStr) || 0, 0, 0);
  if (target.getTime() <= now.getTime()) {
    target.setDate(target.getDate() + 1);
  }
  return target.getTime();
}

const NAV_ITEMS: Array<{ id: NavTab; label: string; shortLabel: string; icon: typeof LayoutDashboard }> = [
  { id: 'overview', label: 'Overview', shortLabel: 'Overview', icon: LayoutDashboard },
  { id: 'activity', label: 'Activity', shortLabel: 'Activity', icon: Activity },
  { id: 'time', label: 'Time Sync', shortLabel: 'Time', icon: Clock },
  { id: 'notifications', label: 'Notifications', shortLabel: 'Alerts', icon: Bell },
  { id: 'device', label: 'Device & Protocol', shortLabel: 'Device', icon: Cpu },
];

export default function App() {
  const initial = loadPersisted();
  const sessionRef = useRef<WebBleWatchSession | null>(null);
  if (!sessionRef.current) {
    sessionRef.current = new WebBleWatchSession();
  }

  const [activeTab, setActiveTab] = useState<NavTab>('overview');
  const [connectDialogOpen, setConnectDialogOpen] = useState(false);
  const [settingsDialogOpen, setSettingsDialogOpen] = useState(false);
  const [isConnecting, setIsConnecting] = useState(false);
  const [showAllBleDevices, setShowAllBleDevices] = useState(true);

  const [themeMode, setThemeMode] = useState<ThemeMode>(initial.themeMode);
  const [accentId, setAccentId] = useState<AccentId>(initial.accentId);
  const [systemPrefersDark, setSystemPrefersDark] = useState<boolean>(() =>
    typeof window !== 'undefined' && window.matchMedia
      ? window.matchMedia('(prefers-color-scheme: dark)').matches
      : false
  );

  useEffect(() => {
    if (typeof window === 'undefined' || !window.matchMedia) return;
    const mq = window.matchMedia('(prefers-color-scheme: dark)');
    const onChange = (e: MediaQueryListEvent) => setSystemPrefersDark(e.matches);
    mq.addEventListener('change', onChange);
    return () => mq.removeEventListener('change', onChange);
  }, []);

  const effectiveDarkTheme = themeMode === 'system' ? systemPrefersDark : themeMode === 'dark';
  const cachedSysAccentRef = useRef<string | null>(null);

  useEffect(() => {
    const rootEl = document.documentElement;
    rootEl.setAttribute('data-theme', effectiveDarkTheme ? 'dark' : 'light');
    rootEl.setAttribute('data-accent', accentId);

    if (accentId === 'system') {
      if (cachedSysAccentRef.current === null) {
        let probed = BUILTIN_ACCENTS[0].swatch;
        try {
          const probe = document.createElement('div');
          probe.style.color = 'AccentColor';
          document.body.appendChild(probe);
          const computed = getComputedStyle(probe).color;
          document.body.removeChild(probe);
          if (computed && computed.startsWith('rgb') && computed !== 'rgb(0, 0, 0)') {
            probed = computed;
          }
        } catch {
          // Fallback to cobalt
        }
        cachedSysAccentRef.current = probed;
      }
      rootEl.style.setProperty('--fl-accent', cachedSysAccentRef.current);
    } else {
      rootEl.style.removeProperty('--fl-accent');
    }
  }, [accentId, effectiveDarkTheme]);

  const [watch, setWatch] = useState<WatchRuntimeState>({
    isConnected: false,
    isVirtual: false,
    deviceName: '',
    deviceId: '',
    batteryLevel: null,
    deviceInfo: {
      manufacturer: '-',
      model: '-',
      firmware: '-',
      software: '-',
      hardware: '-',
      serial: '-',
    },
    detectedProtocol: 'unknown',
    protocolPreference: initial.protocolPreference,
    mtuSize: initial.mtuSize,
    writeDelayMs: initial.writeDelayMs,
  });

  const [use24Hour, setUse24Hour] = useState(initial.use24Hour);
  const [autoSyncOnConnect, setAutoSyncOnConnect] = useState(initial.autoSyncOnConnect);
  const autoSyncOnConnectRef = useRef(autoSyncOnConnect);
  autoSyncOnConnectRef.current = autoSyncOnConnect;
  const watchConnectedRef = useRef(false);
  const [lastSyncedAt, setLastSyncedAt] = useState<Date | null>(null);

  const [osPlatformMode, setOsPlatformMode] = useState<'linux' | 'android'>('linux');
  const [osMirroringEnabled, setOsMirroringEnabled] = useState(initial.osMirroringEnabled);
  const [notificationFormat, setNotificationFormat] = useState<NotificationFormat>(
    initial.notificationFormat
  );
  const [preferWriteNoResponse, setPreferWriteNoResponse] = useState<boolean>(
    initial.preferWriteNoResponse
  );
  const [hasAlertNotificationService, setHasAlertNotificationService] = useState(false);
  const [isTestingFormats, setIsTestingFormats] = useState(false);
  const [formatTestStatus, setFormatTestStatus] = useState('');
  const cancelFormatTestRef = useRef(false);
  const [androidPermissionGranted, setAndroidPermissionGranted] = useState(false);
  const [appFilters, setAppFilters] = useState<AppMirrorRule[]>(initial.appFilters);

  const [templates, setTemplates] = useState<NotificationTemplate[]>(initial.templates);
  const [scheduledAlerts, setScheduledAlerts] = useState<ScheduledAlert[]>(initial.scheduledAlerts);
  const [packetLog, setPacketLog] = useState<PacketLogEntry[]>([]);
  const [activityState, setActivityState] = useState<ActivityState>(initial.activityState);
  const [isSyncingActivity, setIsSyncingActivity] = useState(false);
  const isSyncingActivityRef = useRef(false);
  const [isMeasuringHeartRate, setIsMeasuringHeartRate] = useState(false);
  const [isContinuousHeartRate, setIsContinuousHeartRate] = useState(false);
  const [continuousHeartRateStep, setContinuousHeartRateStep] = useState(0);
  const [isMeasuringSpo2, setIsMeasuringSpo2] = useState(false);
  const [isMeasuringBloodPressure, setIsMeasuringBloodPressure] = useState(false);
  const hrTimerRef = useRef<number | null>(null);
  const hrLoopTimerRef = useRef<number | null>(null);
  const hrTapTimestampsRef = useRef<number[]>([]);
  const hrMeasuringRef = useRef(false);
  const hrContinuousRef = useRef<{ active: boolean; step: number }>({ active: false, step: 0 });
  const triggerHeartRateReadingRef = useRef<(silentToast?: boolean) => Promise<boolean>>(
    async () => false
  );
  const spo2TimerRef = useRef<number | null>(null);
  const bpTimerRef = useRef<number | null>(null);
  const CONTINUOUS_HR_TOTAL = 4;
  const HR_STARTUP_TIMEOUT_MS = 75_000;
  const HR_STREAM_END_IDLE_MS = 6_000;

  const [isVibrating, setIsVibrating] = useState(false);
  const [activeWatchBanner, setActiveWatchBanner] = useState<WatchAlertBanner | null>(null);
  const [toast, setToast] = useState<{ message: string; isError: boolean } | null>(null);

  const showToast = useCallback((message: string, isError = false) => {
    setToast({ message, isError });
  }, []);

  useEffect(() => {
    if (!toast) return;
    const id = window.setTimeout(() => setToast(null), 3200);
    return () => window.clearTimeout(id);
  }, [toast]);

  // Persist user preferences, templates, app filters, scheduled alerts, and activity state locally (debounced)
  const pendingPersistRef = useRef<PersistedConfig | null>(null);
  const persistTimerRef = useRef<number | null>(null);

  const flushPersistedState = useCallback(() => {
    if (persistTimerRef.current !== null) {
      window.clearTimeout(persistTimerRef.current);
      persistTimerRef.current = null;
    }
    if (!pendingPersistRef.current) return;
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(pendingPersistRef.current));
    } catch {
      // Ignore storage quota errors
    }
    pendingPersistRef.current = null;
  }, []);

  useEffect(() => {
    window.addEventListener('pagehide', flushPersistedState);
    return () => {
      window.removeEventListener('pagehide', flushPersistedState);
      flushPersistedState();
    };
  }, [flushPersistedState]);

  useEffect(() => {
    watchConnectedRef.current = watch.isConnected;
  }, [watch.isConnected]);

  useEffect(() => {
    pendingPersistRef.current = {
      use24Hour,
      autoSyncOnConnect,
      protocolPreference: watch.protocolPreference,
      mtuSize: watch.mtuSize,
      writeDelayMs: watch.writeDelayMs,
      notificationFormat,
      preferWriteNoResponse,
      osMirroringEnabled,
      appFilters,
      templates,
      scheduledAlerts,
      activityState,
      themeMode,
      accentId,
    };
    if (persistTimerRef.current !== null) {
      window.clearTimeout(persistTimerRef.current);
    }
    persistTimerRef.current = window.setTimeout(flushPersistedState, 350);
  }, [
    flushPersistedState,
    use24Hour,
    autoSyncOnConnect,
    watch.protocolPreference,
    watch.mtuSize,
    watch.writeDelayMs,
    notificationFormat,
    preferWriteNoResponse,
    osMirroringEnabled,
    appFilters,
    templates,
    scheduledAlerts,
    activityState,
    themeMode,
    accentId,
  ]);

  const appendLog = useCallback(
    (entry: Omit<PacketLogEntry, 'id' | 'timestamp'>) => {
      setPacketLog((prev) =>
        [
          {
            ...entry,
            id: `${Date.now()}-${Math.random().toString(36).slice(2, 7)}`,
            timestamp: formatNowTime(),
          },
          ...prev,
        ].slice(0, 100)
      );
    },
    []
  );

  // Wire BLE disconnect & incoming notify callbacks
  useEffect(() => {
    const session = sessionRef.current!;
    session.onDisconnected = () => {
      if (hrTimerRef.current !== null) {
        window.clearTimeout(hrTimerRef.current);
        hrTimerRef.current = null;
      }
      if (hrLoopTimerRef.current !== null) {
        window.clearTimeout(hrLoopTimerRef.current);
        hrLoopTimerRef.current = null;
      }
      hrTapTimestampsRef.current = [];
      hrMeasuringRef.current = false;
      hrContinuousRef.current = { active: false, step: 0 };
      setIsContinuousHeartRate(false);
      setContinuousHeartRateStep(0);
      if (spo2TimerRef.current !== null) {
        window.clearTimeout(spo2TimerRef.current);
        spo2TimerRef.current = null;
      }
      if (bpTimerRef.current !== null) {
        window.clearTimeout(bpTimerRef.current);
        bpTimerRef.current = null;
      }
      setIsMeasuringHeartRate(false);
      setIsMeasuringSpo2(false);
      setIsMeasuringBloodPressure(false);
      setHasAlertNotificationService(false);
      watchConnectedRef.current = false;
      setWatch((prev) => ({
        ...prev,
        isConnected: false,
        isVirtual: false,
        deviceName: '',
        deviceId: '',
        batteryLevel: null,
        deviceInfo: {
          manufacturer: '-',
          model: '-',
          firmware: '-',
          software: '-',
          hardware: '-',
          serial: '-',
        },
        detectedProtocol: 'unknown',
      }));
      appendLog({
        direction: 'system',
        actionLabel: 'BLE Disconnected',
        protocolLabel: '-',
        hexPreview: 'Peripheral link closed',
        chunkCount: 0,
        status: 'sent',
      });
      showToast('Watch disconnected', true);
    };
    session.onBatteryChanged = (level) => {
      setWatch((prev) => ({ ...prev, batteryLevel: level }));
    };
    session.onDataReceived = (hex, label) => {
      appendLog({
        direction: 'rx',
        actionLabel: label ?? 'Watch Notify (0xFEE3)',
        protocolLabel: 'FEEA',
        hexPreview: hex,
        chunkCount: 1,
        status: 'ack',
      });
    };
    session.onActivityDataReceived = (dayOffset, steps, distanceMeters) => {
      const targetKey = getLocalDateKey(dateOffsetFromToday(dayOffset));
      const cleanSteps = Math.max(0, steps);
      const cleanDist = Math.max(0, distanceMeters);
      setActivityState((prev) => {
        const existing = prev.dailyByDate[targetKey];
        const prevSteps = existing?.steps ?? 0;
        const prevDist = existing?.distanceMeters ?? 0;
        // Keep existing non-zero totals if an idle or trailing zero packet arrives for the same date.
        if (cleanSteps === 0 && cleanDist === 0 && (prevSteps > 0 || prevDist > 0)) {
          return prev;
        }
        return {
          ...prev,
          dailyByDate: {
            ...prev.dailyByDate,
            [targetKey]: {
              steps: cleanSteps > 0 ? cleanSteps : prevSteps,
              distanceMeters: cleanDist > 0 ? cleanDist : prevDist,
            },
          },
          lastActivitySyncedAt: formatShortTime(),
        };
      });
    };
    session.onHeartRateReceived = (bpm) => {
      // Stream has started arriving — cancel the initial startup-wait timeout
      if (hrTimerRef.current !== null) {
        window.clearTimeout(hrTimerRef.current);
        hrTimerRef.current = null;
      }
      const stamped = formatShortTime();
      setActivityState((prev) => ({
        ...prev,
        latestHeartRate: bpm,
        heartRateUpdatedAt: stamped,
        heartRateSamples: [...prev.heartRateSamples, bpm].slice(-12),
        lastActivitySyncedAt: stamped,
      }));

      if (hrContinuousRef.current.active && hrMeasuringRef.current) {
        // Keep the current reading active while HR packets are streaming and
        // only advance/finish once the stream goes silent for HR_STREAM_END_IDLE_MS.
        if (hrLoopTimerRef.current !== null) {
          window.clearTimeout(hrLoopTimerRef.current);
        }
        hrLoopTimerRef.current = window.setTimeout(() => {
          hrLoopTimerRef.current = null;
          if (!hrContinuousRef.current.active) return;
          if (hrContinuousRef.current.step < CONTINUOUS_HR_TOTAL) {
            const nextStep = hrContinuousRef.current.step + 1;
            hrContinuousRef.current = { active: true, step: nextStep };
            setContinuousHeartRateStep(nextStep);
            void triggerHeartRateReadingRef.current(true);
          } else {
            hrMeasuringRef.current = false;
            setIsMeasuringHeartRate(false);
            hrContinuousRef.current = { active: false, step: 0 };
            setIsContinuousHeartRate(false);
            setContinuousHeartRateStep(0);
            showToast(
              `Continuous heart rate monitoring complete (${CONTINUOUS_HR_TOTAL}/${CONTINUOUS_HR_TOTAL})`
            );
          }
        }, HR_STREAM_END_IDLE_MS);
      } else {
        hrMeasuringRef.current = false;
        setIsMeasuringHeartRate(false);
      }
    };
    session.onSpo2Received = (spo2) => {
      if (spo2TimerRef.current !== null) {
        window.clearTimeout(spo2TimerRef.current);
        spo2TimerRef.current = null;
      }
      setIsMeasuringSpo2(false);
      const stamped = formatShortTime();
      setActivityState((prev) => ({
        ...prev,
        latestSpo2: spo2,
        spo2UpdatedAt: stamped,
        spo2Samples: [...prev.spo2Samples, spo2].slice(-12),
        lastActivitySyncedAt: stamped,
      }));
    };
    session.onBloodPressureReceived = (systolic, diastolic) => {
      if (bpTimerRef.current !== null) {
        window.clearTimeout(bpTimerRef.current);
        bpTimerRef.current = null;
      }
      setIsMeasuringBloodPressure(false);
      const stamped = formatShortTime();
      setActivityState((prev) => ({
        ...prev,
        latestSystolic: systolic,
        latestDiastolic: diastolic,
        bloodPressureUpdatedAt: stamped,
        bloodPressureSamples: [...prev.bloodPressureSamples, { systolic, diastolic }].slice(-12),
        lastActivitySyncedAt: stamped,
      }));
    };
    session.onWatchActionReceived = (actionCode) => {
      if (actionCode === 0x03) {
        showToast('Watch button pressed: Reject / Cut Call (0x67 03)');
      } else {
        const hex = actionCode.toString(16).padStart(2, '0').toUpperCase();
        showToast(`Watch control event received (0x67 ${hex})`);
      }
    };
    session.onDeviceInfoReceived = (patch) => {
      setWatch((prev) => {
        const nextInfo = {
          ...prev.deviceInfo,
          ...(patch.manufacturer ? { manufacturer: patch.manufacturer } : {}),
          ...(patch.firmware ? { firmware: patch.firmware } : {}),
          ...(patch.software ? { software: patch.software } : {}),
          ...(patch.model ? { model: patch.model } : {}),
          ...(patch.hardware ? { hardware: patch.hardware } : {}),
          ...(patch.serial ? { serial: patch.serial } : {}),
        };
        const nextDetected = patch.manufacturer
          ? detectProtocolFromManufacturer(patch.manufacturer)
          : prev.detectedProtocol;
        return {
          ...prev,
          deviceInfo: nextInfo,
          detectedProtocol: nextDetected !== 'unknown' ? nextDetected : prev.detectedProtocol,
        };
      });
    };
    session.onProtocolDetected = (ver) => {
      setWatch((prev) =>
        prev.detectedProtocol === 'unknown' ? { ...prev, detectedProtocol: ver } : prev
      );
    };
  }, [appendLog, showToast]);

  const transmitPacket = useCallback(
    async (
      actionLabel: string,
      packet: Uint8Array,
      protoOverride?: 'v1' | 'v2',
      preferWnr = false
    ): Promise<boolean> => {
      const session = sessionRef.current!;
      const resolved =
        protoOverride ??
        resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
      const protoLabel = formatProtocolLabel(resolved);
      try {
        const res = await session.writePacket(packet, watch.mtuSize, watch.writeDelayMs, preferWnr);
        appendLog({
          direction: 'tx',
          actionLabel,
          protocolLabel: protoLabel,
          hexPreview: bytesToHex(packet),
          chunkCount: res.chunks,
          status: 'sent',
        });
        if (res.ackHex) {
          appendLog({
            direction: 'rx',
            actionLabel: `${actionLabel} ACK`,
            protocolLabel: protoLabel,
            hexPreview: res.ackHex,
            chunkCount: 1,
            status: 'ack',
          });
        }
        return true;
      } catch (err) {
        const msg = err instanceof Error ? err.message : 'Failed to write BLE packet';
        appendLog({
          direction: 'tx',
          actionLabel: `${actionLabel} Failed`,
          protocolLabel: protoLabel,
          hexPreview: msg,
          chunkCount: 0,
          status: 'error',
        });
        showToast(msg, true);
        return false;
      }
    },
    [appendLog, showToast, watch.detectedProtocol, watch.mtuSize, watch.protocolPreference, watch.writeDelayMs]
  );

  const handleSyncTime = useCallback(
    async (
      customDate?: Date,
      customOffsetMin?: number,
      protoOverride?: 'v1' | 'v2'
    ) => {
      const targetDate = customDate ?? new Date();
      const offsetMin = customOffsetMin ?? -targetDate.getTimezoneOffset();
      const resolved =
        protoOverride ??
        resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
      const timePacket = encodeSyncTime(resolved, targetDate, offsetMin);
      const ok = await transmitPacket(
        customDate ? 'Sync Custom Time (0x31)' : 'Sync Time (0x31)',
        timePacket,
        resolved
      );
      if (ok) {
        const fmtPacket = encodeTimeFormat(resolved, use24Hour);
        await transmitPacket(
          use24Hour ? 'Set 24h Format (0x27)' : 'Set 12h Format (0x27)',
          fmtPacket,
          resolved
        );
        setLastSyncedAt(targetDate);
        showToast(customDate ? 'Custom time pushed to watch' : 'Time synchronized with watch');
      }
    },
    [showToast, transmitPacket, use24Hour, watch.detectedProtocol, watch.protocolPreference]
  );

  const handleSyncTimeRef = useRef(handleSyncTime);
  handleSyncTimeRef.current = handleSyncTime;

  const handleRefreshActivity = useCallback(
    async (protoOverride?: 'v1' | 'v2', silent = false) => {
      if (!watch.isConnected) {
        if (!silent) {
          showToast('Connect a watch before syncing steps and distance', true);
        }
        return;
      }
      if (isSyncingActivityRef.current) {
        return;
      }
      isSyncingActivityRef.current = true;
      setIsSyncingActivity(true);
      try {
        const session = sessionRef.current!;
        const resolved =
          protoOverride ??
          resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
        // 1. Read 0xFEE1 directly if the watch exposes a readable activity characteristic
        const readOk = await session.readActivity();
        // 2. Arm today-reply waiter before sending 0x81 so fast replies are never missed
        const waitToday = session.waitForTodayActivity(1200);
        const cmdOk = await transmitPacket(
          'Get Steps & Distance (0x81)',
          encodeGetTodayActivity(resolved),
          resolved
        );
        if (!cmdOk) {
          session.clearTodayActivityWait(false);
        }

        // 3. Automatically probe & sync previous days (yesterday through 6 days ago)
        let pastDaysSynced = 0;
        if (cmdOk) {
          await waitToday;
          await new Promise((resolve) => setTimeout(resolve, 140));
          let latchedStrategy: HistoryStepStrategy | null = session.historyStepStrategy;

          const queryPastDay = async (
            dayOffset: number,
            strategy: HistoryStepStrategy
          ): Promise<boolean> => {
            const packet = encodeGetHistoryActivity(resolved, dayOffset, strategy);
            const expectedCmd = packet[4] ?? 0;
            const waitReply = session.armHistoryProbe(dayOffset, expectedCmd, 1800);
            const sent = await transmitPacket(
              historyStrategyCommandLabel(dayOffset, strategy),
              packet,
              resolved
            );
            if (!sent) {
              session.clearHistoryProbe(false);
              return false;
            }
            return waitReply;
          };

          if (!latchedStrategy) {
            for (const candidate of HISTORY_STEP_STRATEGIES) {
              const matched = await queryPastDay(1, candidate);
              if (matched) {
                latchedStrategy = candidate;
                session.setHistoryStepStrategy(candidate);
                pastDaysSynced += 1;
                appendLog({
                  direction: 'system',
                  actionLabel: 'History Strategy Matched',
                  protocolLabel: formatProtocolLabel(resolved),
                  hexPreview: historyStrategyCommandLabel(1, candidate),
                  chunkCount: 0,
                  status: 'ack',
                });
                break;
              }
            }
          } else {
            const matched = await queryPastDay(1, latchedStrategy);
            if (matched) {
              pastDaysSynced += 1;
            }
          }

          if (latchedStrategy) {
            for (let dayOffset = 2; dayOffset <= 6; dayOffset += 1) {
              await new Promise((resolve) => setTimeout(resolve, 120));
              const matched = await queryPastDay(dayOffset, latchedStrategy);
              if (matched) {
                pastDaysSynced += 1;
              }
            }
          }

          if (pastDaysSynced === 0) {
            if (session.historyStepStrategy !== null) {
              session.setHistoryStepStrategy(null);
            }
            appendLog({
              direction: 'system',
              actionLabel: 'No Past-Day Steps Reply',
              protocolLabel: formatProtocolLabel(resolved),
              hexPreview: 'Probed 0x81 01, 0x82..0x87, 0x82 01, 0x09 01',
              chunkCount: 0,
              status: 'sent',
            });
          }
        }

        if (readOk || cmdOk) {
          setActivityState((prev) => ({
            ...prev,
            lastActivitySyncedAt: formatShortTime(),
          }));
          if (!silent) {
            showToast(
              pastDaysSynced > 0
                ? `Synced today + ${pastDaysSynced} previous ${pastDaysSynced === 1 ? 'day' : 'days'} from watch`
                : "Synced today's steps · No past-day reply received (check Device packet log)"
            );
          }
        } else if (!silent) {
          showToast('Unable to request steps and distance from watch', true);
        }
      } finally {
        isSyncingActivityRef.current = false;
        setIsSyncingActivity(false);
      }
    },
    [appendLog, showToast, transmitPacket, watch.detectedProtocol, watch.isConnected, watch.protocolPreference]
  );

  const stopContinuousHeartRate = useCallback(
    (notify = true) => {
      if (hrTimerRef.current !== null) {
        window.clearTimeout(hrTimerRef.current);
        hrTimerRef.current = null;
      }
      if (hrLoopTimerRef.current !== null) {
        window.clearTimeout(hrLoopTimerRef.current);
        hrLoopTimerRef.current = null;
      }
      hrTapTimestampsRef.current = [];
      const wasActive = hrContinuousRef.current.active;
      hrMeasuringRef.current = false;
      setIsMeasuringHeartRate(false);
      hrContinuousRef.current = { active: false, step: 0 };
      setIsContinuousHeartRate(false);
      setContinuousHeartRateStep(0);
      if (wasActive && notify) {
        showToast('Continuous heart rate monitoring stopped');
      }
    },
    [showToast]
  );

  const triggerSingleHeartRateReading = useCallback(
    async (silentToast = false): Promise<boolean> => {
      if (!watch.isConnected) {
        stopContinuousHeartRate(false);
        return false;
      }
      const resolved = resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
      hrMeasuringRef.current = true;
      setIsMeasuringHeartRate(true);
      if (hrTimerRef.current !== null) {
        window.clearTimeout(hrTimerRef.current);
      }
      if (hrLoopTimerRef.current !== null) {
        window.clearTimeout(hrLoopTimerRef.current);
        hrLoopTimerRef.current = null;
      }
      hrTimerRef.current = window.setTimeout(() => {
        hrMeasuringRef.current = false;
        setIsMeasuringHeartRate(false);
        hrTimerRef.current = null;
        if (hrContinuousRef.current.active) {
          stopContinuousHeartRate(false);
          showToast('Heart rate reading timed out — continuous monitoring stopped', true);
        }
      }, HR_STARTUP_TIMEOUT_MS);
      const ok = await transmitPacket(
        'Measure Heart Rate (0x6D)',
        encodeMeasureHeartRate(resolved),
        resolved
      );
      if (ok) {
        if (!silentToast) {
          showToast('Heart rate reading started on watch');
        }
        return true;
      }
      if (hrTimerRef.current !== null) {
        window.clearTimeout(hrTimerRef.current);
        hrTimerRef.current = null;
      }
      hrMeasuringRef.current = false;
      setIsMeasuringHeartRate(false);
      stopContinuousHeartRate(false);
      return false;
    },
    [
      showToast,
      stopContinuousHeartRate,
      transmitPacket,
      watch.detectedProtocol,
      watch.isConnected,
      watch.protocolPreference,
    ]
  );

  triggerHeartRateReadingRef.current = triggerSingleHeartRateReading;

  const handleMeasureHeartRate = useCallback(async () => {
    if (!watch.isConnected) {
      showToast('Connect a watch before measuring heart rate', true);
      return;
    }

    const now = Date.now();
    const recentTaps = hrTapTimestampsRef.current.filter((t) => now - t <= 2500);
    recentTaps.push(now);
    hrTapTimestampsRef.current = recentTaps;

    // 3 or 4 rapid taps activate the 4-reading continuous monitoring loop
    if (recentTaps.length >= 3 && !hrContinuousRef.current.active) {
      hrTapTimestampsRef.current = [];
      hrContinuousRef.current = { active: true, step: 1 };
      setIsContinuousHeartRate(true);
      setContinuousHeartRateStep(1);
      showToast(`Continuous monitoring active (${CONTINUOUS_HR_TOTAL} readings)`);
      if (!hrMeasuringRef.current) {
        await triggerSingleHeartRateReading(true);
      }
      return;
    }

    // Ignore additional rapid taps (e.g., 4th tap) while already measuring or looping
    if (hrContinuousRef.current.active || hrMeasuringRef.current) {
      return;
    }

    await triggerSingleHeartRateReading(false);
  }, [showToast, triggerSingleHeartRateReading, watch.isConnected]);

  const handleMeasureSpo2 = useCallback(async () => {
    if (!watch.isConnected) {
      showToast('Connect a watch before measuring SpO2', true);
      return;
    }
    const resolved = resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
    setIsMeasuringSpo2(true);
    if (spo2TimerRef.current !== null) {
      window.clearTimeout(spo2TimerRef.current);
    }
    spo2TimerRef.current = window.setTimeout(() => {
      setIsMeasuringSpo2(false);
      spo2TimerRef.current = null;
    }, 30_000);
    const ok = await transmitPacket('Measure SpO2 (0x6B)', encodeMeasureSpo2(resolved), resolved);
    if (ok) {
      showToast('SpO2 reading started on watch');
    } else {
      if (spo2TimerRef.current !== null) {
        window.clearTimeout(spo2TimerRef.current);
        spo2TimerRef.current = null;
      }
      setIsMeasuringSpo2(false);
    }
  }, [showToast, transmitPacket, watch.detectedProtocol, watch.isConnected, watch.protocolPreference]);

  const handleMeasureBloodPressure = useCallback(async () => {
    if (!watch.isConnected) {
      showToast('Connect a watch before measuring blood pressure', true);
      return;
    }
    const resolved = resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
    setIsMeasuringBloodPressure(true);
    if (bpTimerRef.current !== null) {
      window.clearTimeout(bpTimerRef.current);
    }
    bpTimerRef.current = window.setTimeout(() => {
      setIsMeasuringBloodPressure(false);
      bpTimerRef.current = null;
    }, 35_000);
    const ok = await transmitPacket(
      'Measure Blood Pressure (0x69)',
      encodeMeasureBloodPressure(resolved),
      resolved
    );
    if (ok) {
      showToast('Blood pressure reading started on watch');
    } else {
      if (bpTimerRef.current !== null) {
        window.clearTimeout(bpTimerRef.current);
        bpTimerRef.current = null;
      }
      setIsMeasuringBloodPressure(false);
    }
  }, [showToast, transmitPacket, watch.detectedProtocol, watch.isConnected, watch.protocolPreference]);

  const finalizeConnection = useCallback(
    async (result: Awaited<ReturnType<WebBleWatchSession['connectVirtual']>>) => {
      const resolved = resolveProtocolVersion(result.detectedProtocol, watch.protocolPreference);
      setHasAlertNotificationService(sessionRef.current!.hasAlertNotificationService);
      watchConnectedRef.current = true;
      setWatch((prev) => ({
        ...prev,
        isConnected: true,
        isVirtual: result.isVirtual,
        deviceName: result.deviceName,
        deviceId: result.deviceId,
        batteryLevel: result.batteryLevel,
        deviceInfo: result.deviceInfo,
        detectedProtocol: result.detectedProtocol,
      }));
      appendLog({
        direction: 'system',
        actionLabel: result.isVirtual ? 'Simulated Watch Paired' : 'BLE Connected',
        protocolLabel: formatProtocolLabel(resolved),
        hexPreview: `${result.deviceName} (${result.deviceId})`,
        chunkCount: 0,
        status: 'ack',
      });
      if (result.discoveredServicesSummary) {
        appendLog({
          direction: 'system',
          actionLabel: 'GATT Services',
          protocolLabel: formatProtocolLabel(resolved),
          hexPreview: result.discoveredServicesSummary,
          chunkCount: 0,
          status: 'ack',
        });
      }
      if (result.feeaCharacteristicsSummary) {
        appendLog({
          direction: 'system',
          actionLabel: '0xFEEA Characteristics',
          protocolLabel: formatProtocolLabel(resolved),
          hexPreview: result.feeaCharacteristicsSummary,
          chunkCount: 0,
          status: 'ack',
        });
      }
      setConnectDialogOpen(false);
      showToast(`Connected to ${result.deviceName}`);

      // Query verified 0xFEEA 0x5A Device Info (5A 00 manufacturer/protocol, 5A 01 firmware),
      // then auto-sync host time if Auto-Sync on Connect is enabled.
      void (async () => {
        await transmitPacket(
          'Get Device Info · Manufacturer (0x5A 00)',
          encodeGetDeviceInfo(resolved, FEEA_DEVICE_INFO_SUBCMD.MANUFACTURER),
          resolved,
          true
        );
        await new Promise((r) => setTimeout(r, 80));
        await transmitPacket(
          'Get Device Info · Firmware (0x5A 01)',
          encodeGetDeviceInfo(resolved, FEEA_DEVICE_INFO_SUBCMD.FIRMWARE),
          resolved,
          true
        );
        if (autoSyncOnConnectRef.current && watchConnectedRef.current) {
          await new Promise((r) => setTimeout(r, 180));
          if (autoSyncOnConnectRef.current && watchConnectedRef.current) {
            await handleSyncTimeRef.current();
          }
        }
      })();
    },
    [appendLog, showToast, transmitPacket, watch.protocolPreference]
  );

  const handleRefreshDeviceInfo = useCallback(async () => {
    if (!watch.isConnected) {
      showToast('Connect a watch before refreshing device info', true);
      return;
    }
    const resolved = resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
    const session = sessionRef.current!;
    if (!watch.isVirtual) {
      const gattInfo = await session.readDeviceInfoGatt();
      const batt = await session.readBattery();
      setWatch((prev) => {
        const merged = {
          manufacturer: gattInfo.manufacturer !== '-' ? gattInfo.manufacturer : prev.deviceInfo.manufacturer,
          model: gattInfo.model !== '-' ? gattInfo.model : prev.deviceInfo.model,
          firmware: gattInfo.firmware !== '-' ? gattInfo.firmware : prev.deviceInfo.firmware,
          software: gattInfo.software !== '-' ? gattInfo.software : prev.deviceInfo.software,
          hardware: gattInfo.hardware !== '-' ? gattInfo.hardware : prev.deviceInfo.hardware,
          serial: gattInfo.serial !== '-' ? gattInfo.serial : prev.deviceInfo.serial,
        };
        const detected = detectProtocolFromManufacturer(merged.manufacturer);
        return {
          ...prev,
          batteryLevel: batt !== null ? batt : prev.batteryLevel,
          deviceInfo: merged,
          detectedProtocol: detected !== 'unknown' ? detected : prev.detectedProtocol,
        };
      });
    }
    await transmitPacket(
      'Get Device Info · Manufacturer (0x5A 00)',
      encodeGetDeviceInfo(resolved, FEEA_DEVICE_INFO_SUBCMD.MANUFACTURER),
      resolved,
      true
    );
    await new Promise((r) => setTimeout(r, 80));
    await transmitPacket(
      'Get Device Info · Firmware (0x5A 01)',
      encodeGetDeviceInfo(resolved, FEEA_DEVICE_INFO_SUBCMD.FIRMWARE),
      resolved,
      true
    );
    showToast('Device information refreshed');
  }, [showToast, transmitPacket, watch.detectedProtocol, watch.isConnected, watch.isVirtual, watch.protocolPreference]);

  const handlePairWebBluetooth = async () => {
    setIsConnecting(true);
    try {
      const result = await sessionRef.current!.connectWebBluetooth(showAllBleDevices);
      await finalizeConnection(result);
    } catch (err) {
      const msg = err instanceof Error ? err.message : 'Bluetooth pairing cancelled';
      if (!msg.toLowerCase().includes('cancelled')) {
        showToast(msg, true);
      }
    } finally {
      setIsConnecting(false);
    }
  };

  const handlePairVirtual = async (variant: 'v2' | 'v1') => {
    setIsConnecting(true);
    try {
      const result = await sessionRef.current!.connectVirtual(variant);
      const demoSeed = buildDemoActivitySeed(variant);
      setActivityState((prev) => ({
        ...prev,
        ...demoSeed,
        dailyByDate: {
          ...prev.dailyByDate,
          ...(demoSeed.dailyByDate ?? {}),
        },
      }));
      await finalizeConnection(result);
    } finally {
      setIsConnecting(false);
    }
  };

  const handleDisconnect = () => {
    sessionRef.current!.disconnect();
    if (hrTimerRef.current !== null) {
      window.clearTimeout(hrTimerRef.current);
      hrTimerRef.current = null;
    }
    if (hrLoopTimerRef.current !== null) {
      window.clearTimeout(hrLoopTimerRef.current);
      hrLoopTimerRef.current = null;
    }
    hrTapTimestampsRef.current = [];
    hrMeasuringRef.current = false;
    hrContinuousRef.current = { active: false, step: 0 };
    setIsContinuousHeartRate(false);
    setContinuousHeartRateStep(0);
    if (spo2TimerRef.current !== null) {
      window.clearTimeout(spo2TimerRef.current);
      spo2TimerRef.current = null;
    }
    if (bpTimerRef.current !== null) {
      window.clearTimeout(bpTimerRef.current);
      bpTimerRef.current = null;
    }
    setIsMeasuringHeartRate(false);
    setIsMeasuringSpo2(false);
    setIsMeasuringBloodPressure(false);
    setHasAlertNotificationService(false);
    watchConnectedRef.current = false;
    setWatch((prev) => ({
      ...prev,
      isConnected: false,
      isVirtual: false,
      deviceName: '',
      deviceId: '',
      batteryLevel: null,
      deviceInfo: {
        manufacturer: '-',
        model: '-',
        firmware: '-',
        software: '-',
        hardware: '-',
        serial: '-',
      },
      detectedProtocol: 'unknown',
    }));
    appendLog({
      direction: 'system',
      actionLabel: 'Disconnected',
      protocolLabel: '-',
      hexPreview: watch.deviceId || 'Closed by user',
      chunkCount: 0,
      status: 'sent',
    });
    showToast('Watch disconnected');
  };

  const handleFindWatch = async () => {
    const resolved = resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
    const pkt = encodeFindWatch(resolved);
    const ok = await transmitPacket('Find Watch (0x61)', pkt, resolved);
    if (ok) {
      await sessionRef.current!.triggerImmediateAlert();
      setIsVibrating(true);
      showToast('Find Watch alert sent');
      window.setTimeout(() => setIsVibrating(false), 2600);
    }
  };

  const handleRefreshBattery = async () => {
    try {
      const level = await sessionRef.current!.readBattery();
      if (level !== null) {
        setWatch((prev) => ({ ...prev, batteryLevel: level }));
        showToast(`Battery refreshed: ${level}%`);
      } else {
        showToast('Battery characteristic 0x2A19 not exposed by watch', true);
      }
    } catch {
      showToast('Unable to read battery level', true);
    }
  };

  const handleSendNotification = useCallback(
    async (
      iconId: number,
      title: string,
      body: string,
      sourceLabel = 'Push Notification (0x41)',
      formatOverride?: NotificationFormat
    ) => {
      if (!watch.isConnected) {
        showToast('Connect a watch before pushing notifications', true);
        return;
      }
      const resolved = resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
      const maxBytes = maxNotificationTextBytes(resolved, watch.deviceInfo.firmware);
      const activeFormat = formatOverride ?? notificationFormat;
      const pkt = encodeNotification(resolved, iconId, title, body, maxBytes, activeFormat);
      const ok = await transmitPacket(sourceLabel, pkt, resolved, preferWriteNoResponse);
      // Skip standard BLE ANS 0x2A46 during 0xFEEA formula test iterations so ANS doesn't mask which 0x41/0x64 formula worked
      if (formatOverride === undefined && sessionRef.current!.hasAlertNotificationService) {
        const ansPkt = encodeStandardNewAlert(iconId, title, body);
        const ansSent = await sessionRef.current!.sendStandardNewAlert(ansPkt);
        if (ansSent) {
          appendLog({
            direction: 'tx',
            actionLabel: 'BLE New Alert (0x2A46)',
            protocolLabel: 'ANS 0x1811',
            hexPreview: bytesToHex(ansPkt),
            chunkCount: 1,
            status: 'sent',
          });
        }
      }
      if (ok) {
        setActiveWatchBanner({
          iconId,
          title: title.trim() || 'Notification',
          body: body.trim(),
          receivedAt: formatNowTime(),
        });
        if (!formatOverride) {
          showToast('Notification pushed to watch');
        }
      }
    },
    [
      appendLog,
      notificationFormat,
      preferWriteNoResponse,
      showToast,
      transmitPacket,
      watch.detectedProtocol,
      watch.deviceInfo.firmware,
      watch.isConnected,
      watch.protocolPreference,
    ]
  );

  const handleStopFormatTest = useCallback(() => {
    cancelFormatTestRef.current = true;
    setIsTestingFormats(false);
    setFormatTestStatus('');
  }, []);

  const handleTestAllNotificationFormats = useCallback(
    async (iconId: number, title: string, body: string) => {
      if (!watch.isConnected) {
        showToast('Connect a watch before testing notification formulas', true);
        return;
      }
      cancelFormatTestRef.current = false;
      setIsTestingFormats(true);
      try {
        for (let i = 0; i < NOTIFICATION_FORMAT_OPTIONS.length; i += 1) {
          if (cancelFormatTestRef.current) break;
          const opt = NOTIFICATION_FORMAT_OPTIONS[i];
          setFormatTestStatus(
            `Testing ${i + 1}/${NOTIFICATION_FORMAT_OPTIONS.length}: ${opt.label} (${opt.description})`
          );
          await handleSendNotification(
            iconId,
            `${title} #${i + 1}`,
            body,
            `Formula #${i + 1} (0x41)`,
            opt.id
          );
          if (i < NOTIFICATION_FORMAT_OPTIONS.length - 1 && !cancelFormatTestRef.current) {
            await new Promise((resolve) => setTimeout(resolve, 1500));
          }
        }
        if (!cancelFormatTestRef.current) {
          showToast(
            `Finished testing all ${NOTIFICATION_FORMAT_OPTIONS.length} formulas — select the # shown on your watch`
          );
        }
      } finally {
        setIsTestingFormats(false);
        setFormatTestStatus('');
      }
    },
    [handleSendNotification, showToast, watch.isConnected]
  );

  const handleToggleUse24Hour = async (next: boolean) => {
    setUse24Hour(next);
    if (watch.isConnected) {
      const resolved = resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference);
      const pkt = encodeTimeFormat(resolved, next);
      await transmitPacket(next ? 'Set 24h Format (0x27)' : 'Set 12h Format (0x27)', pkt, resolved);
      showToast(next ? 'Watch set to 24-hour clock' : 'Watch set to 12-hour clock');
    }
  };

  const handleSimulateOsNotification = (appId: string) => {
    const rule = appFilters.find((r) => r.appId === appId);
    if (!rule) return;
    const prefix = osPlatformMode === 'linux' ? 'D-Bus Mirror' : 'Android Mirror';
    void handleSendNotification(
      rule.iconId,
      rule.displayName,
      `New alert mirrored via ${prefix}`,
      `${prefix} · ${rule.displayName}`
    );
  };

  const handleSendNotificationRef = useRef(handleSendNotification);
  handleSendNotificationRef.current = handleSendNotification;

  // Deadline-driven local scheduled alert engine (zero background CPU wakeups when idle)
  useEffect(() => {
    let earliestMs = Infinity;
    for (const alert of scheduledAlerts) {
      if (alert.enabled && alert.nextRunMs > 0 && alert.nextRunMs < earliestMs) {
        earliestMs = alert.nextRunMs;
      }
    }
    if (!Number.isFinite(earliestMs)) {
      return;
    }

    const fireDueAlerts = () => {
      const nowMs = Date.now();
      setScheduledAlerts((prev) => {
        let changed = false;
        const next = prev.map((alert) => {
          if (!alert.enabled || alert.nextRunMs > nowMs) return alert;
          changed = true;
          if (watchConnectedRef.current) {
            void handleSendNotificationRef.current(
              alert.iconId,
              alert.title,
              alert.body,
              `Scheduled Alert · ${alert.title}`
            );
          }
          if (alert.mode === 'interval') {
            return {
              ...alert,
              nextRunMs: nowMs + Math.max(1, alert.intervalMinutes) * 60_000,
            };
          }
          return { ...alert, enabled: false };
        });
        return changed ? next : prev;
      });
    };

    const delayMs = Math.min(2_147_483_647, Math.max(0, earliestMs - Date.now()));
    const timerId = window.setTimeout(fireDueAlerts, delayMs);
    const onVisibilityChange = () => {
      if (!document.hidden && Date.now() >= earliestMs) {
        fireDueAlerts();
      }
    };
    document.addEventListener('visibilitychange', onVisibilityChange);
    return () => {
      window.clearTimeout(timerId);
      document.removeEventListener('visibilitychange', onVisibilityChange);
    };
  }, [scheduledAlerts]);

  const lastSyncedLabel = lastSyncedAt
    ? lastSyncedAt.toLocaleTimeString([], {
        hour: '2-digit',
        minute: '2-digit',
        second: '2-digit',
        hour12: !use24Hour,
      })
    : 'Never synced';

  const weeklyDays = useMemo(
    () => buildCurrentWeekDays(activityState.dailyByDate),
    [activityState.dailyByDate]
  );
  const todayKey = getLocalDateKey(new Date());
  const todayRecord = activityState.dailyByDate[todayKey];
  const todaySteps = todayRecord ? todayRecord.steps : null;
  const todayDistanceMeters = todayRecord ? todayRecord.distanceMeters : null;

  const currentNavMeta = NAV_ITEMS.find((n) => n.id === activeTab)!;

  return (
    <div className="flex min-h-screen bg-canvas text-ink">
      {/* Desktop / Tablet Material Navigation Rail (Debian amd64 / arm64) */}
      <aside className="fixed inset-y-0 left-0 z-40 hidden w-60 flex-col border-r border-border bg-surface md:flex">
        <div className="flex h-16 shrink-0 items-center px-6">
          <span className="font-[family-name:var(--font-display)] text-xl font-bold tracking-tight text-ink whitespace-nowrap">
            FitLink
          </span>
        </div>

        <nav className="flex-1 space-y-1 overflow-y-auto px-3 py-2" aria-label="Main navigation">
          {NAV_ITEMS.map((item) => {
            const Icon = item.icon;
            const active = activeTab === item.id;
            return (
              <button
                key={item.id}
                type="button"
                onClick={() => setActiveTab(item.id)}
                className={`flex h-11 w-full items-center gap-3 rounded-xl px-3.5 text-sm font-medium transition-colors whitespace-nowrap focus-visible:outline-2 focus-visible:outline-accent ${
                  active
                    ? 'bg-accent-tonal text-accent'
                    : 'text-ink-muted hover:bg-surface-subtle hover:text-ink'
                }`}
              >
                <Icon className="h-4 w-4 shrink-0" />
                <span>{item.label}</span>
              </button>
            );
          })}
        </nav>

        <div className="shrink-0 border-t border-border p-4">
          <div className="truncate text-sm font-semibold text-ink">
            {watch.isConnected ? watch.deviceName : 'No watch paired'}
          </div>
          <div
            className={`mt-0.5 truncate text-xs ${
              watch.isConnected ? 'text-[#16A34A]' : 'text-ink-subtle'
            }`}
          >
            {watch.isConnected
              ? `Connected${watch.batteryLevel !== null ? ` · ${watch.batteryLevel}%` : ''}`
              : 'Disconnected · BLE Ready'}
          </div>
        </div>
      </aside>

      {/* Main Workspace Column */}
      <div className="flex min-w-0 flex-1 flex-col pb-16 md:pb-0 md:pl-60">
        {/* Single-row Top App Bar */}
        <header className="sticky top-0 z-30 flex h-16 items-center justify-between gap-8 border-b border-border bg-surface px-4 sm:px-6 lg:px-8">
          <div className="flex min-w-0 items-center gap-3">
            <span className="font-[family-name:var(--font-display)] text-lg font-bold tracking-tight text-ink md:hidden whitespace-nowrap">
              FitLink
            </span>
            <h1 className="hidden truncate text-lg font-semibold text-ink md:block">
              {currentNavMeta.label}
            </h1>
          </div>

          <div className="flex items-center gap-2 shrink-0">
            <button
              type="button"
              onClick={() => setThemeMode(effectiveDarkTheme ? 'light' : 'dark')}
              aria-label={effectiveDarkTheme ? 'Switch to light theme' : 'Switch to dark theme'}
              title={effectiveDarkTheme ? 'Switch to Light Theme' : 'Switch to Dark Theme'}
              className="inline-flex h-10 w-10 items-center justify-center rounded-xl border border-border-strong bg-surface text-ink-muted transition-colors hover:bg-surface-subtle hover:text-ink focus-visible:outline-2 focus-visible:outline-accent shrink-0"
            >
              {effectiveDarkTheme ? <Sun className="h-4 w-4" /> : <Moon className="h-4 w-4" />}
            </button>

            <button
              type="button"
              onClick={() => setSettingsDialogOpen(true)}
              aria-label="Open FitLink Settings"
              title="Settings"
              className="inline-flex h-10 w-10 items-center justify-center rounded-xl border border-border-strong bg-surface text-ink-muted transition-colors hover:bg-surface-subtle hover:text-ink focus-visible:outline-2 focus-visible:outline-accent shrink-0"
            >
              <Settings className="h-4 w-4" />
            </button>
          </div>
        </header>

        <main className="flex-1">
          {activeTab === 'overview' && (
            <OverviewView
              watch={watch}
              lastSyncedLabel={lastSyncedLabel}
              use24Hour={use24Hour}
              autoSyncOnConnect={autoSyncOnConnect}
              osMirroringEnabled={osMirroringEnabled}
              osPlatformMode={osPlatformMode}
              scheduledAlerts={scheduledAlerts}
              packetLog={packetLog}
              todaySteps={todaySteps}
              todayDistanceMeters={todayDistanceMeters}
              distanceUnit={activityState.distanceUnit}
              dailyDistanceGoalMeters={activityState.dailyDistanceGoalMeters}
              isSyncingActivity={isSyncingActivity}
              isVibrating={isVibrating}
              activeWatchBanner={activeWatchBanner}
              onOpenConnect={() => setConnectDialogOpen(true)}
              onDisconnect={handleDisconnect}
              onSyncTimeNow={() => void handleSyncTime()}
              onFindWatch={() => void handleFindWatch()}
              onRefreshBattery={() => void handleRefreshBattery()}
              onRefreshActivity={() => void handleRefreshActivity()}
              onNavigate={(tab) => setActiveTab(tab)}
            />
          )}

          {activeTab === 'activity' && (
            <ActivityView
              isConnected={watch.isConnected}
              isSyncing={isSyncingActivity}
              isMeasuringHeartRate={isMeasuringHeartRate}
              isContinuousHeartRate={isContinuousHeartRate}
              continuousHeartRateStep={continuousHeartRateStep}
              continuousHeartRateTotal={CONTINUOUS_HR_TOTAL}
              isMeasuringSpo2={isMeasuringSpo2}
              isMeasuringBloodPressure={isMeasuringBloodPressure}
              activity={activityState}
              weeklyDays={weeklyDays}
              todaySteps={todaySteps}
              todayDistanceMeters={todayDistanceMeters}
              onRefresh={() => void handleRefreshActivity()}
              onMeasureHeartRate={() => void handleMeasureHeartRate()}
              onStopContinuousHeartRate={() => stopContinuousHeartRate(true)}
              onMeasureSpo2={() => void handleMeasureSpo2()}
              onMeasureBloodPressure={() => void handleMeasureBloodPressure()}
              onChangeUnit={(distanceUnit) =>
                setActivityState((prev) => ({ ...prev, distanceUnit }))
              }
              onChangeDailyGoalMeters={(dailyDistanceGoalMeters) =>
                setActivityState((prev) => ({ ...prev, dailyDistanceGoalMeters }))
              }
            />
          )}

          {activeTab === 'time' && (
            <TimeSyncView
              isConnected={watch.isConnected}
              use24Hour={use24Hour}
              autoSyncOnConnect={autoSyncOnConnect}
              lastSyncedLabel={lastSyncedLabel}
              onSyncTimeNow={() => void handleSyncTime()}
              onToggleUse24Hour={(v) => void handleToggleUse24Hour(v)}
              onToggleAutoSync={setAutoSyncOnConnect}
              onSyncCustomTime={(date, offset) => void handleSyncTime(date, offset)}
            />
          )}

          {activeTab === 'notifications' && (
            <NotificationsView
              isConnected={watch.isConnected}
              protocolLabel={formatProtocolLabel(
                resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference)
              )}
              mtuSize={watch.mtuSize}
              maxNotificationBytes={maxNotificationTextBytes(
                resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference),
                watch.deviceInfo.firmware
              )}
              notificationFormat={notificationFormat}
              onChangeNotificationFormat={setNotificationFormat}
              preferWriteNoResponse={preferWriteNoResponse}
              onTogglePreferWriteNoResponse={setPreferWriteNoResponse}
              hasAlertNotificationService={hasAlertNotificationService}
              packetLog={packetLog}
              isTestingFormats={isTestingFormats}
              formatTestStatus={formatTestStatus}
              onStopFormatTest={handleStopFormatTest}
              onTestAllFormats={(iconId, title, body) =>
                void handleTestAllNotificationFormats(iconId, title, body)
              }
              osPlatformMode={osPlatformMode}
              onChangeOsPlatformMode={setOsPlatformMode}
              osMirroringEnabled={osMirroringEnabled}
              onToggleOsMirroring={setOsMirroringEnabled}
              androidPermissionGranted={androidPermissionGranted}
              onGrantAndroidPermissionDemo={() => {
                setAndroidPermissionGranted(true);
                showToast('Android Notification Access enabled');
              }}
              appFilters={appFilters}
              onToggleAppFilter={(appId, enabled) =>
                setAppFilters((prev) =>
                  prev.map((rule) => (rule.appId === appId ? { ...rule, enabled } : rule))
                )
              }
              onSimulateOsNotification={handleSimulateOsNotification}
              templates={templates}
              onSendManualNotification={(iconId, title, body) =>
                void handleSendNotification(iconId, title, body)
              }
              onSaveTemplate={(iconId, title, body) => {
                setTemplates((prev) => [
                  {
                    id: `tpl-${Date.now()}`,
                    iconId,
                    title: title.trim(),
                    body: body.trim(),
                  },
                  ...prev,
                ]);
                showToast('Saved notification template');
              }}
              onDeleteTemplate={(id) =>
                setTemplates((prev) => prev.filter((tpl) => tpl.id !== id))
              }
              scheduledAlerts={scheduledAlerts}
              onAddScheduledAlert={(iconId, title, body, mode, targetTime, intervalMinutes) => {
                setScheduledAlerts((prev) => [
                  {
                    id: `sched-${Date.now()}`,
                    iconId,
                    title: title.trim(),
                    body: body.trim(),
                    mode,
                    targetTime,
                    intervalMinutes,
                    enabled: true,
                    nextRunMs: computeNextRunMs(mode, targetTime, intervalMinutes),
                  },
                  ...prev,
                ]);
                showToast('Scheduled alert added');
              }}
              onToggleScheduledAlert={(id, enabled) =>
                setScheduledAlerts((prev) =>
                  prev.map((a) =>
                    a.id === id
                      ? {
                          ...a,
                          enabled,
                          nextRunMs: enabled
                            ? computeNextRunMs(a.mode, a.targetTime, a.intervalMinutes)
                            : a.nextRunMs,
                        }
                      : a
                  )
                )
              }
              onDeleteScheduledAlert={(id) =>
                setScheduledAlerts((prev) => prev.filter((a) => a.id !== id))
              }
              onFireScheduledAlertNow={(id) => {
                const target = scheduledAlerts.find((a) => a.id === id);
                if (target) {
                  void handleSendNotification(
                    target.iconId,
                    target.title,
                    target.body,
                    `Manual Run · ${target.title}`
                  );
                }
              }}
            />
          )}

          {activeTab === 'device' && (
            <DeviceProtocolView
              watch={watch}
              packetLog={packetLog}
              onRefreshDeviceInfo={() => void handleRefreshDeviceInfo()}
              onChangeProtocolPreference={(pref) =>
                setWatch((prev) => ({ ...prev, protocolPreference: pref }))
              }
              onChangeMtuSize={(mtu) =>
                setWatch((prev) => ({ ...prev, mtuSize: mtu }))
              }
              onChangeWriteDelay={(delayMs) =>
                setWatch((prev) => ({ ...prev, writeDelayMs: delayMs }))
              }
              onClearPacketLog={() => setPacketLog([])}
            />
          )}
        </main>
      </div>

      {/* Compact Mobile Bottom Navigation Bar (Android form factor) */}
      <nav
        aria-label="Mobile navigation"
        className="fixed inset-x-0 bottom-0 z-30 grid h-16 grid-cols-5 border-t border-border bg-surface md:hidden"
      >
        {NAV_ITEMS.map((item) => {
          const Icon = item.icon;
          const active = activeTab === item.id;
          return (
            <button
              key={item.id}
              type="button"
              onClick={() => setActiveTab(item.id)}
              className={`flex flex-col items-center justify-center gap-1 text-[11px] font-medium transition-colors ${
                active ? 'text-accent' : 'text-ink-subtle'
              }`}
            >
              <Icon className="h-4 w-4" />
              <span className="whitespace-nowrap">{item.shortLabel}</span>
            </button>
          );
        })}
      </nav>

      <ConnectDialog
        open={connectDialogOpen}
        isConnecting={isConnecting}
        showAllBleDevices={showAllBleDevices}
        onToggleShowAll={setShowAllBleDevices}
        onClose={() => setConnectDialogOpen(false)}
        onPairWebBluetooth={() => void handlePairWebBluetooth()}
        onPairVirtual={(variant) => void handlePairVirtual(variant)}
      />

      <SettingsDialog
        open={settingsDialogOpen}
        themeMode={themeMode}
        accentId={accentId}
        onClose={() => setSettingsDialogOpen(false)}
        onChangeThemeMode={setThemeMode}
        onChangeAccentId={setAccentId}
      />

      {toast && (
        <div
          role="status"
          aria-live="polite"
          className={`fixed bottom-20 left-1/2 z-50 -translate-x-1/2 rounded-xl px-4 py-2.5 text-sm font-medium text-white shadow-lg md:bottom-6 whitespace-nowrap ${
            toast.isError ? 'bg-[#DC2626]' : 'bg-[#0F172A]'
          }`}
        >
          {toast.message}
        </div>
      )}
    </div>
  );
}
