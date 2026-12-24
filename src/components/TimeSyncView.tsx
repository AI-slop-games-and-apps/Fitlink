import { useEffect, useState } from 'react';
import { Clock, Send } from 'lucide-react';
import { MaterialSwitch } from './MaterialSwitch';

interface TimeSyncViewProps {
  isConnected: boolean;
  use24Hour: boolean;
  autoSyncOnConnect: boolean;
  lastSyncedLabel: string;
  onSyncTimeNow: () => void;
  onToggleUse24Hour: (use24h: boolean) => void;
  onToggleAutoSync: (enabled: boolean) => void;
  onSyncCustomTime: (date: Date, utcOffsetMinutes: number) => void;
}

function toLocalDateTimeInputValue(d: Date): string {
  const pad = (n: number) => String(n).padStart(2, '0');
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())}T${pad(d.getHours())}:${pad(d.getMinutes())}`;
}

export function TimeSyncView({
  isConnected,
  use24Hour,
  autoSyncOnConnect,
  lastSyncedLabel,
  onSyncTimeNow,
  onToggleUse24Hour,
  onToggleAutoSync,
  onSyncCustomTime,
}: TimeSyncViewProps) {
  const [now, setNow] = useState(() => new Date());
  const [customDateTime, setCustomDateTime] = useState(() => toLocalDateTimeInputValue(new Date()));
  const [utcOffsetHours, setUtcOffsetHours] = useState(() =>
    Math.round(-new Date().getTimezoneOffset() / 60)
  );

  useEffect(() => {
    let timer: number | null = null;
    const start = () => {
      if (timer !== null) return;
      setNow(new Date());
      timer = window.setInterval(() => setNow(new Date()), 1000);
    };
    const stop = () => {
      if (timer !== null) {
        window.clearInterval(timer);
        timer = null;
      }
    };
    const onVisibilityChange = () => {
      if (document.hidden) {
        stop();
      } else {
        start();
      }
    };
    if (!document.hidden) {
      start();
    }
    document.addEventListener('visibilitychange', onVisibilityChange);
    return () => {
      stop();
      document.removeEventListener('visibilitychange', onVisibilityChange);
    };
  }, []);

  const formattedClock = now.toLocaleTimeString([], {
    hour: '2-digit',
    minute: '2-digit',
    second: '2-digit',
    hour12: !use24Hour,
  });

  const formattedDate = now.toLocaleDateString([], {
    weekday: 'long',
    year: 'numeric',
    month: 'long',
    day: 'numeric',
  });

  const handleCustomSubmit = (e: React.FormEvent) => {
    e.preventDefault();
    const match = customDateTime
      .trim()
      .match(/^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2})(?::(\d{2}))?$/);
    const offsetMinutes = utcOffsetHours * 60;
    if (match) {
      const [, y, mo, d, h, mi, s] = match;
      const wallUtcMs = Date.UTC(
        Number(y),
        Number(mo) - 1,
        Number(d),
        Number(h),
        Number(mi),
        s ? Number(s) : 0
      );
      // Interpret the entered wall-clock date/time in the selected UTC offset rather than host TZ
      const epochAtSelectedOffset = new Date(wallUtcMs - offsetMinutes * 60_000);
      if (!Number.isNaN(epochAtSelectedOffset.getTime())) {
        onSyncCustomTime(epochAtSelectedOffset, offsetMinutes);
        return;
      }
    }
    const parsed = new Date(customDateTime);
    if (Number.isNaN(parsed.getTime())) return;
    onSyncCustomTime(parsed, offsetMinutes);
  };

  return (
    <div className="mx-auto max-w-4xl space-y-6 p-4 sm:p-6 lg:p-8">
      {/* Live Host Clock */}
      <section className="rounded-2xl border border-border bg-surface p-6">
        <div className="text-xs font-medium text-ink-subtle">System Clock</div>
        <div className="mt-2 font-mono text-4xl font-semibold tracking-tight text-ink tabular-nums sm:text-5xl">
          {formattedClock}
        </div>
        <div className="mt-2 flex flex-wrap items-center gap-x-2 gap-y-1 text-sm text-ink-muted">
          <span>{formattedDate}</span>
          <span aria-hidden="true">·</span>
          <span className="font-mono text-xs text-ink-subtle tabular-nums">
            Last synced: {lastSyncedLabel}
          </span>
        </div>

        <div className="mt-6 flex flex-wrap items-center gap-3">
          <button
            type="button"
            disabled={!isConnected}
            onClick={onSyncTimeNow}
            className="inline-flex h-10 items-center gap-2 rounded-xl bg-accent px-4 text-sm font-medium text-white transition-colors hover:bg-accent-hover focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent disabled:cursor-not-allowed disabled:opacity-50 whitespace-nowrap"
          >
            <Clock className="h-4 w-4" />
            <span>Sync Time Now</span>
          </button>
          {!isConnected && (
            <span className="text-xs text-ink-subtle">
              Connect a watch to transmit FEEA time packet (0x31).
            </span>
          )}
        </div>
      </section>

      {/* Clock Preferences */}
      <section className="rounded-2xl border border-border bg-surface p-6">
        <h3 className="text-base font-semibold text-ink">Clock Preferences</h3>
        <div className="mt-4 divide-y divide-border">
          <div className="flex items-center justify-between gap-4 py-4 first:pt-0">
            <div>
              <div className="text-sm font-medium text-ink">24-Hour Time Format</div>
              <div className="text-xs text-ink-subtle">
                Sends FEEA clock format command (0x27) immediately when connected.
              </div>
            </div>
            <MaterialSwitch
              checked={use24Hour}
              onChange={onToggleUse24Hour}
              label="24-Hour Time Format"
            />
          </div>

          <div className="flex items-center justify-between gap-4 py-4 last:pb-0">
            <div>
              <div className="text-sm font-medium text-ink">Auto-Sync on Connect</div>
              <div className="text-xs text-ink-subtle">
                Automatically synchronizes host date and time whenever the watch pairs.
              </div>
            </div>
            <MaterialSwitch
              checked={autoSyncOnConnect}
              onChange={onToggleAutoSync}
              label="Auto-Sync on Connect"
            />
          </div>
        </div>
      </section>

      {/* Custom Time & Timezone Override */}
      <section className="rounded-2xl border border-border bg-surface p-6">
        <h3 className="text-base font-semibold text-ink">
          Custom Time & Timezone Override
        </h3>
        <p className="mt-1 text-xs text-ink-subtle">
          Push an explicit timestamp and UTC offset to test travel zones or watch RTC drift.
        </p>

        <form onSubmit={handleCustomSubmit} className="mt-4 grid grid-cols-1 gap-4 sm:grid-cols-2">
          <div>
            <label htmlFor="custom-dt" className="block text-xs font-medium text-ink-muted">
              Date & Time
            </label>
            <input
              id="custom-dt"
              type="datetime-local"
              value={customDateTime}
              onChange={(e) => setCustomDateTime(e.target.value)}
              className="mt-1.5 h-10 w-full rounded-xl border border-border-strong bg-surface px-3 font-mono text-sm text-ink tabular-nums focus:border-accent focus:outline-none"
            />
          </div>

          <div>
            <label htmlFor="custom-tz" className="block text-xs font-medium text-ink-muted">
              UTC Offset (Hours)
            </label>
            <select
              id="custom-tz"
              value={utcOffsetHours}
              onChange={(e) => setUtcOffsetHours(Number(e.target.value))}
              className="mt-1.5 h-10 w-full rounded-xl border border-border-strong bg-surface px-3 font-mono text-sm text-ink tabular-nums focus:border-accent focus:outline-none"
            >
              {Array.from({ length: 27 }, (_, idx) => idx - 12).map((offset) => (
                <option key={offset} value={offset}>
                  UTC{offset >= 0 ? `+${offset}` : offset}:00
                </option>
              ))}
            </select>
          </div>

          <div className="sm:col-span-2">
            <button
              type="submit"
              disabled={!isConnected}
              className="inline-flex h-10 items-center gap-2 rounded-xl border border-border-strong bg-surface px-4 text-sm font-medium text-ink transition-colors hover:bg-surface-subtle focus-visible:outline-2 focus-visible:outline-accent disabled:cursor-not-allowed disabled:opacity-50 whitespace-nowrap"
            >
              <Send className="h-4 w-4" />
              <span>Push Custom Time</span>
            </button>
          </div>
        </form>
      </section>
    </div>
  );
}
