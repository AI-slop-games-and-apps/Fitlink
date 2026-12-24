export type ProtocolVersion = 'unknown' | 'v1' | 'v2';
export type ProtocolPreference = 'auto' | 'v2' | 'v1';
export type HistoryStepStrategy =
  | 'feea_81_offset'
  | 'feea_82_sequential'
  | 'feea_82_offset'
  | 'feea_09_offset';

export const HISTORY_STEP_STRATEGIES: HistoryStepStrategy[] = [
  'feea_81_offset',
  'feea_82_sequential',
  'feea_82_offset',
  'feea_09_offset',
];

export type NotificationFormat =
  | 'standard'
  | 'generic_80'
  | 'high_bit_icon'
  | 'v1_frame_standard'
  | 'legacy_64_standard'
  | 'legacy_64_generic_80';

export interface NotificationFormatOption {
  id: NotificationFormat;
  label: string;
  description: string;
}

export const NOTIFICATION_FORMAT_OPTIONS: NotificationFormatOption[] = [
  { id: 'standard', label: '1. Verified 0x41 Standard', description: 'FE EA 20 LL 41 [icon] Title:Body' },
  { id: 'generic_80', label: '2. Verified 0x41 Generic (0x80)', description: 'FE EA 20 LL 41 80 Title:Body' },
  { id: 'high_bit_icon', label: '3. 0x41 High-Bit Icon', description: 'FE EA 20 LL 41 [icon|0x80] Title:Body' },
  { id: 'v1_frame_standard', label: '4. 0x41 V1 Frame', description: 'FE EA 10 LL 41 [icon] Title:Body' },
  { id: 'legacy_64_standard', label: '5. Legacy 0x64 Standard', description: 'FE EA 20 LL 64 [icon] Title:Body' },
  { id: 'legacy_64_generic_80', label: '6. Legacy 0x64 Generic (0x80)', description: 'FE EA 20 LL 64 80 Title:Body' },
];

export interface WatchAppPreset {
  id: number;
  key: string;
  label: string;
}

export const WATCH_APP_PRESETS: WatchAppPreset[] = [
  { id: 0x80, key: 'other_all', label: 'Generic / All Apps' },
  { id: 0x00, key: 'call', label: 'Incoming Call' },
  { id: 0x01, key: 'sms', label: 'SMS' },
  { id: 0x06, key: 'whatsapp', label: 'WhatsApp' },
  { id: 0x0c, key: 'telegram', label: 'Telegram' },
  { id: 0x0b, key: 'gmail', label: 'Gmail' },
  { id: 0x0e, key: 'calendar', label: 'Calendar' },
  { id: 0x0d, key: 'slack', label: 'Slack' },
  { id: 0x08, key: 'instagram', label: 'Instagram' },
  { id: 0x0f, key: 'generic', label: 'Other Icon (0x0F)' },
];

export const GATT_UUIDS = {
  SERVICE_FEEA: '0000feea-0000-1000-8000-00805f9b34fb',
  CHAR_ACTIVITY: '0000fee1-0000-1000-8000-00805f9b34fb',
  CHAR_DATA_OUT: '0000fee2-0000-1000-8000-00805f9b34fb',
  CHAR_DATA_IN: '0000fee3-0000-1000-8000-00805f9b34fb',
  CHAR_AUX_READ: '0000fee4-0000-1000-8000-00805f9b34fb',
  CHAR_DATA_OUT_ALT: '0000fee5-0000-1000-8000-00805f9b34fb',
  SERVICE_BATTERY: 0x180f,
  CHAR_BATTERY_LEVEL: 0x2a19,
  SERVICE_DEVICE_INFO: 0x180a,
  CHAR_MANUFACTURER_NAME: 0x2a29,
  CHAR_MODEL_NUMBER: 0x2a24,
  CHAR_SERIAL_NUMBER: 0x2a25,
  CHAR_FIRMWARE_REV: 0x2a26,
  CHAR_HARDWARE_REV: 0x2a27,
  CHAR_SOFTWARE_REV: 0x2a28,
  SERVICE_IMMEDIATE_ALERT: 0x1802,
  CHAR_ALERT_LEVEL: 0x2a06,
  SERVICE_ALERT_NOTIFICATION: 0x1811,
  CHAR_NEW_ALERT: 0x2a46,
  SERVICE_HEART_RATE: 0x180d,
  CHAR_HEART_RATE_MEASUREMENT: 0x2a37,
  SERVICE_PULSE_OXIMETER: 0x1822,
  CHAR_PLX_SPOT_CHECK: 0x2a5e,
  CHAR_PLX_CONTINUOUS: 0x2a5f,
} as const;

export const FEEA_CMD = {
  SET_ALARMS: 0x11,
  GET_ALARMS: 0x21,
  SET_TIME_FORMAT: 0x27,
  GET_TIME_FORMAT: 0x37,
  SET_TIME: 0x31,
  PUSH_NOTIFICATION: 0x41, // Verified 0xFEEA V2 notification push: FE EA 20 <len> 41 <icon> <Title:Body>
  GET_DEVICE_INFO: 0x5a, // Verified 0xFEEA device info query: 5A 00 (manufacturer/protocol), 5A 01 (firmware)
  FIND_WATCH: 0x61,
  PUSH_NOTIFICATION_LEGACY: 0x64,
  WATCH_CONTROL: 0x67, // Watch-to-phone control actions (e.g., 0x03 = Reject / Cut Call)
  MEASURE_BLOOD_PRESSURE: 0x69, // 0x69 start / 0x6A stop single Blood Pressure
  STOP_BLOOD_PRESSURE: 0x6a,
  MEASURE_SPO2: 0x6b, // 0x6B start / 0x6C stop SpO2
  STOP_SPO2: 0x6c,
  MEASURE_HEART_RATE: 0x6d, // 0x6D start / 0x6E stop single Heart Rate
  STOP_HEART_RATE: 0x6e,
  GET_ACTIVITY_LEGACY: 0x09, // Legacy activity steps/distance command
  GET_TODAY_ACTIVITY: 0x81, // Empty-payload get request for today's steps & distance (or + 1B dayOffset)
  GET_PAST_ACTIVITY_BASE: 0x82, // Dedicated past-day opcodes (0x82=yesterday .. 0x87=6d ago, or 0x82 + dayOffset)
  WORKOUT: 0xb2, // sub-cmd: 0x00 list req, 0x01 list resp
  ADVANCED: 0xb9, // sub-commands follow get = set + 0x10
} as const;

export const FEEA_DEVICE_INFO_SUBCMD = {
  MANUFACTURER: 0x00, // FE EA 20 06 5A 00 -> FE EA 20 LL 5A 00 <ASCII>
  FIRMWARE: 0x01,     // FE EA 20 06 5A 01 -> FE EA 20 LL 5A 01 <ASCII>
} as const;

export const FEEA_WATCH_ACTION = {
  REJECT_CALL: 0x03, // Verified watch-to-phone payload: FE EA 20 06 67 03
} as const;

export const FEEA_SUBCMD = {
  WORKOUT_LIST_REQ: 0x00,
  WORKOUT_LIST_RESP: 0x01,
  ADV_ECARD: 0x12,
} as const;

export interface ParsedHealthPacket {
  type: 'none' | 'activity' | 'heartRate' | 'spo2' | 'bloodPressure' | 'battery' | 'watchAction' | 'deviceInfo';
  dayOffset: number;
  hasExplicitDayOffset: boolean;
  sourceCommand: number;
  steps: number;
  distanceMeters: number;
  heartRateBpm: number;
  spo2Percent: number;
  systolicMmHg: number;
  diastolicMmHg: number;
  batteryPercent: number;
  watchActionCode: number;
  deviceInfoField: 'manufacturer' | 'firmware' | '';
  deviceInfoValue: string;
}

export function detectProtocolFromManufacturer(manufacturer: string): ProtocolVersion {
  const upper = manufacturer.trim().toUpperCase();
  if (!upper || upper === '-') return 'unknown';
  if (upper.endsWith('-V2') || upper.includes('V2')) return 'v2';
  return 'v1';
}

export function detectProtocolFromIncomingFrame(frame: Uint8Array): ProtocolVersion {
  if (frame.length < 4 || frame[0] !== 0xfe || frame[1] !== 0xea) return 'unknown';
  const prefix = frame[2] & 0xf0;
  if (prefix === 0x10) return 'v1';
  if (prefix === 0x20) return 'v2';
  return 'unknown';
}

export function maxPacketBytes(version: 'v1' | 'v2', firmwareRevision = ''): number {
  // V2 uses MTU-chunked variable-length packets (up to 12-bit 4095-byte frame limit).
  // V1 (non-MTU fixed-size mode) uses 256-byte packets for firmware >= 1.6.5, and 64 otherwise.
  if (version !== 'v1') return 4095;
  const match = firmwareRevision.match(/(\d+)\.(\d+)(?:\.(\d+))?/);
  if (match) {
    const major = Number.parseInt(match[1], 10);
    const minor = Number.parseInt(match[2], 10);
    const patch = match[3] ? Number.parseInt(match[3], 10) : 0;
    if (major > 1 || (major === 1 && (minor > 6 || (minor === 6 && patch >= 5)))) {
      return 256;
    }
  }
  return 64;
}

export function maxNotificationTextBytes(version: 'v1' | 'v2', firmwareRevision = ''): number {
  // Notification frame overhead = 5 (header + size + cmd) + 1 (iconId) = 6 bytes
  const limit = maxPacketBytes(version, firmwareRevision);
  return Math.max(16, Math.min(128, limit - 6));
}

export function getCommandForSet(setCommand: number): number {
  return (setCommand + 0x10) & 0xff;
}

export function expectedFrameLength(chunk: Uint8Array): number {
  if (chunk.length < 4 || chunk[0] !== 0xfe || chunk[1] !== 0xea) return -1;
  const prefix = chunk[2] & 0xf0;
  if (prefix === 0x10 || prefix === 0x20) {
    const len = ((chunk[2] & 0x0f) << 8) | chunk[3];
    return len >= 5 && len <= 4095 ? len : -1;
  }
  return -1;
}

export function describeIncomingFrame(frame: Uint8Array): string {
  if (frame.length < 5 || frame[0] !== 0xfe || frame[1] !== 0xea) {
    return 'Watch Response';
  }
  const cmd = frame[4];
  const hexCmd = `0x${cmd.toString(16).padStart(2, '0').toUpperCase()}`;
  if (cmd === FEEA_CMD.PUSH_NOTIFICATION) return `Notification ACK (${hexCmd})`;
  if (cmd === FEEA_CMD.GET_DEVICE_INFO) {
    if (frame.length >= 6 && frame[5] === FEEA_DEVICE_INFO_SUBCMD.MANUFACTURER) {
      return `Device Info · Manufacturer (${hexCmd} 00)`;
    }
    if (frame.length >= 6 && frame[5] === FEEA_DEVICE_INFO_SUBCMD.FIRMWARE) {
      return `Device Info · Firmware (${hexCmd} 01)`;
    }
    if (frame.length >= 6) {
      const sub = frame[5].toString(16).padStart(2, '0').toUpperCase();
      return `Device Info (${hexCmd} ${sub})`;
    }
    return `Device Info (${hexCmd})`;
  }
  if (cmd === FEEA_CMD.GET_TIME_FORMAT) return `Time Format (${hexCmd})`;
  if (cmd === FEEA_CMD.GET_ALARMS) return `Alarms (${hexCmd})`;
  if (cmd === FEEA_CMD.WATCH_CONTROL) {
    if (frame.length >= 6 && frame[5] === FEEA_WATCH_ACTION.REJECT_CALL) {
      return `Reject Call (${hexCmd} 03)`;
    }
    if (frame.length >= 6) {
      const sub = frame[5].toString(16).padStart(2, '0').toUpperCase();
      return `Watch Control (${hexCmd} ${sub})`;
    }
    return `Watch Control (${hexCmd})`;
  }
  if (cmd === FEEA_CMD.MEASURE_BLOOD_PRESSURE || cmd === FEEA_CMD.STOP_BLOOD_PRESSURE)
    return `Blood Pressure (${hexCmd})`;
  if (cmd === FEEA_CMD.MEASURE_SPO2 || cmd === FEEA_CMD.STOP_SPO2) return `SpO2 (${hexCmd})`;
  if (
    cmd === FEEA_CMD.MEASURE_HEART_RATE ||
    cmd === FEEA_CMD.STOP_HEART_RATE ||
    cmd === 0x6f ||
    cmd === 0x68
  )
    return `Heart Rate (${hexCmd})`;
  if (cmd === FEEA_CMD.GET_TODAY_ACTIVITY) return `Steps & Distance (${hexCmd})`;
  if (cmd >= FEEA_CMD.GET_PAST_ACTIVITY_BASE && cmd <= 0x87 && frame.length >= 8) {
    return `Past Steps (${hexCmd})`;
  }
  if (cmd === FEEA_CMD.GET_ACTIVITY_LEGACY && frame.length >= 8) {
    return `Activity History (${hexCmd})`;
  }
  if (cmd === FEEA_CMD.WORKOUT && frame.length >= 6) {
    const sub = frame[5].toString(16).padStart(2, '0').toUpperCase();
    return `Workout (${hexCmd} ${sub})`;
  }
  if (cmd === FEEA_CMD.ADVANCED && frame.length >= 6) {
    const sub = frame[5].toString(16).padStart(2, '0').toUpperCase();
    return `Advanced (${hexCmd} ${sub})`;
  }
  return `Watch Response (${hexCmd})`;
}

export function resolveProtocolVersion(
  detected: ProtocolVersion,
  pref: ProtocolPreference
): 'v1' | 'v2' {
  if (pref === 'v1') return 'v1';
  if (pref === 'v2') return 'v2';
  return detected === 'v1' ? 'v1' : 'v2';
}

export function formatProtocolLabel(version: ProtocolVersion): string {
  if (version === 'v1') return 'FEEA V1';
  if (version === 'v2') return 'FEEA V2';
  return 'Auto (V2 default)';
}

export function framePacket(
  version: 'v1' | 'v2',
  command: number,
  payload: Uint8Array
): Uint8Array {
  // Verified 0xFEEA wire format:
  //   V1: [0xFE] [0xEA] [0x10 + size_hi] [size_lo] [cmd] [payload...]
  //   V2: [0xFE] [0xEA] [0x20 + size_hi] [size_lo] [cmd] [payload...]
  // Total size includes UUID (2), size (2), command (1), and payload (N) => min 5 bytes.
  const totalLen = Math.min(4095, 5 + payload.length);
  const prefix = version === 'v1' ? 0x10 : 0x20;
  const out = new Uint8Array(totalLen);
  out[0] = 0xfe;
  out[1] = 0xea;
  out[2] = (prefix + ((totalLen >> 8) & 0x0f)) & 0xff;
  out[3] = totalLen & 0xff;
  out[4] = command & 0xff;
  out.set(payload, 5);
  return out;
}

export function encodeGetCommand(version: 'v1' | 'v2', getCommand: number): Uint8Array {
  // Get requests carry no payload (size = 5); watch responds with same cmd + payload.
  return framePacket(version, getCommand, new Uint8Array(0));
}

export function encodeSubCommand(
  version: 'v1' | 'v2',
  command: number,
  subPayload: Uint8Array
): Uint8Array {
  return framePacket(version, command, subPayload);
}

export function encodeSyncTime(
  version: 'v1' | 'v2',
  date: Date,
  utcOffsetMinutes: number
): Uint8Array {
  // Verified 0x31 payload (5 bytes, totalLen = 10): [epochSec BE (4B)] [tzHours int8 (1B)]
  const tzHours = Math.max(-12, Math.min(14, Math.trunc(utcOffsetMinutes / 60)));
  const remainderMinutes = utcOffsetMinutes - tzHours * 60;
  const adjustedEpoch = Math.max(0, Math.floor(date.getTime() / 1000) + remainderMinutes * 60) >>> 0;

  const payload = new Uint8Array(5);
  payload[0] = (adjustedEpoch >>> 24) & 0xff;
  payload[1] = (adjustedEpoch >>> 16) & 0xff;
  payload[2] = (adjustedEpoch >>> 8) & 0xff;
  payload[3] = adjustedEpoch & 0xff;
  payload[4] = tzHours & 0xff;

  return framePacket(version, FEEA_CMD.SET_TIME, payload);
}

export function encodeTimeFormat(version: 'v1' | 'v2', use24Hour: boolean): Uint8Array {
  return framePacket(version, FEEA_CMD.SET_TIME_FORMAT, new Uint8Array([use24Hour ? 0x01 : 0x00]));
}

const textEncoder = new TextEncoder();

export function formatNotificationText(title: string, body: string): string {
  const t = title.trim();
  const b = body.trim();
  if (t && b) return `${t}:${b}`;
  return t || b;
}

export function truncateUtf8(input: string, maxBytes: number): Uint8Array {
  const bytes = textEncoder.encode(input);
  if (bytes.length <= maxBytes) return bytes;
  let len = maxBytes;
  while (len > 0 && (bytes[len] & 0xc0) === 0x80) {
    len -= 1;
  }
  return bytes.slice(0, len);
}

function concatBytes(...parts: Array<Uint8Array | number[]>): Uint8Array {
  const total = parts.reduce((sum, p) => sum + p.length, 0);
  const out = new Uint8Array(total);
  let offset = 0;
  for (const part of parts) {
    out.set(part, offset);
    offset += part.length;
  }
  return out;
}

export function getNotificationMetrics(
  title: string,
  body: string,
  mtuSize: number,
  _format: NotificationFormat = 'standard',
  maxUtf8Bytes = 128
): { utf8Bytes: number; truncatedBytes: number; maxBytes: number; chunks: number } {
  const formatted = formatNotificationText(title, body);
  const fullBytes = textEncoder.encode(formatted).length;
  const safeMax = Math.max(16, Math.min(238, maxUtf8Bytes));
  const capped = Math.min(safeMax, fullBytes);
  const frameSize = 6 + capped;
  const safeMtu = Math.max(20, mtuSize);
  return {
    utf8Bytes: fullBytes,
    truncatedBytes: capped,
    maxBytes: safeMax,
    chunks: Math.max(1, Math.ceil(frameSize / safeMtu)),
  };
}

export function encodeNotification(
  version: 'v1' | 'v2',
  iconId: number,
  title: string,
  body: string,
  maxUtf8Bytes = 128,
  format: NotificationFormat = 'standard'
): Uint8Array {
  const clampedMax = Math.max(16, Math.min(238, maxUtf8Bytes));
  const wireIcon = iconId & 0xff;
  const highBitIcon = (wireIcon | 0x80) & 0xff;
  const formatted = formatNotificationText(title, body);
  const textBytes = truncateUtf8(formatted, clampedMax);

  switch (format) {
    case 'generic_80':
      return framePacket(version, FEEA_CMD.PUSH_NOTIFICATION, concatBytes([0x80], textBytes));
    case 'high_bit_icon':
      return framePacket(version, FEEA_CMD.PUSH_NOTIFICATION, concatBytes([highBitIcon], textBytes));
    case 'v1_frame_standard':
      return framePacket('v1', FEEA_CMD.PUSH_NOTIFICATION, concatBytes([wireIcon], textBytes));
    case 'legacy_64_standard':
      return framePacket(version, FEEA_CMD.PUSH_NOTIFICATION_LEGACY, concatBytes([wireIcon], textBytes));
    case 'legacy_64_generic_80':
      return framePacket(version, FEEA_CMD.PUSH_NOTIFICATION_LEGACY, concatBytes([0x80], textBytes));
    case 'standard':
    default:
      return framePacket(version, FEEA_CMD.PUSH_NOTIFICATION, concatBytes([wireIcon], textBytes));
  }
}

export function encodeStandardNewAlert(
  iconId: number,
  title: string,
  body: string
): Uint8Array {
  // Standard Bluetooth SIG Alert Notification Service (0x1811 / 0x2A46 New Alert):
  // [Category ID (1B)] [Number of New Alerts (1B)] [UTF-8 Text <= 18 bytes]
  let categoryId = 0x00; // Simple Alert
  if (iconId === 0x00) categoryId = 0x03; // Call
  else if (iconId === 0x01) categoryId = 0x05; // SMS / MMS
  else if (iconId === 0x0b) categoryId = 0x01; // Email
  else if (iconId === 0x0e) categoryId = 0x07; // Schedule

  const text = formatNotificationText(title, body) || 'Alert';
  const textBytes = truncateUtf8(text, 18);
  const out = new Uint8Array(2 + textBytes.length);
  out[0] = categoryId;
  out[1] = 0x01;
  out.set(textBytes, 2);
  return out;
}

export function encodeFindWatch(version: 'v1' | 'v2'): Uint8Array {
  // Verified 0x61 Find Watch frame uses an empty payload (totalLen = 5)
  return encodeGetCommand(version, FEEA_CMD.FIND_WATCH);
}

export function encodeGetDeviceInfo(version: 'v1' | 'v2', subCmd: number): Uint8Array {
  // Verified 0x5A device info query: FE EA 20 06 5A 00 (manufacturer/protocol), 5A 01 (firmware)
  return framePacket(version, FEEA_CMD.GET_DEVICE_INFO, new Uint8Array([subCmd & 0xff]));
}

export function encodeGetTodayActivity(version: 'v1' | 'v2'): Uint8Array {
  // Empty-payload get request for today's steps & distance: FE EA 10/20 05 81
  return encodeGetCommand(version, FEEA_CMD.GET_TODAY_ACTIVITY);
}

export function encodeGetHistoryActivity(
  version: 'v1' | 'v2',
  dayOffset: number,
  strategy: HistoryStepStrategy = 'feea_81_offset'
): Uint8Array {
  const clampedDay = Math.max(1, Math.min(6, Math.trunc(dayOffset)));
  switch (strategy) {
    case 'feea_82_sequential':
      // Sequential day opcodes: 0x82 (yesterday), 0x83 (2d ago) .. 0x87 (6d ago)
      return encodeGetCommand(version, (FEEA_CMD.GET_TODAY_ACTIVITY + clampedDay) & 0xff);
    case 'feea_82_offset':
      // Dedicated past-activity opcode with 1-byte day offset: FE EA 10/20 06 82 <dayOffset>
      return framePacket(version, FEEA_CMD.GET_PAST_ACTIVITY_BASE, new Uint8Array([clampedDay]));
    case 'feea_09_offset':
      // Legacy activity opcode with 1-byte day offset: FE EA 10/20 06 09 <dayOffset>
      return framePacket(version, FEEA_CMD.GET_ACTIVITY_LEGACY, new Uint8Array([clampedDay]));
    case 'feea_81_offset':
    default:
      // Standard 0x81 activity opcode with 1-byte day offset: FE EA 10/20 06 81 <dayOffset>
      return framePacket(version, FEEA_CMD.GET_TODAY_ACTIVITY, new Uint8Array([clampedDay]));
  }
}

export function historyStrategyCommandLabel(
  dayOffset: number,
  strategy: HistoryStepStrategy
): string {
  const clampedDay = Math.max(1, Math.min(6, Math.trunc(dayOffset)));
  const dayText = clampedDay === 1 ? 'Yesterday' : `${clampedDay}d ago`;
  switch (strategy) {
    case 'feea_82_sequential': {
      const cmdHex = (FEEA_CMD.GET_TODAY_ACTIVITY + clampedDay)
        .toString(16)
        .padStart(2, '0')
        .toUpperCase();
      return `Get Steps · ${dayText} (0x${cmdHex})`;
    }
    case 'feea_82_offset':
      return `Get Steps · ${dayText} (0x82 0${clampedDay})`;
    case 'feea_09_offset':
      return `Get Steps · ${dayText} (0x09 0${clampedDay})`;
    case 'feea_81_offset':
    default:
      return `Get Steps · ${dayText} (0x81 0${clampedDay})`;
  }
}

export function encodeMeasureBloodPressure(version: 'v1' | 'v2'): Uint8Array {
  // Verified 0xFEEA Blood Pressure (BP) trigger: FE EA 10/20 06 69 00
  return framePacket(version, FEEA_CMD.MEASURE_BLOOD_PRESSURE, new Uint8Array([0x00]));
}

export function encodeMeasureHeartRate(version: 'v1' | 'v2'): Uint8Array {
  // Single Heart Rate trigger matching 0x69 BP / 0x6B SpO2 convention: FE EA 10/20 06 6D 00
  return framePacket(version, FEEA_CMD.MEASURE_HEART_RATE, new Uint8Array([0x00]));
}

export function encodeMeasureSpo2(version: 'v1' | 'v2'): Uint8Array {
  // Verified 0xFEEA Blood Oxygen (SpO2) trigger: FE EA 10/20 06 6B 00
  return framePacket(version, FEEA_CMD.MEASURE_SPO2, new Uint8Array([0x00]));
}

export function encodeWorkoutListRequest(version: 'v1' | 'v2'): Uint8Array {
  // Workout list request: 0xB2 00 (watch responds with 0xB2 01 + list)
  return encodeSubCommand(version, FEEA_CMD.WORKOUT, new Uint8Array([FEEA_SUBCMD.WORKOUT_LIST_REQ]));
}

function readUint24BE(buf: Uint8Array, offset: number): number {
  return (buf[offset] << 16) | (buf[offset + 1] << 8) | buf[offset + 2];
}

function readUint24LE(buf: Uint8Array, offset: number): number {
  return buf[offset] | (buf[offset + 1] << 8) | (buf[offset + 2] << 16);
}

function decodeStepsAndDistance(
  buf: Uint8Array,
  offset: number
): { steps: number; distanceMeters: number } | null {
  if (buf.length < offset + 3) return null;
  const stepsBE = readUint24BE(buf, offset);
  const stepsLE = readUint24LE(buf, offset);
  const beOk = stepsBE >= 0 && stepsBE <= 200_000;
  const leOk = stepsLE >= 0 && stepsLE <= 200_000;

  let useBE = true;
  if (beOk && !leOk) {
    useBE = true;
  } else if (leOk && !beOk) {
    useBE = false;
  } else if (!beOk && !leOk) {
    return null;
  } else {
    let decided = false;
    if (buf.length >= offset + 6) {
      const distBE = readUint24BE(buf, offset + 3);
      const distLE = readUint24LE(buf, offset + 3);
      const beDistOk = distBE >= 0 && distBE <= 250_000;
      const leDistOk = distLE >= 0 && distLE <= 250_000;
      if (leDistOk && !beDistOk) {
        useBE = false;
        decided = true;
      } else if (beDistOk && !leDistOk) {
        useBE = true;
        decided = true;
      }
    }
    if (!decided && stepsLE !== stepsBE) {
      useBE = stepsBE < stepsLE;
    }
  }

  const steps = useBE ? stepsBE : stepsLE;
  let distanceMeters = Math.round(steps * 0.75);
  if (buf.length >= offset + 6) {
    const dist = useBE ? readUint24BE(buf, offset + 3) : readUint24LE(buf, offset + 3);
    if (dist >= 0 && dist <= 250_000) {
      distanceMeters = dist === 0 && steps > 0 ? Math.round(steps * 0.75) : dist;
    }
  } else if (buf.length >= offset + 5) {
    const dist16 = useBE
      ? (buf[offset + 3] << 8) | buf[offset + 4]
      : buf[offset + 3] | (buf[offset + 4] << 8);
    distanceMeters = dist16 === 0 && steps > 0 ? Math.round(steps * 0.75) : dist16;
  }

  return { steps, distanceMeters };
}

function isPlausibleActivityPair(steps: number, distanceMeters: number): boolean {
  if (steps < 0 || steps > 200_000 || distanceMeters < 0 || distanceMeters > 250_000) {
    return false;
  }
  if (steps === 0) {
    return distanceMeters === 0;
  }
  if (distanceMeters === 0) {
    return true;
  }
  const stride = distanceMeters / steps;
  return stride >= 0.25 && stride <= 2.5;
}

export function parseFee1Activity(value: Uint8Array): ParsedHealthPacket {
  const empty: ParsedHealthPacket = {
    type: 'none',
    dayOffset: 0,
    hasExplicitDayOffset: false,
    sourceCommand: 0,
    steps: 0,
    distanceMeters: 0,
    heartRateBpm: 0,
    spo2Percent: 0,
    systolicMmHg: 0,
    diastolicMmHg: 0,
    batteryPercent: -1,
    watchActionCode: -1,
    deviceInfoField: '',
    deviceInfoValue: '',
  };
  if (value.length === 0) return empty;
  if (value.length >= 6 && value[0] === 0xfe && value[1] === 0xea) {
    return parseFeeaHealthResponse(value);
  }
  const decoded = decodeStepsAndDistance(value, 0);
  if (decoded) {
    return {
      ...empty,
      type: 'activity',
      dayOffset: 0,
      hasExplicitDayOffset: true,
      steps: decoded.steps,
      distanceMeters: decoded.distanceMeters,
    };
  }
  return empty;
}

const utf8Decoder = new TextDecoder('utf-8');

export function parseFeeaHealthResponse(frame: Uint8Array): ParsedHealthPacket {
  const empty: ParsedHealthPacket = {
    type: 'none',
    dayOffset: 0,
    hasExplicitDayOffset: false,
    sourceCommand: 0,
    steps: 0,
    distanceMeters: 0,
    heartRateBpm: 0,
    spo2Percent: 0,
    systolicMmHg: 0,
    diastolicMmHg: 0,
    batteryPercent: -1,
    watchActionCode: -1,
    deviceInfoField: '',
    deviceInfoValue: '',
  };
  if (frame.length < 6 || frame[0] !== 0xfe || frame[1] !== 0xea) {
    return empty;
  }

  const cmd = frame[4];
  const payload = frame.subarray(5);

  if (cmd === FEEA_CMD.GET_DEVICE_INFO && payload.length >= 2) {
    const sub = payload[0];
    const text = utf8Decoder.decode(payload.subarray(1)).replace(/\0/g, '').trim();
    if (text.length > 0 && /^[\x20-\x7e]+$/.test(text)) {
      if (sub === FEEA_DEVICE_INFO_SUBCMD.MANUFACTURER) {
        return {
          ...empty,
          type: 'deviceInfo',
          deviceInfoField: 'manufacturer',
          deviceInfoValue: text,
        };
      }
      if (sub === FEEA_DEVICE_INFO_SUBCMD.FIRMWARE) {
        return {
          ...empty,
          type: 'deviceInfo',
          deviceInfoField: 'firmware',
          deviceInfoValue: text,
        };
      }
    }
    return empty;
  }

  if (cmd === FEEA_CMD.WATCH_CONTROL && payload.length >= 1) {
    return {
      ...empty,
      type: 'watchAction',
      watchActionCode: payload[0],
    };
  }

  const isPrimaryActivityCmd =
    cmd === FEEA_CMD.GET_TODAY_ACTIVITY || cmd === FEEA_CMD.GET_ACTIVITY_LEGACY;
  const isSequentialPastActivityCmd =
    cmd >= FEEA_CMD.GET_PAST_ACTIVITY_BASE && cmd <= 0x87 && payload.length >= 6;

  if ((isPrimaryActivityCmd && payload.length >= 3) || isSequentialPastActivityCmd) {
    const baseDayOffset = isSequentialPastActivityCmd ? cmd - FEEA_CMD.GET_TODAY_ACTIVITY : 0;
    const baseExplicit = cmd >= 0x83 && cmd <= 0x87;

    let decoded: { steps: number; distanceMeters: number } | null = null;
    let dayOffset = baseDayOffset;
    let hasExplicitDayOffset = baseExplicit;

    // Support hourly (24x uint16 = 48B) or half-hourly (48x uint16 = 96B) step bucket arrays
    // with optional 1-byte dayOffset header (49B or 97B).
    const isBucketArray =
      payload.length === 48 ||
      payload.length === 49 ||
      payload.length === 96 ||
      payload.length === 97;
    if (isBucketArray) {
      const hasLeadDay = payload.length % 2 === 1;
      const start = hasLeadDay ? 1 : 0;
      const bucketCount = (payload.length - start) / 2;
      let sumLE = 0;
      let sumBE = 0;
      let lePlausible = true;
      let bePlausible = true;
      for (let i = 0; i < bucketCount; i += 1) {
        const b0 = payload[start + i * 2];
        const b1 = payload[start + i * 2 + 1];
        const vLE = b0 | (b1 << 8);
        const vBE = (b0 << 8) | b1;
        if (vLE > 25_000) lePlausible = false;
        if (vBE > 25_000) bePlausible = false;
        sumLE += vLE;
        sumBE += vBE;
      }
      const chosenSteps =
        lePlausible && sumLE <= 200_000 && (!bePlausible || sumLE <= sumBE)
          ? sumLE
          : bePlausible && sumBE <= 200_000
          ? sumBE
          : -1;
      if (chosenSteps >= 0) {
        if (hasLeadDay && payload[0] <= 7) {
          dayOffset = payload[0];
          hasExplicitDayOffset = true;
        }
        decoded = { steps: chosenSteps, distanceMeters: Math.round(chosenSteps * 0.75) };
      }
    } else if (payload.length >= 7 && payload[0] <= 7) {
      // Support variable-length [dayOffset(1), steps(3), dist(3), ...] payloads (7, 8, 9, 10, 12, 13, 16+ bytes)
      // without misreading a big-endian 0x00 step MSB as dayOffset = 0.
      const shifted = decodeStepsAndDistance(payload, 1);
      const unshifted = decodeStepsAndDistance(payload, 0);
      const hasValidRawDist = (off: number): boolean => {
        if (payload.length < off + 6) return true;
        const dBE = readUint24BE(payload, off + 3);
        const dLE = readUint24LE(payload, off + 3);
        return dBE <= 250_000 || dLE <= 250_000;
      };
      const shiftedOk =
        shifted !== null &&
        hasValidRawDist(1) &&
        isPlausibleActivityPair(shifted.steps, shifted.distanceMeters);
      const unshiftedOk =
        unshifted !== null &&
        hasValidRawDist(0) &&
        isPlausibleActivityPair(unshifted.steps, unshifted.distanceMeters);
      const isOffsetFramedLen = payload.length % 3 === 1; // 7, 10, 13, 16...

      const chooseShifted =
        shiftedOk &&
        (!unshiftedOk ||
          (isOffsetFramedLen && (payload[0] >= 1 || shifted.steps < (unshifted?.steps ?? Infinity))));

      if (chooseShifted && shifted) {
        decoded = shifted;
        dayOffset = payload[0];
        hasExplicitDayOffset = true;
      } else if (unshifted && hasValidRawDist(0)) {
        decoded = unshifted;
      } else if (shifted) {
        decoded = shifted;
        dayOffset = payload[0];
        hasExplicitDayOffset = true;
      } else if (unshifted) {
        decoded = unshifted;
      }
    } else if (payload.length >= 6) {
      decoded = decodeStepsAndDistance(payload, 0);
    } else {
      // Short 3..5 byte payloads (e.g., 4-byte 0x81 status reply 00 00 00 00 on MOYOUNG-V2)
      // must NOT be treated as 0-step activity records.
      const candidate = decodeStepsAndDistance(payload, 0);
      if (candidate && candidate.steps > 0) {
        decoded = candidate;
      }
    }

    if (decoded) {
      return {
        ...empty,
        type: 'activity',
        dayOffset,
        hasExplicitDayOffset,
        sourceCommand: cmd,
        steps: decoded.steps,
        distanceMeters: decoded.distanceMeters,
      };
    }
  }

  if (
    (cmd === FEEA_CMD.MEASURE_BLOOD_PRESSURE || cmd === FEEA_CMD.STOP_BLOOD_PRESSURE) &&
    payload.length >= 2
  ) {
    // Handles both [systolic, diastolic] and [status, systolic, diastolic]
    for (let i = payload.length - 2; i >= 0; i -= 1) {
      const sys = payload[i];
      const dia = payload[i + 1];
      if (sys >= 70 && sys <= 240 && dia >= 40 && dia <= 150 && sys > dia) {
        return {
          ...empty,
          type: 'bloodPressure',
          systolicMmHg: sys,
          diastolicMmHg: dia,
        };
      }
    }
  }

  if (
    (cmd === FEEA_CMD.MEASURE_HEART_RATE ||
      cmd === FEEA_CMD.STOP_HEART_RATE ||
      cmd === 0x6f ||
      cmd === 0x68 ||
      cmd === 0x0a) &&
    payload.length >= 1
  ) {
    for (let i = payload.length - 1; i >= 0; i -= 1) {
      const bpm = payload[i];
      if (bpm >= 30 && bpm <= 220) {
        return {
          ...empty,
          type: 'heartRate',
          heartRateBpm: bpm,
        };
      }
    }
  }

  if (
    (cmd === FEEA_CMD.MEASURE_SPO2 ||
      cmd === FEEA_CMD.STOP_SPO2 ||
      cmd === 0x72 ||
      cmd === 0x73 ||
      cmd === 0x80 ||
      cmd === 0x82 ||
      cmd === 0x0b) &&
    payload.length >= 1
  ) {
    for (let i = payload.length - 1; i >= 0; i -= 1) {
      const spo2 = payload[i];
      if (spo2 >= 70 && spo2 <= 100) {
        return {
          ...empty,
          type: 'spo2',
          sourceCommand: cmd,
          spo2Percent: spo2,
        };
      }
    }
  }

  // Note: 0x41 is Get Time (0x31 + 0x10), not Battery. Only parse dedicated 1-byte battery frames.
  if (cmd === 0x04 && payload.length === 1) {
    const batt = payload[0];
    if (batt >= 0 && batt <= 100) {
      return {
        ...empty,
        type: 'battery',
        batteryPercent: batt,
      };
    }
  }

  return empty;
}

export function parseStandardHeartRate(data: Uint8Array): number | null {
  if (data.length < 2) return null;
  const flags = data[0];
  const is16Bit = (flags & 0x01) !== 0;
  let bpm = 0;
  if (is16Bit && data.length >= 3) {
    bpm = data[1] | (data[2] << 8);
  } else {
    bpm = data[1];
  }
  return bpm >= 30 && bpm <= 220 ? bpm : null;
}

export function parseStandardSpo2(data: Uint8Array): number | null {
  if (data.length < 3) return null;
  const raw = data[1] | (data[2] << 8);
  let mantissa = raw & 0x0fff;
  if (mantissa >= 0x0800) mantissa -= 0x1000;
  let exponent = (raw >> 12) & 0x0f;
  if (exponent >= 0x08) exponent -= 0x10;
  const value = Math.round(mantissa * Math.pow(10, exponent));
  if (value >= 70 && value <= 100) {
    return value;
  }
  const plain = data[1];
  return plain >= 70 && plain <= 100 ? plain : null;
}

export function chunkPacket(packet: Uint8Array, mtuSize = 20): Uint8Array[] {
  const safeMtu = Math.max(20, Math.min(244, mtuSize));
  const chunks: Uint8Array[] = [];
  for (let offset = 0; offset < packet.length; offset += safeMtu) {
    chunks.push(packet.slice(offset, offset + safeMtu));
  }
  return chunks.length > 0 ? chunks : [new Uint8Array()];
}

export function bytesToHex(bytes: Uint8Array): string {
  return Array.from(bytes)
    .map((b) => b.toString(16).padStart(2, '0').toUpperCase())
    .join(' ');
}

export function getPresetLabel(iconId: number): string {
  return WATCH_APP_PRESETS.find((p) => p.id === iconId)?.label ?? 'Generic App';
}
