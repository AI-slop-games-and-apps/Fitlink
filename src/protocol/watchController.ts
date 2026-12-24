import {
  FEEA_CMD,
  GATT_UUIDS,
  bytesToHex,
  chunkPacket,
  describeIncomingFrame,
  detectProtocolFromIncomingFrame,
  detectProtocolFromManufacturer,
  expectedFrameLength,
  framePacket,
  parseFee1Activity,
  parseFeeaHealthResponse,
  parseStandardHeartRate,
  parseStandardSpo2,
  type HistoryStepStrategy,
  type ProtocolVersion,
} from './feeaCodec';

export interface WatchDeviceInfo {
  manufacturer: string;
  model: string;
  firmware: string;
  software: string;
  hardware: string;
  serial: string;
}

export interface BleConnectionResult {
  deviceName: string;
  deviceId: string;
  batteryLevel: number | null;
  deviceInfo: WatchDeviceInfo;
  detectedProtocol: ProtocolVersion;
  isVirtual: boolean;
  discoveredServicesSummary?: string;
  feeaCharacteristicsSummary?: string;
}

// Minimal Web Bluetooth structural types to avoid global DOM type dependency gaps
interface WebBleCharacteristic {
  uuid: string;
  properties: {
    write: boolean;
    writeWithoutResponse: boolean;
    notify: boolean;
    read: boolean;
  };
  readValue(): Promise<DataView>;
  writeValueWithResponse?(value: Uint8Array): Promise<void>;
  writeValueWithoutResponse?(value: Uint8Array): Promise<void>;
  writeValue?(value: Uint8Array): Promise<void>;
  startNotifications(): Promise<WebBleCharacteristic>;
  addEventListener(type: string, listener: (event: Event) => void): void;
}

interface WebBleService {
  uuid?: string;
  getCharacteristic(uuid: string | number): Promise<WebBleCharacteristic>;
  getCharacteristics(): Promise<WebBleCharacteristic[]>;
}

interface WebBleGattServer {
  connected: boolean;
  connect(): Promise<WebBleGattServer>;
  disconnect(): void;
  getPrimaryService(uuid: string | number): Promise<WebBleService>;
  getPrimaryServices?(): Promise<WebBleService[]>;
}

interface WebBleDevice {
  id: string;
  name?: string;
  gatt?: WebBleGattServer;
  addEventListener(type: string, listener: () => void): void;
}

interface WebBluetoothApi {
  requestDevice(options: Record<string, unknown>): Promise<WebBleDevice>;
}

export function isWebBluetoothSupported(): boolean {
  return typeof navigator !== 'undefined' && 'bluetooth' in navigator;
}

const textDecoder = new TextDecoder('utf-8');

export class WebBleWatchSession {
  private device: WebBleDevice | null = null;
  private gatt: WebBleGattServer | null = null;
  private activityChar: WebBleCharacteristic | null = null;
  private auxReadChar: WebBleCharacteristic | null = null;
  private dataOutChar: WebBleCharacteristic | null = null;
  private batteryChar: WebBleCharacteristic | null = null;
  private alertLevelChar: WebBleCharacteristic | null = null;
  private newAlertChar: WebBleCharacteristic | null = null;
  private rxBuffer: Uint8Array = new Uint8Array(0);
  private rxExpectedLen = 0;
  private rxLastChunkMs = 0;
  private gattOpChain: Promise<void> = Promise.resolve();
  private virtual = false;
  private virtualSyncCount = 0;
  private detectedHistoryStrategy: HistoryStepStrategy | null = null;
  private pendingHistoryDayOffset = 0;
  private pendingHistoryCommand = 0;
  private pendingHistoryTimer: number | null = null;
  private pendingHistoryResolver: ((matched: boolean) => void) | null = null;
  private pendingTodayTimer: number | null = null;
  private pendingTodayResolver: ((received: boolean) => void) | null = null;
  private lastTodaySteps = -1;
  private lastTodayDistance = -1;
  private lastToday0x81RawHex = '';

  onDisconnected?: () => void;
  onBatteryChanged?: (level: number) => void;
  onDataReceived?: (hex: string, label?: string) => void;
  onActivityDataReceived?: (dayOffset: number, steps: number, distanceMeters: number) => void;
  onHeartRateReceived?: (bpm: number) => void;
  onSpo2Received?: (spo2: number) => void;
  onBloodPressureReceived?: (systolic: number, diastolic: number) => void;
  onWatchActionReceived?: (actionCode: number) => void;
  onDeviceInfoReceived?: (patch: Partial<WatchDeviceInfo>) => void;
  onProtocolDetected?: (version: 'v1' | 'v2') => void;

  private enqueueGattOp<T>(op: () => Promise<T>): Promise<T> {
    const run = this.gattOpChain.then(op, op);
    this.gattOpChain = run.then(
      () => undefined,
      () => undefined
    );
    return run;
  }

  get isVirtual(): boolean {
    return this.virtual;
  }

  get hasAlertNotificationService(): boolean {
    return this.newAlertChar !== null;
  }

  get historyStepStrategy(): HistoryStepStrategy | null {
    return this.detectedHistoryStrategy;
  }

  setHistoryStepStrategy(strategy: HistoryStepStrategy | null): void {
    this.detectedHistoryStrategy = strategy;
  }

  waitForTodayActivity(timeoutMs = 1200): Promise<boolean> {
    this.clearTodayActivityWait(false);
    this.lastToday0x81RawHex = '';
    return new Promise<boolean>((resolve) => {
      this.pendingTodayResolver = resolve;
      this.pendingTodayTimer = window.setTimeout(() => {
        this.clearTodayActivityWait(false);
      }, timeoutMs);
    });
  }

  clearTodayActivityWait(received = false): void {
    if (this.pendingTodayTimer !== null) {
      window.clearTimeout(this.pendingTodayTimer);
      this.pendingTodayTimer = null;
    }
    const resolver = this.pendingTodayResolver;
    this.pendingTodayResolver = null;
    if (resolver) {
      resolver(received);
    }
  }

  armHistoryProbe(dayOffset: number, expectedCommand: number, timeoutMs = 1800): Promise<boolean> {
    this.clearHistoryProbe(false);
    this.pendingHistoryDayOffset = dayOffset;
    this.pendingHistoryCommand = expectedCommand & 0xff;
    return new Promise<boolean>((resolve) => {
      this.pendingHistoryResolver = resolve;
      this.pendingHistoryTimer = window.setTimeout(() => {
        this.clearHistoryProbe(false);
      }, timeoutMs);
    });
  }

  clearHistoryProbe(matched = false): void {
    if (this.pendingHistoryTimer !== null) {
      window.clearTimeout(this.pendingHistoryTimer);
      this.pendingHistoryTimer = null;
    }
    const resolver = this.pendingHistoryResolver;
    this.pendingHistoryResolver = null;
    this.pendingHistoryDayOffset = 0;
    this.pendingHistoryCommand = 0;
    if (resolver) {
      resolver(matched);
    }
  }

  async connectVirtual(modelVariant: 'v2' | 'v1' = 'v2'): Promise<BleConnectionResult> {
    this.disconnect();
    this.virtual = true;
    await new Promise((resolve) => setTimeout(resolve, 260));

    const isV2 = modelVariant === 'v2';
    const deviceInfo: WatchDeviceInfo = isV2
      ? {
          manufacturer: 'BLE-WATCH-V2',
          model: 'Watch V2 Demo',
          firmware: 'FEEA-2.2.4',
          software: '-',
          hardware: 'HW-REV2',
          serial: '-',
        }
      : {
          manufacturer: 'BLE-WATCH-V1',
          model: 'Watch V1 Demo',
          firmware: 'FEEA-1.4.2',
          software: '-',
          hardware: 'HW-REV1',
          serial: '-',
        };

    return {
      deviceName: isV2 ? 'Watch V2 Demo' : 'Watch V1 Demo',
      deviceId: isV2 ? 'C4:7C:8D:6A:19:E2' : 'D8:2A:4F:11:09:B4',
      batteryLevel: isV2 ? 84 : 67,
      deviceInfo,
      detectedProtocol: detectProtocolFromManufacturer(deviceInfo.manufacturer),
      isVirtual: true,
    };
  }

  async connectWebBluetooth(showAllDevices: boolean): Promise<BleConnectionResult> {
    if (!isWebBluetoothSupported()) {
      throw new Error('Web Bluetooth is not supported in this browser. Use Chrome, Edge, or Brave, or connect a simulated watch.');
    }

    this.disconnect();
    this.virtual = false;

    const bluetooth = (navigator as unknown as { bluetooth: WebBluetoothApi }).bluetooth;
    const optionalServices: Array<string | number> = [
      GATT_UUIDS.SERVICE_FEEA,
      GATT_UUIDS.SERVICE_BATTERY,
      GATT_UUIDS.SERVICE_DEVICE_INFO,
      GATT_UUIDS.SERVICE_IMMEDIATE_ALERT,
      GATT_UUIDS.SERVICE_ALERT_NOTIFICATION,
      GATT_UUIDS.SERVICE_HEART_RATE,
      GATT_UUIDS.SERVICE_PULSE_OXIMETER,
      0xfeef,
      0xfee0,
      0xfee7,
      0xff00,
      0xfff0,
      '6e400001-b5a3-f393-e0a9-e50e24dcca9e',
    ];

    const requestOptions = showAllDevices
      ? { acceptAllDevices: true, optionalServices }
      : {
          filters: [
            { services: [GATT_UUIDS.SERVICE_FEEA] },
            { namePrefix: 'Watch' },
            { namePrefix: 'Band' },
          ],
          optionalServices,
        };

    const device = await bluetooth.requestDevice(requestOptions);
    if (!device.gatt) {
      throw new Error('Selected device does not expose a GATT server.');
    }

    this.device = device;
    device.addEventListener('gattserverdisconnected', () => {
      this.cleanupHandles();
      this.onDisconnected?.();
    });

    const gatt = await device.gatt.connect();
    this.gatt = gatt;

    // 1. Device Information service (0x180A) first so V1/V2 protocol version is known immediately
    const deviceInfo = await this.readDeviceInfoGatt();

    let discoveredServicesSummary = '';
    try {
      if (gatt.getPrimaryServices) {
        const services = await gatt.getPrimaryServices();
        discoveredServicesSummary = services
          .map((s) => (s.uuid ? s.uuid.slice(0, 8).toUpperCase() : '?'))
          .join(', ');
      }
    } catch {
      // Optional depending on browser Web Bluetooth implementation
    }

    // 2. Discover 0xFEEA BLE service (0xFEE1 activity, 0xFEE2 write, 0xFEE3 notify)
    let feeaCharacteristicsSummary = '';
    try {
      const feeaSvc = await gatt.getPrimaryService(GATT_UUIDS.SERVICE_FEEA);
      const chars = await feeaSvc.getCharacteristics();

      feeaCharacteristicsSummary = chars
        .map((c) => {
          const props: string[] = [];
          if (c.properties.read) props.push('R');
          if (c.properties.write) props.push('W');
          if (c.properties.writeWithoutResponse) props.push('WNR');
          if (c.properties.notify) props.push('N');
          return `${c.uuid.slice(0, 8).toUpperCase()}[${props.join(',')}]`;
        })
        .join(' ');

      this.activityChar = chars.find((c) => c.uuid === GATT_UUIDS.CHAR_ACTIVITY) ?? null;
      this.auxReadChar = chars.find((c) => c.uuid === GATT_UUIDS.CHAR_AUX_READ) ?? null;
      this.dataOutChar =
        chars.find((c) => c.uuid === GATT_UUIDS.CHAR_DATA_OUT) ??
        chars.find((c) => c.uuid === GATT_UUIDS.CHAR_DATA_OUT_ALT) ??
        chars.find((c) => c.properties.write || c.properties.writeWithoutResponse) ??
        null;

      const dataInChar =
        chars.find((c) => c.uuid === GATT_UUIDS.CHAR_DATA_IN) ??
        chars.find((c) => c.uuid !== GATT_UUIDS.CHAR_ACTIVITY && c.properties.notify) ??
        null;

      if (dataInChar) {
        try {
          await dataInChar.startNotifications();
          dataInChar.addEventListener('characteristicvaluechanged', (ev: Event) => {
            const target = ev.target as unknown as { value?: DataView };
            if (target?.value) {
              const bytes = new Uint8Array(target.value.buffer, target.value.byteOffset, target.value.byteLength);
              this.handleIncomingFeeaChunk(bytes);
            }
          });
        } catch {
          // Non-fatal: watch may still accept outbound commands
        }
      }

      if (this.activityChar) {
        if (this.activityChar.properties.notify) {
          try {
            await this.activityChar.startNotifications();
            this.activityChar.addEventListener('characteristicvaluechanged', (ev: Event) => {
              const target = ev.target as unknown as { value?: DataView };
              if (target?.value) {
                const bytes = new Uint8Array(target.value.buffer, target.value.byteOffset, target.value.byteLength);
                this.onDataReceived?.(bytesToHex(bytes), 'Activity Telemetry (0xFEE1)');
                this.dispatchParsedHealth(parseFee1Activity(bytes));
              }
            });
          } catch {
            // Non-fatal
          }
        }
      }

      // Subscribe to any additional notify characteristics inside 0xFEEA so auxiliary replies are visible
      for (const ch of chars) {
        if (
          ch.uuid !== dataInChar?.uuid &&
          ch.uuid !== this.activityChar?.uuid &&
          ch.properties.notify
        ) {
          try {
            const shortUuid = ch.uuid.slice(4, 8).toUpperCase();
            await ch.startNotifications();
            ch.addEventListener('characteristicvaluechanged', (ev: Event) => {
              const target = ev.target as unknown as { value?: DataView };
              if (target?.value) {
                const bytes = new Uint8Array(target.value.buffer, target.value.byteOffset, target.value.byteLength);
                this.onDataReceived?.(bytesToHex(bytes), `Aux Notify (0x${shortUuid})`);
              }
            });
          } catch {
            // Non-fatal
          }
        }
      }
    } catch {
      // Allow inspection even if device only exposes standard services
    }

    // 3. Battery service (0x180F)
    let batteryLevel: number | null = null;
    try {
      const battSvc = await gatt.getPrimaryService(GATT_UUIDS.SERVICE_BATTERY);
      const battChar = await battSvc.getCharacteristic(GATT_UUIDS.CHAR_BATTERY_LEVEL);
      this.batteryChar = battChar;
      const val = await battChar.readValue();
      batteryLevel = val.getUint8(0);
      if (battChar.properties.notify) {
        try {
          await battChar.startNotifications();
          battChar.addEventListener('characteristicvaluechanged', (ev: Event) => {
            const target = ev.target as unknown as { value?: DataView };
            if (target?.value) {
              this.onBatteryChanged?.(target.value.getUint8(0));
            }
          });
        } catch {
          // Non-fatal
        }
      }
    } catch {
      // Optional on some watches
    }

    // 4. Optional Immediate Alert (0x1802)
    try {
      const alertSvc = await gatt.getPrimaryService(GATT_UUIDS.SERVICE_IMMEDIATE_ALERT);
      this.alertLevelChar = await alertSvc.getCharacteristic(GATT_UUIDS.CHAR_ALERT_LEVEL);
    } catch {
      // Optional
    }

    // 4b. Optional standard Alert Notification Service (0x1811 / 0x2A46 New Alert)
    try {
      const ansSvc = await gatt.getPrimaryService(GATT_UUIDS.SERVICE_ALERT_NOTIFICATION);
      this.newAlertChar = await ansSvc.getCharacteristic(GATT_UUIDS.CHAR_NEW_ALERT);
    } catch {
      this.newAlertChar = null;
    }

    // 5. Optional standard Heart Rate Service (0x180D)
    try {
      const hrSvc = await gatt.getPrimaryService(GATT_UUIDS.SERVICE_HEART_RATE);
      const hrChar = await hrSvc.getCharacteristic(GATT_UUIDS.CHAR_HEART_RATE_MEASUREMENT);
      if (hrChar.properties.notify) {
        await hrChar.startNotifications();
        hrChar.addEventListener('characteristicvaluechanged', (ev: Event) => {
          const target = ev.target as unknown as { value?: DataView };
          if (target?.value) {
            const bytes = new Uint8Array(target.value.buffer, target.value.byteOffset, target.value.byteLength);
            const bpm = parseStandardHeartRate(bytes);
            if (bpm !== null) {
              this.onHeartRateReceived?.(bpm);
            }
          }
        });
      }
    } catch {
      // Optional on watches that report HR strictly over 0xFEE3
    }

    // 6. Optional standard Pulse Oximeter Service (0x1822)
    try {
      const plxSvc = await gatt.getPrimaryService(GATT_UUIDS.SERVICE_PULSE_OXIMETER);
      const plxUuids = [GATT_UUIDS.CHAR_PLX_CONTINUOUS, GATT_UUIDS.CHAR_PLX_SPOT_CHECK];
      for (const uuid of plxUuids) {
        try {
          const plxChar = await plxSvc.getCharacteristic(uuid);
          if (plxChar.properties.notify) {
            await plxChar.startNotifications();
            plxChar.addEventListener('characteristicvaluechanged', (ev: Event) => {
              const target = ev.target as unknown as { value?: DataView };
              if (target?.value) {
                const bytes = new Uint8Array(target.value.buffer, target.value.byteOffset, target.value.byteLength);
                const spo2 = parseStandardSpo2(bytes);
                if (spo2 !== null) {
                  this.onSpo2Received?.(spo2);
                }
              }
            });
          }
        } catch {
          // Try next characteristic
        }
      }
    } catch {
      // Optional on watches that report SpO2 strictly over 0xFEE3
    }

    return {
      deviceName: device.name || 'BLE Watch',
      deviceId: device.id,
      batteryLevel,
      deviceInfo,
      detectedProtocol: detectProtocolFromManufacturer(deviceInfo.manufacturer),
      isVirtual: false,
      discoveredServicesSummary,
      feeaCharacteristicsSummary,
    };
  }

  async writePacket(
    packet: Uint8Array,
    mtuSize: number,
    writeDelayMs: number,
    preferWriteNoResponse = false
  ): Promise<{ chunks: number; ackHex?: string }> {
    const chunks = chunkPacket(packet, mtuSize);

    if (this.virtual) {
      await new Promise((resolve) => setTimeout(resolve, Math.min(140, writeDelayMs)));
      const cmd = packet[4] ?? 0x00;
      const version: 'v1' | 'v2' = (packet[2] & 0xf0) === 0x10 ? 'v1' : 'v2';

      if (cmd === FEEA_CMD.GET_DEVICE_INFO && packet.length >= 6) {
        const sub = packet[5];
        const encoder = new TextEncoder();
        const text =
          sub === 0x00
            ? version === 'v1'
              ? 'BLE-WATCH-V1'
              : 'BLE-WATCH-V2'
            : sub === 0x01
            ? version === 'v1'
              ? 'FEEA-1.4.2'
              : 'FEEA-2.2.4'
            : '';
        const textBytes = encoder.encode(text);
        const payload = new Uint8Array(1 + textBytes.length);
        payload[0] = sub;
        payload.set(textBytes, 1);
        const responseFrame = framePacket(version, FEEA_CMD.GET_DEVICE_INFO, payload);
        this.dispatchParsedHealth(parseFeeaHealthResponse(responseFrame));
        return { chunks: chunks.length, ackHex: bytesToHex(responseFrame) };
      }

      if (
        cmd === FEEA_CMD.GET_TODAY_ACTIVITY ||
        (cmd >= FEEA_CMD.GET_PAST_ACTIVITY_BASE && cmd <= 0x87) ||
        cmd === FEEA_CMD.GET_ACTIVITY_LEGACY
      ) {
        await new Promise((resolve) => setTimeout(resolve, 140));
        const isPastWithOffset =
          (cmd === FEEA_CMD.GET_TODAY_ACTIVITY ||
            cmd === FEEA_CMD.GET_PAST_ACTIVITY_BASE ||
            cmd === FEEA_CMD.GET_ACTIVITY_LEGACY) &&
          packet.length >= 6 &&
          packet[5] >= 1 &&
          packet[5] <= 6;
        const isSequentialPast =
          cmd >= FEEA_CMD.GET_PAST_ACTIVITY_BASE && cmd <= 0x87 && packet.length === 5;
        const dayOffset = isPastWithOffset
          ? packet[5]
          : isSequentialPast
          ? cmd - FEEA_CMD.GET_TODAY_ACTIVITY
          : 0;

        if (dayOffset === 0) {
          this.virtualSyncCount += 1;
          const bump = this.virtualSyncCount * 145;
          const steps = 7840 + bump;
          const meters = 5820 + Math.round(bump * 0.74);
          const payload = new Uint8Array([
            (steps >> 16) & 0xff,
            (steps >> 8) & 0xff,
            steps & 0xff,
            (meters >> 16) & 0xff,
            (meters >> 8) & 0xff,
            meters & 0xff,
          ]);
          const responseFrame = framePacket(version, FEEA_CMD.GET_TODAY_ACTIVITY, payload);
          this.dispatchParsedHealth(parseFeeaHealthResponse(responseFrame));
          return { chunks: chunks.length, ackHex: bytesToHex(responseFrame) };
        }

        // Simulated 6-day historical flash buffer on the virtual watch
        const pastStepsTable = [0, 6420, 8910, 5340, 7210, 9680, 4180];
        const pastMetersTable = [0, 4815, 6680, 4005, 5410, 7260, 3135];
        const steps = pastStepsTable[dayOffset] ?? 0;
        const meters = pastMetersTable[dayOffset] ?? 0;
        const payload = new Uint8Array([
          dayOffset & 0xff,
          (steps >> 16) & 0xff,
          (steps >> 8) & 0xff,
          steps & 0xff,
          (meters >> 16) & 0xff,
          (meters >> 8) & 0xff,
          meters & 0xff,
        ]);
        const responseFrame = framePacket(version, cmd, payload);
        this.dispatchParsedHealth(parseFeeaHealthResponse(responseFrame));
        return { chunks: chunks.length, ackHex: bytesToHex(responseFrame) };
      }

      if (cmd === FEEA_CMD.MEASURE_BLOOD_PRESSURE) {
        await new Promise((resolve) => setTimeout(resolve, 750));
        this.virtualSyncCount += 1;
        const bpSeries: Array<[number, number]> = [
          [118, 76],
          [122, 79],
          [116, 74],
          [120, 78],
          [114, 73],
          [124, 80],
        ];
        const [sys, dia] = bpSeries[this.virtualSyncCount % bpSeries.length];
        const responseFrame = framePacket(
          version,
          FEEA_CMD.MEASURE_BLOOD_PRESSURE,
          new Uint8Array([sys, dia])
        );
        this.dispatchParsedHealth(parseFeeaHealthResponse(responseFrame));
        return { chunks: chunks.length, ackHex: bytesToHex(responseFrame) };
      }

      if (cmd === FEEA_CMD.MEASURE_HEART_RATE) {
        await new Promise((resolve) => setTimeout(resolve, 750));
        this.virtualSyncCount += 1;
        const hrSeries = [72, 74, 69, 76, 71, 68, 75, 73];
        const bpm = hrSeries[this.virtualSyncCount % hrSeries.length];
        const responseFrame = framePacket(version, FEEA_CMD.MEASURE_HEART_RATE, new Uint8Array([bpm]));
        this.dispatchParsedHealth(parseFeeaHealthResponse(responseFrame));
        return { chunks: chunks.length, ackHex: bytesToHex(responseFrame) };
      }

      if (cmd === FEEA_CMD.MEASURE_SPO2) {
        await new Promise((resolve) => setTimeout(resolve, 750));
        this.virtualSyncCount += 1;
        const spo2Series = [98, 99, 97, 98, 99, 98, 97, 98];
        const spo2 = spo2Series[this.virtualSyncCount % spo2Series.length];
        const responseFrame = framePacket(version, FEEA_CMD.MEASURE_SPO2, new Uint8Array([spo2]));
        this.dispatchParsedHealth(parseFeeaHealthResponse(responseFrame));
        return { chunks: chunks.length, ackHex: bytesToHex(responseFrame) };
      }

      const ack = framePacket(version, cmd, new Uint8Array([0x01]));
      return { chunks: chunks.length, ackHex: bytesToHex(ack) };
    }

    if (!this.gatt?.connected || !this.dataOutChar) {
      throw new Error('Watch is disconnected or 0xFEE2 write characteristic is unavailable.');
    }

    return this.enqueueGattOp(async () => {
      if (!this.gatt?.connected || !this.dataOutChar) {
        throw new Error('Watch is disconnected or 0xFEE2 write characteristic is unavailable.');
      }

      const writeSingleChunk = async (data: Uint8Array): Promise<void> => {
        if (!this.dataOutChar) {
          throw new Error('0xFEE2 write characteristic is unavailable.');
        }
        if (
          preferWriteNoResponse &&
          this.dataOutChar.properties.writeWithoutResponse &&
          this.dataOutChar.writeValueWithoutResponse
        ) {
          try {
            await this.dataOutChar.writeValueWithoutResponse(data);
            return;
          } catch (err) {
            if (this.dataOutChar.properties.write && this.dataOutChar.writeValueWithResponse) {
              await this.dataOutChar.writeValueWithResponse(data);
              return;
            }
            throw err;
          }
        }
        // Prefer write-with-response when supported; fall back to write-without-response if rejected.
        if (this.dataOutChar.properties.write && this.dataOutChar.writeValueWithResponse) {
          try {
            await this.dataOutChar.writeValueWithResponse(data);
            return;
          } catch (err) {
            if (
              this.dataOutChar.properties.writeWithoutResponse &&
              this.dataOutChar.writeValueWithoutResponse
            ) {
              await this.dataOutChar.writeValueWithoutResponse(data);
              return;
            }
            throw err;
          }
        }
        if (this.dataOutChar.properties.write && this.dataOutChar.writeValue) {
          await this.dataOutChar.writeValue(data);
        } else if (
          this.dataOutChar.properties.writeWithoutResponse &&
          this.dataOutChar.writeValueWithoutResponse
        ) {
          await this.dataOutChar.writeValueWithoutResponse(data);
        } else if (this.dataOutChar.writeValue) {
          await this.dataOutChar.writeValue(data);
        }
      };

      // When the browser/OS negotiated a larger ATT MTU (e.g., 247B on Android/Linux/macOS),
      // try sending frames <= 244B in a single write first (matching native BLE writes) and fall
      // back cleanly to mtuSize chunking if the host rejects oversized writes.
      if (chunks.length > 1 && packet.length <= 244) {
        try {
          await writeSingleChunk(packet);
          return { chunks: 1 };
        } catch {
          // Fall back to chunked writes below
        }
      }

      const interChunkDelay = Math.min(writeDelayMs, 20);
      for (let i = 0; i < chunks.length; i += 1) {
        await writeSingleChunk(chunks[i]);
        if (i < chunks.length - 1) {
          await new Promise((resolve) => setTimeout(resolve, interChunkDelay));
        }
      }

      return { chunks: chunks.length };
    });
  }

  async sendStandardNewAlert(payload: Uint8Array): Promise<boolean> {
    if (this.virtual || !this.newAlertChar || !this.gatt?.connected) return false;
    return this.enqueueGattOp(async () => {
      if (!this.newAlertChar || !this.gatt?.connected) return false;
      try {
        if (this.newAlertChar.properties.write && this.newAlertChar.writeValueWithResponse) {
          await this.newAlertChar.writeValueWithResponse(payload);
          return true;
        }
        if (
          this.newAlertChar.properties.writeWithoutResponse &&
          this.newAlertChar.writeValueWithoutResponse
        ) {
          await this.newAlertChar.writeValueWithoutResponse(payload);
          return true;
        }
        if (this.newAlertChar.writeValue) {
          await this.newAlertChar.writeValue(payload);
          return true;
        }
        return false;
      } catch {
        return false;
      }
    });
  }

  async triggerImmediateAlert(): Promise<void> {
    if (this.virtual || !this.alertLevelChar) return;
    return this.enqueueGattOp(async () => {
      if (!this.alertLevelChar || !this.gatt?.connected) return;
      const payload = new Uint8Array([0x02]);
      if (this.alertLevelChar.writeValueWithoutResponse) {
        await this.alertLevelChar.writeValueWithoutResponse(payload);
      } else if (this.alertLevelChar.writeValue) {
        await this.alertLevelChar.writeValue(payload);
      }
    });
  }

  async readDeviceInfoGatt(): Promise<WatchDeviceInfo> {
    const deviceInfo: WatchDeviceInfo = {
      manufacturer: '-',
      model: '-',
      firmware: '-',
      software: '-',
      hardware: '-',
      serial: '-',
    };
    if (this.virtual || !this.gatt?.connected) {
      return deviceInfo;
    }
    return this.enqueueGattOp(async () => {
      if (!this.gatt?.connected) {
        return deviceInfo;
      }
      try {
        const infoSvc = await this.gatt.getPrimaryService(GATT_UUIDS.SERVICE_DEVICE_INFO);
        let availableChars: WebBleCharacteristic[] | null = null;
        try {
          availableChars = await infoSvc.getCharacteristics();
        } catch {
          availableChars = null;
        }
        const readText = async (uuid16: number): Promise<string> => {
          try {
            let ch: WebBleCharacteristic | undefined;
            if (availableChars) {
              const prefix = `0000${uuid16.toString(16).padStart(4, '0')}`;
              ch = availableChars.find((c) => c.uuid.toLowerCase().startsWith(prefix));
              if (!ch) return '-';
            } else {
              ch = await infoSvc.getCharacteristic(uuid16);
            }
            const dv = await ch.readValue();
            return textDecoder.decode(dv).replace(/\0/g, '').trim() || '-';
          } catch {
            return '-';
          }
        };
        deviceInfo.manufacturer = await readText(GATT_UUIDS.CHAR_MANUFACTURER_NAME);
        deviceInfo.model = await readText(GATT_UUIDS.CHAR_MODEL_NUMBER);
        deviceInfo.firmware = await readText(GATT_UUIDS.CHAR_FIRMWARE_REV);
        deviceInfo.software = await readText(GATT_UUIDS.CHAR_SOFTWARE_REV);
        deviceInfo.hardware = await readText(GATT_UUIDS.CHAR_HARDWARE_REV);
        deviceInfo.serial = await readText(GATT_UUIDS.CHAR_SERIAL_NUMBER);
        // Some 0xFEEA watches place firmware revision in 0x2A28 (Software Revision) when 0x2A26 is omitted
        if (deviceInfo.firmware === '-' && deviceInfo.software !== '-') {
          deviceInfo.firmware = deviceInfo.software;
        }
      } catch {
        // Optional on some watches
      }
      return deviceInfo;
    });
  }

  async readBattery(): Promise<number | null> {
    if (this.virtual) {
      return 84;
    }
    if (!this.batteryChar) return null;
    return this.enqueueGattOp(async () => {
      if (!this.batteryChar || !this.gatt?.connected) return null;
      const dv = await this.batteryChar.readValue();
      return dv.getUint8(0);
    });
  }

  async readActivity(): Promise<boolean> {
    if (this.virtual) {
      await new Promise((resolve) => setTimeout(resolve, 180));
      this.virtualSyncCount += 1;
      const bump = this.virtualSyncCount * 145;
      const steps = 7840 + bump;
      const meters = 5820 + Math.round(bump * 0.74);
      const raw = new Uint8Array([
        steps & 0xff,
        (steps >> 8) & 0xff,
        (steps >> 16) & 0xff,
        meters & 0xff,
        (meters >> 8) & 0xff,
        (meters >> 16) & 0xff,
        0x2c,
        0x01,
        0x00,
      ]);
      this.onDataReceived?.(bytesToHex(raw), 'Activity Telemetry (0xFEE1)');
      this.dispatchParsedHealth(parseFee1Activity(raw));
      return true;
    }
    return this.enqueueGattOp(async () => {
      let ok = false;
      if (this.activityChar && this.activityChar.properties.read && this.gatt?.connected) {
        try {
          const dv = await this.activityChar.readValue();
          const bytes = new Uint8Array(dv.buffer, dv.byteOffset, dv.byteLength);
          this.onDataReceived?.(bytesToHex(bytes), 'Activity Telemetry (0xFEE1)');
          this.dispatchParsedHealth(parseFee1Activity(bytes));
          ok = true;
        } catch {
          // Non-fatal
        }
      }
      if (this.auxReadChar && this.auxReadChar.properties.read && this.gatt?.connected) {
        try {
          const dv = await this.auxReadChar.readValue();
          const bytes = new Uint8Array(dv.buffer, dv.byteOffset, dv.byteLength);
          this.onDataReceived?.(bytesToHex(bytes), 'Activity Aux (0xFEE4)');
        } catch {
          // Optional read-only characteristic
        }
      }
      return ok;
    });
  }

  disconnect(): void {
    this.virtual = false;
    if (this.gatt?.connected) {
      this.gatt.disconnect();
    }
    this.cleanupHandles();
  }

  private handleIncomingFeeaChunk(chunk: Uint8Array): void {
    const nowMs = Date.now();
    const bufferFresh = this.rxLastChunkMs > 0 && nowMs - this.rxLastChunkMs <= 1200;
    const midFrameActive =
      bufferFresh && this.rxExpectedLen > 0 && this.rxBuffer.length < this.rxExpectedLen;
    const partialHeaderActive =
      bufferFresh && this.rxBuffer.length > 0 && this.rxExpectedLen === 0 && this.rxBuffer.length < 4;

    const isValidHeaderPrefix = (buf: Uint8Array): boolean => {
      if (buf.length === 0 || buf[0] !== 0xfe) return false;
      if (buf.length >= 2 && buf[1] !== 0xea) return false;
      if (buf.length >= 3) {
        const prefix = buf[2] & 0xf0;
        if (prefix !== 0x10 && prefix !== 0x20) return false;
      }
      return true;
    };

    const appendToBuffer = (data: Uint8Array): void => {
      const merged = new Uint8Array(this.rxBuffer.length + data.length);
      merged.set(this.rxBuffer, 0);
      merged.set(data, this.rxBuffer.length);
      this.rxBuffer = merged;
      this.rxLastChunkMs = nowMs;
    };

    if (midFrameActive) {
      appendToBuffer(chunk);
    } else if (partialHeaderActive) {
      appendToBuffer(chunk);
      if (this.rxBuffer.length < 4) {
        if (!isValidHeaderPrefix(this.rxBuffer)) {
          this.rxBuffer = new Uint8Array(0);
        }
        return;
      }
      const resolvedLen = expectedFrameLength(this.rxBuffer);
      if (resolvedLen > 0) {
        this.rxExpectedLen = resolvedLen;
      } else {
        const raw = this.rxBuffer;
        this.rxBuffer = new Uint8Array(0);
        this.rxExpectedLen = 0;
        this.onDataReceived?.(bytesToHex(raw), describeIncomingFrame(raw));
        this.dispatchParsedHealth(parseFeeaHealthResponse(raw));
        return;
      }
    } else {
      const expLen = expectedFrameLength(chunk);
      if (expLen > 0) {
        this.rxBuffer = chunk;
        this.rxExpectedLen = expLen;
        this.rxLastChunkMs = nowMs;
      } else if (chunk.length < 4 && isValidHeaderPrefix(chunk)) {
        this.rxBuffer = chunk;
        this.rxExpectedLen = 0;
        this.rxLastChunkMs = nowMs;
        return;
      } else {
        this.rxBuffer = new Uint8Array(0);
        this.rxExpectedLen = 0;
        this.onDataReceived?.(bytesToHex(chunk), describeIncomingFrame(chunk));
        this.dispatchParsedHealth(parseFeeaHealthResponse(chunk));
        return;
      }
    }

    while (this.rxExpectedLen > 0 && this.rxBuffer.length >= this.rxExpectedLen) {
      const complete = this.rxBuffer.slice(0, this.rxExpectedLen);
      const remainder = this.rxBuffer.slice(this.rxExpectedLen);
      if (remainder.length === 0) {
        this.rxBuffer = new Uint8Array(0);
        this.rxExpectedLen = 0;
      } else if (remainder.length < 4) {
        if (isValidHeaderPrefix(remainder)) {
          this.rxBuffer = remainder;
          this.rxExpectedLen = 0;
        } else {
          this.rxBuffer = new Uint8Array(0);
          this.rxExpectedLen = 0;
        }
      } else {
        const nextExpLen = expectedFrameLength(remainder);
        if (nextExpLen > 0) {
          this.rxBuffer = remainder;
          this.rxExpectedLen = nextExpLen;
        } else {
          this.rxBuffer = new Uint8Array(0);
          this.rxExpectedLen = 0;
        }
      }

      const detectedVer = detectProtocolFromIncomingFrame(complete);
      if (detectedVer === 'v1' || detectedVer === 'v2') {
        this.onProtocolDetected?.(detectedVer);
      }

      const frameHex = bytesToHex(complete);
      this.onDataReceived?.(frameHex, describeIncomingFrame(complete));
      this.processCompleteFeeaFrame(complete, frameHex);
    }
  }

  private processCompleteFeeaFrame(complete: Uint8Array, frameHex: string): void {
    const parsed = parseFeeaHealthResponse(complete);
    const cmd = complete.length >= 5 ? complete[4] : 0;

    if (this.pendingTodayResolver && cmd === FEEA_CMD.GET_TODAY_ACTIVITY) {
      this.lastToday0x81RawHex = frameHex;
      this.clearTodayActivityWait(true);
    }

    // Fast-skip probes during strategy discovery that return a non-step reply (e.g. 4B 00 00 00 00)
    // or an exact byte-for-byte echo of today's 0x81 reply.
    if (
      this.pendingHistoryDayOffset === 1 &&
      this.detectedHistoryStrategy === null &&
      cmd === this.pendingHistoryCommand &&
      (parsed.type !== 'activity' ||
        (this.lastToday0x81RawHex.length > 0 && frameHex === this.lastToday0x81RawHex))
    ) {
      this.clearHistoryProbe(false);
      return;
    }

    this.dispatchParsedHealth(parsed);
  }

  private dispatchParsedHealth(parsed: ReturnType<typeof parseFeeaHealthResponse>): void {
    if (parsed.type === 'activity') {
      let resolvedDayOffset = parsed.dayOffset;

      const isActivityCmd = (cmd: number): boolean =>
        cmd === FEEA_CMD.GET_TODAY_ACTIVITY ||
        cmd === FEEA_CMD.GET_ACTIVITY_LEGACY ||
        (cmd >= FEEA_CMD.GET_PAST_ACTIVITY_BASE && cmd <= 0x87);

      // During strategy discovery, never latch on an all-zero response or an explicit today echo
      if (
        this.pendingHistoryDayOffset === 1 &&
        this.detectedHistoryStrategy === null &&
        isActivityCmd(parsed.sourceCommand)
      ) {
        if (parsed.steps === 0 && parsed.distanceMeters === 0) {
          this.clearHistoryProbe(false);
          return;
        }
        if (
          parsed.hasExplicitDayOffset &&
          parsed.dayOffset === 0 &&
          this.lastTodaySteps > 0 &&
          parsed.steps === this.lastTodaySteps &&
          parsed.distanceMeters === this.lastTodayDistance
        ) {
          this.clearHistoryProbe(false);
          return;
        }
      }

      if (
        this.pendingHistoryDayOffset > 0 &&
        !parsed.hasExplicitDayOffset &&
        (parsed.sourceCommand === this.pendingHistoryCommand ||
          (isActivityCmd(parsed.sourceCommand) && isActivityCmd(this.pendingHistoryCommand)))
      ) {
        // Guard against watches that ignore the trailing dayOffset byte on 0x81 and echo today's exact total
        if (
          parsed.sourceCommand === FEEA_CMD.GET_TODAY_ACTIVITY &&
          this.pendingHistoryDayOffset === 1 &&
          this.detectedHistoryStrategy === null &&
          this.lastTodaySteps > 0 &&
          parsed.steps === this.lastTodaySteps &&
          parsed.distanceMeters === this.lastTodayDistance
        ) {
          this.clearHistoryProbe(false);
          return;
        }
        resolvedDayOffset = this.pendingHistoryDayOffset;
      }

      if (resolvedDayOffset === 0 && (parsed.steps > 0 || this.lastTodaySteps < 0)) {
        this.lastTodaySteps = parsed.steps;
        this.lastTodayDistance = parsed.distanceMeters;
        if (
          this.pendingTodayResolver &&
          (parsed.sourceCommand === FEEA_CMD.GET_TODAY_ACTIVITY ||
            parsed.sourceCommand === FEEA_CMD.GET_ACTIVITY_LEGACY)
        ) {
          this.clearTodayActivityWait(true);
        }
      }

      this.onActivityDataReceived?.(resolvedDayOffset, parsed.steps, parsed.distanceMeters);

      if (this.pendingHistoryDayOffset > 0 && resolvedDayOffset === this.pendingHistoryDayOffset) {
        this.clearHistoryProbe(true);
      }
    } else if (parsed.type === 'heartRate') {
      this.onHeartRateReceived?.(parsed.heartRateBpm);
    } else if (parsed.type === 'spo2') {
      // Ignore 0x82 short responses while actively probing past-day step history (0x82 = yesterday)
      if (
        parsed.sourceCommand === FEEA_CMD.GET_PAST_ACTIVITY_BASE &&
        this.pendingHistoryCommand === FEEA_CMD.GET_PAST_ACTIVITY_BASE
      ) {
        return;
      }
      this.onSpo2Received?.(parsed.spo2Percent);
    } else if (parsed.type === 'bloodPressure') {
      this.onBloodPressureReceived?.(parsed.systolicMmHg, parsed.diastolicMmHg);
    } else if (parsed.type === 'battery' && parsed.batteryPercent >= 0) {
      this.onBatteryChanged?.(parsed.batteryPercent);
    } else if (parsed.type === 'watchAction' && parsed.watchActionCode >= 0) {
      this.onWatchActionReceived?.(parsed.watchActionCode);
    } else if (parsed.type === 'deviceInfo' && parsed.deviceInfoField && parsed.deviceInfoValue) {
      this.onDeviceInfoReceived?.({ [parsed.deviceInfoField]: parsed.deviceInfoValue });
    }
  }

  private cleanupHandles(): void {
    this.clearTodayActivityWait(false);
    this.clearHistoryProbe(false);
    this.detectedHistoryStrategy = null;
    this.lastTodaySteps = -1;
    this.lastTodayDistance = -1;
    this.lastToday0x81RawHex = '';
    this.device = null;
    this.gatt = null;
    this.activityChar = null;
    this.auxReadChar = null;
    this.dataOutChar = null;
    this.batteryChar = null;
    this.alertLevelChar = null;
    this.newAlertChar = null;
    this.rxBuffer = new Uint8Array(0);
    this.rxExpectedLen = 0;
    this.rxLastChunkMs = 0;
  }
}
