import { useState } from 'react';
import { Check, ChevronDown, Copy, RefreshCw, RotateCcw, Trash2 } from 'lucide-react';
import {
  formatProtocolLabel,
  resolveProtocolVersion,
  type ProtocolPreference,
} from '../protocol/feeaCodec';
import type { PacketLogEntry, WatchRuntimeState } from '../types/fitlink';

interface DeviceProtocolViewProps {
  watch: WatchRuntimeState;
  packetLog: PacketLogEntry[];
  onRefreshDeviceInfo: () => void;
  onChangeProtocolPreference: (pref: ProtocolPreference) => void;
  onChangeMtuSize: (mtu: number) => void;
  onChangeWriteDelay: (delayMs: number) => void;
  onClearPacketLog: () => void;
}

export function DeviceProtocolView({
  watch,
  packetLog,
  onRefreshDeviceInfo,
  onChangeProtocolPreference,
  onChangeMtuSize,
  onChangeWriteDelay,
  onClearPacketLog,
}: DeviceProtocolViewProps) {
  const [logFilter, setLogFilter] = useState<'all' | 'tx' | 'rx' | 'system'>('all');
  const [advancedOpen, setAdvancedOpen] = useState(false);
  const [copiedLog, setCopiedLog] = useState(false);

  const isDefaultBleTuning = watch.mtuSize === 20 && watch.writeDelayMs === 50;

  const filteredLog =
    logFilter === 'all'
      ? packetLog
      : packetLog.filter((entry) => entry.direction === logFilter);

  const activeProto = formatProtocolLabel(
    resolveProtocolVersion(watch.detectedProtocol, watch.protocolPreference)
  );

  return (
    <div className="mx-auto max-w-5xl space-y-6 p-4 sm:p-6 lg:p-8">
      {/* Device Info (GATT 0x180A + 0xFEEA 0x5A) */}
      <section className="rounded-2xl border border-border bg-surface p-6">
        <div className="flex flex-wrap items-center justify-between gap-3">
          <div>
            <h3 className="text-base font-semibold text-ink">
              Device Information
            </h3>
            <p className="mt-0.5 text-xs text-ink-subtle">
              Live values reported by watch via GATT 0x180A, 0x180F, and 0xFEEA 0x5A
            </p>
          </div>
          <button
            type="button"
            disabled={!watch.isConnected}
            onClick={onRefreshDeviceInfo}
            className="inline-flex h-8 items-center gap-1.5 rounded-lg border border-border-strong bg-surface px-3 text-xs font-medium text-ink transition-colors hover:bg-surface-subtle focus-visible:outline-2 focus-visible:outline-accent disabled:cursor-not-allowed disabled:opacity-40 whitespace-nowrap"
          >
            <RefreshCw className="h-3.5 w-3.5" />
            <span>Refresh Info</span>
          </button>
        </div>

        <dl className="mt-4 grid grid-cols-1 gap-x-8 gap-y-4 sm:grid-cols-2 lg:grid-cols-3">
          <div>
            <dt className="text-xs text-ink-subtle">Device Name (BLE GAP)</dt>
            <dd className="mt-1 font-mono text-sm font-medium text-ink">
              {watch.isConnected && watch.deviceName ? watch.deviceName : '-'}
            </dd>
          </div>
          <div>
            <dt className="text-xs text-ink-subtle">Manufacturer / Protocol (0x2A29 · 0x5A 00)</dt>
            <dd className="mt-1 font-mono text-sm font-medium text-ink">
              {watch.deviceInfo.manufacturer}
            </dd>
          </div>
          <div>
            <dt className="text-xs text-ink-subtle">Firmware Version (0x2A26 · 0x5A 01)</dt>
            <dd className="mt-1 font-mono text-sm font-medium text-ink">
              {watch.deviceInfo.firmware}
            </dd>
          </div>
          <div>
            <dt className="text-xs text-ink-subtle">Detected / Active Protocol</dt>
            <dd className="mt-1 text-sm font-medium text-ink">
              {formatProtocolLabel(watch.detectedProtocol)} ·{' '}
              <span className="text-accent">{activeProto}</span>
            </dd>
          </div>
          <div>
            <dt className="text-xs text-ink-subtle">Battery Level (0x2A19)</dt>
            <dd className="mt-1 font-mono text-sm font-medium text-ink tabular-nums">
              {watch.batteryLevel !== null ? `${watch.batteryLevel}%` : '-'}
            </dd>
          </div>
          <div>
            <dt className="text-xs text-ink-subtle">BLE Address / Device ID</dt>
            <dd className="mt-1 truncate font-mono text-sm text-ink-muted tabular-nums">
              {watch.deviceId || '-'}
            </dd>
          </div>
          {watch.deviceInfo.software !== '-' && watch.deviceInfo.software !== watch.deviceInfo.firmware && (
            <div>
              <dt className="text-xs text-ink-subtle">Software Revision (0x2A28)</dt>
              <dd className="mt-1 font-mono text-sm font-medium text-ink">
                {watch.deviceInfo.software}
              </dd>
            </div>
          )}
          {watch.deviceInfo.model !== '-' && (
            <div>
              <dt className="text-xs text-ink-subtle">Model Number (0x2A24)</dt>
              <dd className="mt-1 font-mono text-sm font-medium text-ink">
                {watch.deviceInfo.model}
              </dd>
            </div>
          )}
          {watch.deviceInfo.hardware !== '-' && (
            <div>
              <dt className="text-xs text-ink-subtle">Hardware Revision (0x2A27)</dt>
              <dd className="mt-1 font-mono text-sm font-medium text-ink">
                {watch.deviceInfo.hardware}
              </dd>
            </div>
          )}
          {watch.deviceInfo.serial !== '-' && (
            <div>
              <dt className="text-xs text-ink-subtle">Serial Number (0x2A25)</dt>
              <dd className="mt-1 font-mono text-sm font-medium text-ink">
                {watch.deviceInfo.serial}
              </dd>
            </div>
          )}
        </dl>
      </section>

      {/* FEEA Protocol & Framing Settings */}
      <section className="rounded-2xl border border-border bg-surface p-6">
        <h3 className="text-base font-semibold text-ink">
          FEEA Protocol & BLE Framing
        </h3>
        <p className="mt-1 text-xs text-ink-subtle">
          Service 0xFEEA · Write 0xFEE2 (DATA_OUT) · Notify 0xFEE3 (DATA_IN)
        </p>

        <div className="mt-5 space-y-6">
          <div>
            <div className="text-xs font-medium text-ink-muted">Protocol Version Mode</div>
            <div className="mt-2 inline-flex flex-wrap rounded-xl bg-surface-muted p-1">
              {(
                [
                  { id: 'auto', label: 'Auto-detect' },
                  { id: 'v2', label: 'FEEA V2 (0xFEEA)' },
                  { id: 'v1', label: 'FEEA V1 (0xFEEA 0x10)' },
                ] as const
              ).map((option) => (
                <button
                  key={option.id}
                  type="button"
                  onClick={() => onChangeProtocolPreference(option.id)}
                  className={`h-9 rounded-lg px-3.5 text-xs font-medium transition-colors whitespace-nowrap ${
                    watch.protocolPreference === option.id
                      ? 'bg-surface text-accent shadow-xs'
                      : 'text-ink-subtle hover:text-ink'
                  }`}
                >
                  {option.label}
                </button>
              ))}
            </div>
          </div>

          <div className="border-t border-border pt-4">
            <button
              type="button"
              aria-expanded={advancedOpen}
              onClick={() => setAdvancedOpen((prev) => !prev)}
              className="flex w-full items-center justify-between gap-4 rounded-xl py-1 text-left focus-visible:outline-2 focus-visible:outline-accent"
            >
              <div>
                <div className="text-sm font-medium text-ink">
                  Advanced BLE Settings
                </div>
                <div className="mt-0.5 font-mono text-xs text-ink-subtle tabular-nums">
                  MTU {watch.mtuSize}B · Write delay {watch.writeDelayMs} ms
                  {isDefaultBleTuning ? ' · Defaults' : ' · Custom'}
                </div>
              </div>
              <ChevronDown
                className={`h-4 w-4 shrink-0 text-ink-subtle transition-transform duration-150 ${
                  advancedOpen ? 'rotate-180' : ''
                }`}
              />
            </button>

            {advancedOpen && (
              <div className="mt-4 space-y-5 pt-2">
                <p className="text-xs text-ink-subtle">
                  Defaults (20B chunk, 50 ms delay) are safe for all 0xFEEA watches. Increase write delay if long notifications drop, or raise MTU on newer BLE 5.0 watches.
                </p>

                <div className="grid grid-cols-1 gap-6 sm:grid-cols-2">
                  <div>
                    <div className="flex items-center justify-between text-xs">
                      <label htmlFor="mtu-slider" className="font-medium text-ink-muted">
                        MTU Chunk Size
                      </label>
                      <span className="font-mono font-medium text-ink tabular-nums">
                        {watch.mtuSize} bytes
                      </span>
                    </div>
                    <input
                      id="mtu-slider"
                      type="range"
                      min={20}
                      max={244}
                      step={4}
                      value={watch.mtuSize}
                      onChange={(e) => onChangeMtuSize(Number(e.target.value))}
                      className="mt-2 w-full accent-accent"
                    />
                    <div className="mt-1 flex justify-between font-mono text-[11px] text-ink-subtle tabular-nums">
                      <span>20B (Safe default)</span>
                      <span>244B (Fast V2)</span>
                    </div>
                  </div>

                  <div>
                    <div className="flex items-center justify-between text-xs">
                      <label htmlFor="delay-slider" className="font-medium text-ink-muted">
                        Inter-Chunk Write Delay
                      </label>
                      <span className="font-mono font-medium text-ink tabular-nums">
                        {watch.writeDelayMs} ms
                      </span>
                    </div>
                    <input
                      id="delay-slider"
                      type="range"
                      min={20}
                      max={150}
                      step={10}
                      value={watch.writeDelayMs}
                      onChange={(e) => onChangeWriteDelay(Number(e.target.value))}
                      className="mt-2 w-full accent-accent"
                    />
                    <div className="mt-1 flex justify-between font-mono text-[11px] text-ink-subtle tabular-nums">
                      <span>20 ms</span>
                      <span>150 ms</span>
                    </div>
                  </div>
                </div>

                <div>
                  <button
                    type="button"
                    disabled={isDefaultBleTuning}
                    onClick={() => {
                      onChangeMtuSize(20);
                      onChangeWriteDelay(50);
                    }}
                    className="inline-flex h-9 items-center gap-1.5 rounded-lg border border-border-strong bg-surface px-3 text-xs font-medium text-ink transition-colors hover:bg-surface-subtle focus-visible:outline-2 focus-visible:outline-accent disabled:cursor-not-allowed disabled:opacity-40 whitespace-nowrap"
                  >
                    <RotateCcw className="h-3.5 w-3.5" />
                    <span>Reset to Defaults</span>
                  </button>
                </div>
              </div>
            )}
          </div>
        </div>
      </section>

      {/* BLE Packet Activity Log */}
      <section className="rounded-2xl border border-border bg-surface p-6">
        <div className="flex flex-wrap items-center justify-between gap-3">
          <h3 className="text-base font-semibold text-ink">BLE Packet Activity Log</h3>

          <div className="flex max-w-full flex-wrap items-center gap-2">
            <div className="inline-flex rounded-xl bg-surface-muted p-1">
              {(['all', 'tx', 'rx', 'system'] as const).map((dir) => (
                <button
                  key={dir}
                  type="button"
                  onClick={() => setLogFilter(dir)}
                  className={`h-7 rounded-lg px-2.5 text-xs font-medium uppercase transition-colors whitespace-nowrap ${
                    logFilter === dir
                      ? 'bg-surface text-ink shadow-xs'
                      : 'text-ink-subtle hover:text-ink'
                  }`}
                >
                  {dir}
                </button>
              ))}
            </div>

            <div className="inline-flex items-center gap-1">
              <button
                type="button"
                disabled={filteredLog.length === 0}
                title={copiedLog ? 'Copied' : 'Copy packet log'}
                aria-label={copiedLog ? 'Copied packet log' : 'Copy packet log'}
                onClick={() => {
                  const lines = filteredLog.map(
                    (e) =>
                      `${e.timestamp}\t${e.direction}\t${e.actionLabel}\t${e.hexPreview}\t${e.chunkCount}`
                  );
                  void navigator.clipboard?.writeText(lines.join('\n')).then(() => {
                    setCopiedLog(true);
                    window.setTimeout(() => setCopiedLog(false), 1800);
                  });
                }}
                className="inline-flex h-8 w-8 shrink-0 items-center justify-center rounded-lg text-ink-subtle transition-colors hover:bg-surface-muted hover:text-ink focus-visible:outline-2 focus-visible:outline-accent disabled:cursor-not-allowed disabled:opacity-40"
              >
                {copiedLog ? <Check className="h-4 w-4 text-[#16A34A]" /> : <Copy className="h-4 w-4" />}
              </button>

              <button
                type="button"
                disabled={packetLog.length === 0}
                title="Clear packet log"
                aria-label="Clear packet log"
                onClick={onClearPacketLog}
                className="inline-flex h-8 w-8 shrink-0 items-center justify-center rounded-lg text-ink-subtle transition-colors hover:bg-surface-muted hover:text-[#DC2626] focus-visible:outline-2 focus-visible:outline-accent disabled:cursor-not-allowed disabled:opacity-40"
              >
                <Trash2 className="h-4 w-4" />
              </button>
            </div>
          </div>
        </div>

        {filteredLog.length === 0 ? (
          <p className="mt-4 text-sm text-ink-subtle">No packet events in this filter.</p>
        ) : (
          <div className="mt-4 overflow-x-auto">
            <table className="w-full border-collapse text-left text-sm">
              <thead>
                <tr className="border-b border-border text-xs font-medium text-ink-subtle">
                  <th className="py-2.5 pr-4">Time</th>
                  <th className="py-2.5 pr-4">Dir</th>
                  <th className="py-2.5 pr-4">Action</th>
                  <th className="py-2.5 pr-4">Hex Payload</th>
                  <th className="py-2.5 text-right">Chunks</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-border">
                {filteredLog.map((entry) => (
                  <tr key={entry.id} className="hover:bg-surface-subtle">
                    <td className="py-2.5 pr-4 font-mono text-xs text-ink-subtle tabular-nums whitespace-nowrap">
                      {entry.timestamp}
                    </td>
                    <td className="py-2.5 pr-4 font-mono text-xs font-semibold uppercase whitespace-nowrap">
                      <span
                        className={
                          entry.direction === 'tx'
                            ? 'text-accent'
                            : entry.direction === 'rx'
                            ? 'text-[#16A34A]'
                            : 'text-ink-subtle'
                        }
                      >
                        {entry.direction}
                      </span>
                    </td>
                    <td className="py-2.5 pr-4 text-xs font-medium text-ink whitespace-nowrap">
                      {entry.actionLabel}
                    </td>
                    <td className="max-w-md truncate py-2.5 pr-4 font-mono text-xs text-ink-muted">
                      {entry.hexPreview}
                    </td>
                    <td className="py-2.5 text-right font-mono text-xs text-ink-subtle tabular-nums whitespace-nowrap">
                      {entry.chunkCount}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        )}
      </section>
    </div>
  );
}
