#include "FeeaCodec.h"

#include <QRegularExpression>
#include <QtEndian>
#include <algorithm>
#include <cmath>

namespace fitlink {

namespace {

int readUint24BE(const QByteArray &buf, int offset) {
    return (static_cast<uint8_t>(buf.at(offset)) << 16)
        | (static_cast<uint8_t>(buf.at(offset + 1)) << 8)
        | static_cast<uint8_t>(buf.at(offset + 2));
}

int readUint24LE(const QByteArray &buf, int offset) {
    return static_cast<uint8_t>(buf.at(offset))
        | (static_cast<uint8_t>(buf.at(offset + 1)) << 8)
        | (static_cast<uint8_t>(buf.at(offset + 2)) << 16);
}

bool decodeStepsAndDistance(const QByteArray &buf, int offset, int &stepsOut, int &distOut) {
    if (buf.size() < offset + 3) {
        return false;
    }

    const int stepsBE = readUint24BE(buf, offset);
    const int stepsLE = readUint24LE(buf, offset);

    const bool beStepsOk = (stepsBE >= 0 && stepsBE <= 200000);
    const bool leStepsOk = (stepsLE >= 0 && stepsLE <= 200000);

    bool useBE = true;
    if (beStepsOk && !leStepsOk) {
        useBE = true;
    } else if (leStepsOk && !beStepsOk) {
        useBE = false;
    } else if (!beStepsOk && !leStepsOk) {
        return false;
    } else {
        bool decided = false;
        if (buf.size() >= offset + 6) {
            const int distBE = readUint24BE(buf, offset + 3);
            const int distLE = readUint24LE(buf, offset + 3);
            const bool beDistOk = (distBE >= 0 && distBE <= 250000);
            const bool leDistOk = (distLE >= 0 && distLE <= 250000);
            if (leDistOk && !beDistOk) {
                useBE = false;
                decided = true;
            } else if (beDistOk && !leDistOk) {
                useBE = true;
                decided = true;
            }
        }
        if (!decided && stepsLE != stepsBE) {
            useBE = (stepsBE < stepsLE);
        }
    }

    stepsOut = useBE ? stepsBE : stepsLE;

    if (buf.size() >= offset + 6) {
        const int dist = useBE ? readUint24BE(buf, offset + 3) : readUint24LE(buf, offset + 3);
        if (dist >= 0 && dist <= 250000) {
            distOut = (dist == 0 && stepsOut > 0) ? static_cast<int>(std::lround(stepsOut * 0.75)) : dist;
            return true;
        }
    }
    if (buf.size() >= offset + 5) {
        const int dist16 = useBE
            ? ((static_cast<uint8_t>(buf.at(offset + 3)) << 8) | static_cast<uint8_t>(buf.at(offset + 4)))
            : (static_cast<uint8_t>(buf.at(offset + 3)) | (static_cast<uint8_t>(buf.at(offset + 4)) << 8));
        distOut = (dist16 == 0 && stepsOut > 0) ? static_cast<int>(std::lround(stepsOut * 0.75)) : dist16;
        return true;
    }

    distOut = static_cast<int>(std::lround(stepsOut * 0.75));
    return true;
}

bool isPlausibleActivityPair(int steps, int distanceMeters) {
    if (steps < 0 || steps > 200000 || distanceMeters < 0 || distanceMeters > 250000) {
        return false;
    }
    if (steps == 0) {
        return distanceMeters == 0;
    }
    if (distanceMeters == 0) {
        return true;
    }
    const double stride = static_cast<double>(distanceMeters) / static_cast<double>(steps);
    return stride >= 0.25 && stride <= 2.5;
}

} // namespace

ProtocolVersion FeeaCodec::detectFromManufacturer(const QString &manufacturerName) {
    const QString normalized = manufacturerName.trimmed().toUpper();
    if (normalized.isEmpty()) {
        return ProtocolVersion::Unknown;
    }
    if (normalized.endsWith(QStringLiteral("-V2")) || normalized.contains(QStringLiteral("V2"))) {
        return ProtocolVersion::V2;
    }
    return ProtocolVersion::V1;
}

ProtocolVersion FeeaCodec::detectFromIncomingFrame(const QByteArray &frame) {
    if (frame.size() < 4) {
        return ProtocolVersion::Unknown;
    }
    if (static_cast<uint8_t>(frame.at(0)) != HeaderByte0
        || static_cast<uint8_t>(frame.at(1)) != HeaderByte1) {
        return ProtocolVersion::Unknown;
    }
    const uint8_t highNibble = static_cast<uint8_t>(frame.at(2)) & 0xF0;
    if (highNibble == V1Prefix) {
        return ProtocolVersion::V1;
    }
    if (highNibble == V2Prefix) {
        return ProtocolVersion::V2;
    }
    return ProtocolVersion::Unknown;
}

ProtocolVersion FeeaCodec::resolveVersion(ProtocolVersion detected, ProtocolPreference pref) {
    if (pref == ProtocolPreference::ForceV1) {
        return ProtocolVersion::V1;
    }
    if (pref == ProtocolPreference::ForceV2) {
        return ProtocolVersion::V2;
    }
    return (detected == ProtocolVersion::V1) ? ProtocolVersion::V1 : ProtocolVersion::V2;
}

QString FeeaCodec::versionLabel(ProtocolVersion version) {
    switch (version) {
    case ProtocolVersion::V1:
        return QStringLiteral("FEEA V1");
    case ProtocolVersion::V2:
        return QStringLiteral("FEEA V2");
    default:
        return QStringLiteral("Auto (V2 default)");
    }
}

int FeeaCodec::maxPacketBytes(ProtocolVersion version, const QString &firmwareRevision) {
    // V2 uses MTU-chunked variable-length packets (up to 12-bit 4095-byte frame limit).
    // V1 (non-MTU fixed-size mode) uses 256-byte packets for firmware >= 1.6.5, and 64 otherwise.
    if (version != ProtocolVersion::V1) {
        return 4095;
    }

    static const QRegularExpression semverRe(QStringLiteral(R"((\d+)\.(\d+)(?:\.(\d+))?)"));
    const auto match = semverRe.match(firmwareRevision);
    if (match.hasMatch()) {
        const int major = match.captured(1).toInt();
        const int minor = match.captured(2).toInt();
        const int patch = match.captured(3).isEmpty() ? 0 : match.captured(3).toInt();
        if (major > 1 || (major == 1 && (minor > 6 || (minor == 6 && patch >= 5)))) {
            return 256;
        }
    }
    return 64;
}

int FeeaCodec::maxNotificationTextBytes(ProtocolVersion version, const QString &firmwareRevision) {
    // Notification frame overhead = 5 (header + size + cmd) + 1 (iconId) = 6 bytes
    const int packetLimit = maxPacketBytes(version, firmwareRevision);
    return std::clamp(packetLimit - 6, 16, 128);
}

int FeeaCodec::expectedFrameLength(const QByteArray &chunk) {
    if (chunk.size() < 4) {
        return -1;
    }
    if (static_cast<uint8_t>(chunk.at(0)) != HeaderByte0
        || static_cast<uint8_t>(chunk.at(1)) != HeaderByte1) {
        return -1;
    }
    const uint8_t b2 = static_cast<uint8_t>(chunk.at(2));
    const uint8_t b3 = static_cast<uint8_t>(chunk.at(3));
    const uint8_t prefix = b2 & 0xF0;
    if (prefix == V1Prefix || prefix == V2Prefix) {
        const int len = ((b2 & 0x0F) << 8) | b3;
        return (len >= 5 && len <= 4095) ? len : -1;
    }
    return -1;
}

QString FeeaCodec::describeIncomingFrame(const QByteArray &frame) {
    if (frame.size() < 5
        || static_cast<uint8_t>(frame.at(0)) != HeaderByte0
        || static_cast<uint8_t>(frame.at(1)) != HeaderByte1) {
        return QStringLiteral("Watch Response");
    }
    const uint8_t cmd = static_cast<uint8_t>(frame.at(4));
    const QString hexCmd = QStringLiteral("0x%1").arg(cmd, 2, 16, QLatin1Char('0')).toUpper();
    if (cmd == CmdPushNotification) return QStringLiteral("Notification ACK (%1)").arg(hexCmd);
    if (cmd == CmdGetDeviceInfo) {
        if (frame.size() >= 6) {
            const uint8_t sub = static_cast<uint8_t>(frame.at(5));
            if (sub == SubCmdDeviceInfoManufacturer) {
                return QStringLiteral("Device Info · Manufacturer (%1 00)").arg(hexCmd);
            }
            if (sub == SubCmdDeviceInfoFirmware) {
                return QStringLiteral("Device Info · Firmware (%1 01)").arg(hexCmd);
            }
            return QStringLiteral("Device Info (%1 %2)")
                .arg(hexCmd, QStringLiteral("%1").arg(sub, 2, 16, QLatin1Char('0')).toUpper());
        }
        return QStringLiteral("Device Info (%1)").arg(hexCmd);
    }
    if (cmd == CmdGetTimeFormat) return QStringLiteral("Time Format (%1)").arg(hexCmd);
    if (cmd == CmdGetAlarms) return QStringLiteral("Alarms (%1)").arg(hexCmd);
    if (cmd == CmdGetTodayActivity) return QStringLiteral("Steps & Distance (%1)").arg(hexCmd);
    if (cmd >= CmdGetPastActivityBase && cmd <= 0x87 && frame.size() >= 8) {
        return QStringLiteral("Past Steps (%1)").arg(hexCmd);
    }
    if (cmd == CmdGetActivityLegacy && frame.size() >= 8) {
        return QStringLiteral("Activity History (%1)").arg(hexCmd);
    }
    if (cmd == CmdWatchControl) {
        if (frame.size() >= 6 && static_cast<uint8_t>(frame.at(5)) == WatchActionRejectCall) {
            return QStringLiteral("Reject Call (%1 03)").arg(hexCmd);
        }
        if (frame.size() >= 6) {
            const uint8_t sub = static_cast<uint8_t>(frame.at(5));
            return QStringLiteral("Watch Control (%1 %2)").arg(hexCmd, QStringLiteral("%1").arg(sub, 2, 16, QLatin1Char('0')).toUpper());
        }
        return QStringLiteral("Watch Control (%1)").arg(hexCmd);
    }
    if (cmd == CmdMeasureBloodPress || cmd == CmdStopBloodPress) return QStringLiteral("Blood Pressure (%1)").arg(hexCmd);
    if (cmd == CmdMeasureSpo2 || cmd == CmdStopSpo2) return QStringLiteral("SpO2 (%1)").arg(hexCmd);
    if (cmd == CmdMeasureHeartRate || cmd == CmdStopHeartRate || cmd == 0x6F || cmd == 0x68) return QStringLiteral("Heart Rate (%1)").arg(hexCmd);
    if (cmd == CmdWorkout && frame.size() >= 6) {
        const uint8_t sub = static_cast<uint8_t>(frame.at(5));
        return QStringLiteral("Workout (%1 %2)").arg(hexCmd, QStringLiteral("%1").arg(sub, 2, 16, QLatin1Char('0')).toUpper());
    }
    if (cmd == CmdAdvanced && frame.size() >= 6) {
        const uint8_t sub = static_cast<uint8_t>(frame.at(5));
        return QStringLiteral("Advanced (%1 %2)").arg(hexCmd, QStringLiteral("%1").arg(sub, 2, 16, QLatin1Char('0')).toUpper());
    }
    return QStringLiteral("Watch Response (%1)").arg(hexCmd);
}

QByteArray FeeaCodec::framePacket(ProtocolVersion version, uint8_t command, const QByteArray &payload) {
    // Verified 0xFEEA wire format:
    //   V1: [0xFE] [0xEA] [0x10 + size_hi] [size_lo] [cmd] [payload...]
    //   V2: [0xFE] [0xEA] [0x20 + size_hi] [size_lo] [cmd] [payload...]
    // Total size includes UUID (2), size (2), command (1), and payload (N) => min 5 bytes.
    const uint16_t totalLen = static_cast<uint16_t>(std::min<qsizetype>(4095, 5 + payload.size()));
    const uint8_t versionPrefix = (version == ProtocolVersion::V1) ? V1Prefix : V2Prefix;
    const uint8_t sizeHi = static_cast<uint8_t>(versionPrefix + ((totalLen >> 8) & 0x0F));
    const uint8_t sizeLo = static_cast<uint8_t>(totalLen & 0xFF);

    QByteArray out;
    out.reserve(totalLen);
    out.append(static_cast<char>(HeaderByte0));
    out.append(static_cast<char>(HeaderByte1));
    out.append(static_cast<char>(sizeHi));
    out.append(static_cast<char>(sizeLo));
    out.append(static_cast<char>(command));
    out.append(payload);
    return out;
}

QByteArray FeeaCodec::encodeGetCommand(ProtocolVersion version, uint8_t getCommand) {
    // Get requests carry no payload (totalLen = 5); watch responds with same cmd + payload.
    return framePacket(version, getCommand, QByteArray());
}

QByteArray FeeaCodec::encodeSubCommand(ProtocolVersion version, uint8_t command, const QByteArray &subPayload) {
    return framePacket(version, command, subPayload);
}

QByteArray FeeaCodec::encodeSyncTime(ProtocolVersion version, const QDateTime &dateTime, int utcOffsetMinutes) {
    // Verified 0x31 payload (5 bytes, totalLen = 10 / 0x0A):
    //   [epochSec BE (4 bytes)] [tzHours signed int8 (1 byte)]
    // For fractional-hour timezones (e.g., UTC+5:30), fold the minute remainder into epochSec
    // so the watch displays exact local time while preserving the strict 10-byte wire frame.
    const int tzHoursInt = std::clamp(utcOffsetMinutes / 60, -12, 14);
    const int remainderMinutes = utcOffsetMinutes - (tzHoursInt * 60);
    const qint64 adjustedEpoch = dateTime.toSecsSinceEpoch() + static_cast<qint64>(remainderMinutes) * 60;
    const uint32_t epochSec = static_cast<uint32_t>(std::max<qint64>(0, adjustedEpoch));
    const int8_t tzHours = static_cast<int8_t>(tzHoursInt);

    QByteArray payload;
    payload.reserve(5);
    payload.append(static_cast<char>((epochSec >> 24) & 0xFF));
    payload.append(static_cast<char>((epochSec >> 16) & 0xFF));
    payload.append(static_cast<char>((epochSec >> 8) & 0xFF));
    payload.append(static_cast<char>(epochSec & 0xFF));
    payload.append(static_cast<char>(tzHours));

    return framePacket(version, CmdSetTime, payload);
}

QByteArray FeeaCodec::encodeTimeFormat(ProtocolVersion version, bool use24Hour) {
    QByteArray payload;
    payload.append(static_cast<char>(use24Hour ? 0x01 : 0x00));
    return framePacket(version, CmdSetTimeFormat, payload);
}

static QByteArray truncateUtf8(const QString &input, int maxBytes) {
    QByteArray utf8 = input.toUtf8();
    if (utf8.size() <= maxBytes) {
        return utf8;
    }
    int len = maxBytes;
    while (len > 0 && (static_cast<uint8_t>(utf8.at(len)) & 0xC0) == 0x80) {
        --len;
    }
    return utf8.left(len);
}

QString FeeaCodec::notificationFormatLabel(NotificationFormat format) {
    static const char *labels[NotificationFormatCount] = {
        "1. Verified 0x41 Standard [FE EA 20 LL 41 icon Title:Body]",
        "2. Verified 0x41 Generic (0x80) [FE EA 20 LL 41 80 Title:Body]",
        "3. 0x41 High-Bit Icon [FE EA 20 LL 41 icon|0x80 Title:Body]",
        "4. 0x41 V1 Frame [FE EA 10 LL 41 icon Title:Body]",
        "5. Legacy 0x64 Standard [FE EA 20 LL 64 icon Title:Body]",
        "6. Legacy 0x64 Generic (0x80) [FE EA 20 LL 64 80 Title:Body]"
    };
    const int idx = std::clamp(static_cast<int>(format), 0, NotificationFormatCount - 1);
    return QString::fromLatin1(labels[idx]);
}

QStringList FeeaCodec::notificationFormatLabels() {
    QStringList list;
    list.reserve(NotificationFormatCount);
    for (int i = 0; i < NotificationFormatCount; ++i) {
        list.append(notificationFormatLabel(static_cast<NotificationFormat>(i)));
    }
    return list;
}

QByteArray FeeaCodec::encodeNotification(ProtocolVersion version,
                                         WatchAppIcon icon,
                                         const QString &title,
                                         const QString &body,
                                         int maxUtf8Bytes,
                                         NotificationFormat format) {
    const int clampedMax = std::clamp(maxUtf8Bytes, 16, 238);
    const uint8_t wireIcon = static_cast<uint8_t>(icon);
    const uint8_t highBitIcon = static_cast<uint8_t>(wireIcon | 0x80);

    const QString trimmedTitle = title.trimmed();
    const QString trimmedBody = body.trimmed();

    QString formatted;
    if (!trimmedTitle.isEmpty() && !trimmedBody.isEmpty()) {
        formatted = trimmedTitle + QStringLiteral(":") + trimmedBody;
    } else if (!trimmedTitle.isEmpty()) {
        formatted = trimmedTitle;
    } else {
        formatted = trimmedBody;
    }

    const QByteArray textBytes = truncateUtf8(formatted, clampedMax);
    QByteArray payload;
    payload.reserve(1 + static_cast<int>(textBytes.size()));

    switch (format) {
    case NotificationFormat::Generic80:
        payload.append(static_cast<char>(0x80));
        payload.append(textBytes);
        return framePacket(version, CmdPushNotification, payload);
    case NotificationFormat::HighBitIcon:
        payload.append(static_cast<char>(highBitIcon));
        payload.append(textBytes);
        return framePacket(version, CmdPushNotification, payload);
    case NotificationFormat::V1FrameStandard:
        payload.append(static_cast<char>(wireIcon));
        payload.append(textBytes);
        return framePacket(ProtocolVersion::V1, CmdPushNotification, payload);
    case NotificationFormat::Legacy64Standard:
        payload.append(static_cast<char>(wireIcon));
        payload.append(textBytes);
        return framePacket(version, CmdPushNotifLegacy, payload);
    case NotificationFormat::Legacy64Generic80:
        payload.append(static_cast<char>(0x80));
        payload.append(textBytes);
        return framePacket(version, CmdPushNotifLegacy, payload);
    case NotificationFormat::Standard:
    default:
        payload.append(static_cast<char>(wireIcon));
        payload.append(textBytes);
        return framePacket(version, CmdPushNotification, payload);
    }
}

QByteArray FeeaCodec::encodeStandardNewAlert(WatchAppIcon icon,
                                             const QString &title,
                                             const QString &body) {
    // Bluetooth SIG Alert Notification Service (0x1811) New Alert (0x2A46):
    //   [Category ID (1B)] [Num New Alerts (1B)] [Text String Info (UTF-8, <= 18B)]
    uint8_t categoryId = 0x00; // Simple Alert
    if (icon == WatchAppIcon::IncomingCall) {
        categoryId = 0x03; // Call
    } else if (icon == WatchAppIcon::Sms) {
        categoryId = 0x05; // SMS/MMS
    } else if (icon == WatchAppIcon::Gmail) {
        categoryId = 0x01; // Email
    } else if (icon == WatchAppIcon::Calendar) {
        categoryId = 0x07; // Schedule
    }

    const QString trimmedTitle = title.trimmed();
    const QString trimmedBody = body.trimmed();
    QString text;
    if (!trimmedTitle.isEmpty() && !trimmedBody.isEmpty()) {
        text = trimmedTitle + QStringLiteral(": ") + trimmedBody;
    } else {
        text = trimmedTitle.isEmpty() ? trimmedBody : trimmedTitle;
    }
    const QByteArray utf8 = truncateUtf8(text, 18);

    QByteArray out;
    out.reserve(2 + utf8.size());
    out.append(static_cast<char>(categoryId));
    out.append(static_cast<char>(0x01));
    out.append(utf8);
    return out;
}

QByteArray FeeaCodec::encodeFindWatch(ProtocolVersion version) {
    // Verified 0x61 Find Watch frame uses an empty payload (totalLen = 5: FE EA 10/20 05 61)
    return encodeGetCommand(version, CmdFindWatch);
}

QByteArray FeeaCodec::encodeGetDeviceInfo(ProtocolVersion version, uint8_t subCmd) {
    // Verified 0x5A device info query: FE EA 20 06 5A <subCmd> (0x00 = manufacturer/protocol, 0x01 = firmware)
    QByteArray sub;
    sub.append(static_cast<char>(subCmd));
    return encodeSubCommand(version, CmdGetDeviceInfo, sub);
}

QByteArray FeeaCodec::encodeGetTodayActivity(ProtocolVersion version) {
    // Empty-payload get request for today's steps & distance (totalLen = 5: FE EA 10/20 05 81)
    return encodeGetCommand(version, CmdGetTodayActivity);
}

QByteArray FeeaCodec::encodeGetHistoryActivity(ProtocolVersion version,
                                               int dayOffset,
                                               HistoryStepStrategy strategy) {
    const int clampedDay = std::clamp(dayOffset, 1, 6);
    QByteArray payload;
    payload.append(static_cast<char>(clampedDay));

    switch (strategy) {
    case HistoryStepStrategy::Cmd82Sequential:
        // Sequential day opcodes: 0x82 (yesterday) .. 0x87 (6 days ago)
        return encodeGetCommand(version, static_cast<uint8_t>(CmdGetTodayActivity + clampedDay));
    case HistoryStepStrategy::Cmd82DayOffset:
        // Dedicated past-activity opcode with 1-byte day offset: FE EA 10/20 06 82 <dayOffset>
        return framePacket(version, CmdGetPastActivityBase, payload);
    case HistoryStepStrategy::Cmd09DayOffset:
        // Legacy activity opcode with 1-byte day offset: FE EA 10/20 06 09 <dayOffset>
        return framePacket(version, CmdGetActivityLegacy, payload);
    case HistoryStepStrategy::Cmd81DayOffset:
    default:
        // Standard 0x81 activity opcode with 1-byte day offset: FE EA 10/20 06 81 <dayOffset>
        return framePacket(version, CmdGetTodayActivity, payload);
    }
}

QString FeeaCodec::historyStrategyCommandLabel(int dayOffset, HistoryStepStrategy strategy) {
    const int clampedDay = std::clamp(dayOffset, 1, 6);
    const QString dayText = (clampedDay == 1)
        ? QStringLiteral("Yesterday")
        : QStringLiteral("%1d ago").arg(clampedDay);

    switch (strategy) {
    case HistoryStepStrategy::Cmd82Sequential: {
        const uint8_t cmd = static_cast<uint8_t>(CmdGetTodayActivity + clampedDay);
        return QStringLiteral("Get Steps · %1 (0x%2)")
            .arg(dayText, QStringLiteral("%1").arg(cmd, 2, 16, QLatin1Char('0')).toUpper());
    }
    case HistoryStepStrategy::Cmd82DayOffset:
        return QStringLiteral("Get Steps · %1 (0x82 0%2)").arg(dayText).arg(clampedDay);
    case HistoryStepStrategy::Cmd09DayOffset:
        return QStringLiteral("Get Steps · %1 (0x09 0%2)").arg(dayText).arg(clampedDay);
    case HistoryStepStrategy::Cmd81DayOffset:
    default:
        return QStringLiteral("Get Steps · %1 (0x81 0%2)").arg(dayText).arg(clampedDay);
    }
}

QByteArray FeeaCodec::encodeMeasureHeartRate(ProtocolVersion version) {
    // Heart Rate trigger: FE EA 10/20 06 6D 00
    QByteArray payload;
    payload.append(static_cast<char>(0x00));
    return framePacket(version, CmdMeasureHeartRate, payload);
}

QByteArray FeeaCodec::encodeMeasureSpo2(ProtocolVersion version) {
    // Verified Blood Oxygen (SpO2) trigger: FE EA 10/20 06 6B 00
    QByteArray payload;
    payload.append(static_cast<char>(0x00));
    return framePacket(version, CmdMeasureSpo2, payload);
}

QByteArray FeeaCodec::encodeMeasureBloodPressure(ProtocolVersion version) {
    // Verified Blood Pressure (BP) trigger: FE EA 10/20 06 69 00
    QByteArray payload;
    payload.append(static_cast<char>(0x00));
    return framePacket(version, CmdMeasureBloodPress, payload);
}

QByteArray FeeaCodec::encodeWorkoutListRequest(ProtocolVersion version) {
    // Workout list request: 0xB2 00 (watch responds with 0xB2 01 + list)
    QByteArray sub;
    sub.append(static_cast<char>(SubCmdWorkoutListReq));
    return encodeSubCommand(version, CmdWorkout, sub);
}

ParsedHealthPacket FeeaCodec::parseFee1Activity(const QByteArray &value) {
    ParsedHealthPacket out;
    if (value.isEmpty()) {
        return out;
    }
    if (value.size() >= 6
        && static_cast<uint8_t>(value.at(0)) == HeaderByte0
        && static_cast<uint8_t>(value.at(1)) == HeaderByte1) {
        return parseFeeaHealthResponse(value);
    }

    int steps = 0;
    int dist = 0;
    if (value.size() >= 6 && decodeStepsAndDistance(value, 0, steps, dist)) {
        out.valid = true;
        out.hasSteps = true;
        out.steps = steps;
        out.hasDistanceMeters = true;
        out.distanceMeters = dist;
        out.dayOffset = 0;
        out.hasExplicitDayOffset = true;
        return out;
    }

    if (value.size() >= 4) {
        const uint32_t sLE = static_cast<uint32_t>(static_cast<uint8_t>(value.at(0)))
            | (static_cast<uint32_t>(static_cast<uint8_t>(value.at(1))) << 8)
            | (static_cast<uint32_t>(static_cast<uint8_t>(value.at(2))) << 16)
            | (static_cast<uint32_t>(static_cast<uint8_t>(value.at(3))) << 24);
        const uint32_t sBE = (static_cast<uint32_t>(static_cast<uint8_t>(value.at(0))) << 24)
            | (static_cast<uint32_t>(static_cast<uint8_t>(value.at(1))) << 16)
            | (static_cast<uint32_t>(static_cast<uint8_t>(value.at(2))) << 8)
            | static_cast<uint32_t>(static_cast<uint8_t>(value.at(3)));
        const int chosen = (sLE <= 200000) ? static_cast<int>(sLE)
            : ((sBE <= 200000) ? static_cast<int>(sBE) : -1);
        if (chosen >= 0) {
            out.valid = true;
            out.hasSteps = true;
            out.steps = chosen;
            out.hasDistanceMeters = true;
            out.distanceMeters = static_cast<int>(std::lround(chosen * 0.75));
            out.dayOffset = 0;
            out.hasExplicitDayOffset = true;
            return out;
        }
    } else if (value.size() == 3 && decodeStepsAndDistance(value, 0, steps, dist)) {
        out.valid = true;
        out.hasSteps = true;
        out.steps = steps;
        out.hasDistanceMeters = true;
        out.distanceMeters = dist;
        out.dayOffset = 0;
        out.hasExplicitDayOffset = true;
        return out;
    }

    return out;
}

ParsedHealthPacket FeeaCodec::parseFeeaHealthResponse(const QByteArray &frame) {
    ParsedHealthPacket out;
    if (frame.size() < 6) {
        return out;
    }
    const uint8_t b0 = static_cast<uint8_t>(frame.at(0));
    const uint8_t b1 = static_cast<uint8_t>(frame.at(1));
    if (b0 != HeaderByte0 || b1 != HeaderByte1) {
        return out;
    }

    const uint8_t cmd = static_cast<uint8_t>(frame.at(4));
    const QByteArray payload = frame.mid(5);

    const bool isPrimaryActivityCmd = (cmd == CmdGetTodayActivity || cmd == CmdGetActivityLegacy);
    const bool isSequentialPastActivityCmd = (cmd >= CmdGetPastActivityBase && cmd <= 0x87 && payload.size() >= 6);

    if ((isPrimaryActivityCmd && payload.size() >= 3) || isSequentialPastActivityCmd) {
        const int baseDayOffset = isSequentialPastActivityCmd ? static_cast<int>(cmd - CmdGetTodayActivity) : 0;
        const bool baseExplicit = (cmd >= 0x83 && cmd <= 0x87);
        out.sourceCommand = cmd;
        out.dayOffset = baseDayOffset;
        out.hasExplicitDayOffset = baseExplicit;

        int chosenSteps = 0;
        int chosenDist = 0;
        bool hasDecoded = false;

        // Support hourly (24x uint16 = 48B) or half-hourly (48x uint16 = 96B) step bucket arrays
        // with optional 1-byte dayOffset header (49B or 97B).
        const bool isBucketArray = (payload.size() == 48 || payload.size() == 49
                                    || payload.size() == 96 || payload.size() == 97);
        if (isBucketArray) {
            const bool hasLeadDay = (payload.size() % 2 == 1);
            const int start = hasLeadDay ? 1 : 0;
            const int bucketCount = static_cast<int>(payload.size() - start) / 2;
            int sumLE = 0;
            int sumBE = 0;
            bool lePlausible = true;
            bool bePlausible = true;
            for (int i = 0; i < bucketCount; ++i) {
                const int b0 = static_cast<uint8_t>(payload.at(start + i * 2));
                const int b1 = static_cast<uint8_t>(payload.at(start + i * 2 + 1));
                const int vLE = b0 | (b1 << 8);
                const int vBE = (b0 << 8) | b1;
                if (vLE > 25000) lePlausible = false;
                if (vBE > 25000) bePlausible = false;
                sumLE += vLE;
                sumBE += vBE;
            }
            int picked = -1;
            if (lePlausible && sumLE <= 200000 && (!bePlausible || sumLE <= sumBE)) {
                picked = sumLE;
            } else if (bePlausible && sumBE <= 200000) {
                picked = sumBE;
            }
            if (picked >= 0) {
                if (hasLeadDay && static_cast<uint8_t>(payload.at(0)) <= 7) {
                    out.dayOffset = static_cast<uint8_t>(payload.at(0));
                    out.hasExplicitDayOffset = true;
                }
                chosenSteps = picked;
                chosenDist = static_cast<int>(std::lround(picked * 0.75));
                hasDecoded = true;
            }
        } else if (payload.size() >= 7 && static_cast<uint8_t>(payload.at(0)) <= 7) {
            // Support variable-length [dayOffset(1), steps(3), dist(3), ...] payloads (7, 8, 9, 10, 12, 13, 16+ bytes)
            // without misreading a big-endian 0x00 step MSB as dayOffset = 0.
            int shiftedSteps = 0;
            int shiftedDist = 0;
            int unshiftedSteps = 0;
            int unshiftedDist = 0;
            auto hasValidRawDist = [&payload](int off) {
                if (payload.size() < off + 6) {
                    return true;
                }
                const int dBE = readUint24BE(payload, off + 3);
                const int dLE = readUint24LE(payload, off + 3);
                return (dBE >= 0 && dBE <= 250000) || (dLE >= 0 && dLE <= 250000);
            };
            const bool shiftedValid = decodeStepsAndDistance(payload, 1, shiftedSteps, shiftedDist);
            const bool unshiftedValid = decodeStepsAndDistance(payload, 0, unshiftedSteps, unshiftedDist);
            const bool shiftedDistRawOk = hasValidRawDist(1);
            const bool unshiftedDistRawOk = hasValidRawDist(0);
            const bool shiftedOk = shiftedValid && shiftedDistRawOk && isPlausibleActivityPair(shiftedSteps, shiftedDist);
            const bool unshiftedOk = unshiftedValid && unshiftedDistRawOk && isPlausibleActivityPair(unshiftedSteps, unshiftedDist);
            const bool isOffsetFramedLen = (payload.size() % 3 == 1); // 7, 10, 13, 16...
            const uint8_t firstByte = static_cast<uint8_t>(payload.at(0));

            const bool chooseShifted = shiftedOk
                && (!unshiftedOk || (isOffsetFramedLen && (firstByte >= 1 || !unshiftedValid || shiftedSteps < unshiftedSteps)));

            if (chooseShifted) {
                chosenSteps = shiftedSteps;
                chosenDist = shiftedDist;
                out.dayOffset = firstByte;
                out.hasExplicitDayOffset = true;
                hasDecoded = true;
            } else if (unshiftedValid && unshiftedDistRawOk) {
                chosenSteps = unshiftedSteps;
                chosenDist = unshiftedDist;
                hasDecoded = true;
            } else if (shiftedValid) {
                chosenSteps = shiftedSteps;
                chosenDist = shiftedDist;
                out.dayOffset = firstByte;
                out.hasExplicitDayOffset = true;
                hasDecoded = true;
            } else if (unshiftedValid) {
                chosenSteps = unshiftedSteps;
                chosenDist = unshiftedDist;
                hasDecoded = true;
            }
        } else if (payload.size() >= 6) {
            hasDecoded = decodeStepsAndDistance(payload, 0, chosenSteps, chosenDist);
        } else {
            // Short 3..5 byte payloads (e.g., 4-byte 0x81 status reply 00 00 00 00 on MOYOUNG-V2)
            // must NOT be treated as 0-step activity records.
            int candidateSteps = 0;
            int candidateDist = 0;
            if (decodeStepsAndDistance(payload, 0, candidateSteps, candidateDist) && candidateSteps > 0) {
                chosenSteps = candidateSteps;
                chosenDist = candidateDist;
                hasDecoded = true;
            }
        }

        if (hasDecoded) {
            out.hasSteps = true;
            out.steps = chosenSteps;
            out.hasDistanceMeters = true;
            out.distanceMeters = chosenDist;
            out.valid = true;
            return out;
        }
    }

    if ((cmd == CmdMeasureBloodPress || cmd == CmdStopBloodPress) && payload.size() >= 2) {
        // Parse [systolic, diastolic] pair (or [status, systolic, diastolic])
        for (int i = 0; i + 1 < payload.size(); ++i) {
            const int sys = static_cast<uint8_t>(payload.at(i));
            const int dia = static_cast<uint8_t>(payload.at(i + 1));
            if (sys >= 70 && sys <= 240 && dia >= 40 && dia <= 150 && sys > dia) {
                out.hasBloodPressure = true;
                out.systolicMmHg = sys;
                out.diastolicMmHg = dia;
                out.valid = true;
                return out;
            }
        }
    }

    if (cmd == CmdGetDeviceInfo && payload.size() >= 2) {
        const uint8_t sub = static_cast<uint8_t>(payload.at(0));
        if (sub == SubCmdDeviceInfoManufacturer || sub == SubCmdDeviceInfoFirmware) {
            QByteArray asciiBytes;
            asciiBytes.reserve(static_cast<int>(payload.size()) - 1);
            for (qsizetype i = 1; i < payload.size(); ++i) {
                const uint8_t ch = static_cast<uint8_t>(payload.at(i));
                if (ch >= 0x20 && ch <= 0x7E) {
                    asciiBytes.append(static_cast<char>(ch));
                }
            }
            const QString text = QString::fromLatin1(asciiBytes).trimmed();
            if (!text.isEmpty()) {
                if (sub == SubCmdDeviceInfoManufacturer) {
                    out.hasManufacturer = true;
                    out.manufacturer = text;
                } else {
                    out.hasFirmware = true;
                    out.firmware = text;
                }
                out.valid = true;
                return out;
            }
        }
    }

    if (cmd == CmdWatchControl && !payload.isEmpty()) {
        out.hasWatchAction = true;
        out.watchActionCode = static_cast<uint8_t>(payload.at(0));
        out.valid = true;
        return out;
    }

    if ((cmd == CmdMeasureHeartRate || cmd == CmdStopHeartRate || cmd == 0x6F || cmd == 0x68 || cmd == 0x0A)
        && !payload.isEmpty()) {
        for (int i = payload.size() - 1; i >= 0; --i) {
            const int candidate = static_cast<uint8_t>(payload.at(i));
            if (candidate >= 30 && candidate <= 220) {
                out.hasHeartRate = true;
                out.heartRateBpm = candidate;
                out.valid = true;
                return out;
            }
        }
    }

    if ((cmd == CmdMeasureSpo2 || cmd == CmdStopSpo2 || cmd == 0x72 || cmd == 0x73 || cmd == 0x80 || cmd == 0x82 || cmd == 0x0B)
        && !payload.isEmpty()) {
        for (int i = payload.size() - 1; i >= 0; --i) {
            const int candidate = static_cast<uint8_t>(payload.at(i));
            if (candidate >= 70 && candidate <= 100) {
                out.hasSpo2 = true;
                out.sourceCommand = cmd;
                out.spo2Percent = candidate;
                out.valid = true;
                return out;
            }
        }
    }

    // Note: 0x41 is Get Time (0x31 + 0x10), not Battery. Only parse dedicated 1-byte battery frames.
    if (cmd == 0x04 && payload.size() == 1) {
        const int batt = static_cast<uint8_t>(payload.at(0));
        if (batt >= 0 && batt <= 100) {
            out.hasBattery = true;
            out.batteryPercent = batt;
            out.valid = true;
            return out;
        }
    }

    return out;
}

int FeeaCodec::parseStandardHeartRate(const QByteArray &value) {
    if (value.size() < 2) {
        return -1;
    }
    const uint8_t flags = static_cast<uint8_t>(value.at(0));
    const bool is16Bit = (flags & 0x01) != 0;
    int bpm = -1;
    if (is16Bit && value.size() >= 3) {
        bpm = static_cast<uint8_t>(value.at(1)) | (static_cast<uint8_t>(value.at(2)) << 8);
    } else {
        bpm = static_cast<uint8_t>(value.at(1));
    }
    return (bpm >= 30 && bpm <= 220) ? bpm : -1;
}

int FeeaCodec::parseStandardSpo2(const QByteArray &value) {
    // Bluetooth SIG PLX Measurement (0x2A5E / 0x2A5F): [flags (1B)] [SpO2 SFLOAT (2B LE)]
    if (value.size() < 3) {
        return -1;
    }
    const uint16_t raw = static_cast<uint16_t>(static_cast<uint8_t>(value.at(1)))
        | (static_cast<uint16_t>(static_cast<uint8_t>(value.at(2))) << 8);
    int16_t mantissa = static_cast<int16_t>(raw & 0x0FFF);
    if (mantissa >= 0x0800) {
        mantissa = static_cast<int16_t>(mantissa - 0x1000);
    }
    int8_t exponent = static_cast<int8_t>((raw >> 12) & 0x0F);
    if (exponent >= 0x08) {
        exponent = static_cast<int8_t>(exponent - 0x10);
    }
    double val = static_cast<double>(mantissa);
    if (exponent > 0) {
        for (int i = 0; i < exponent; ++i) val *= 10.0;
    } else if (exponent < 0) {
        for (int i = 0; i < -exponent; ++i) val /= 10.0;
    }
    const int spo2 = static_cast<int>(val + 0.5);
    if (spo2 >= 70 && spo2 <= 100) {
        return spo2;
    }
    const int plain = static_cast<uint8_t>(value.at(1));
    return (plain >= 70 && plain <= 100) ? plain : -1;
}

QList<QByteArray> FeeaCodec::chunkPacket(const QByteArray &packet, int mtuSize) {
    const int safeMtu = std::clamp(mtuSize, 20, 244);
    QList<QByteArray> chunks;
    for (qsizetype offset = 0; offset < packet.size(); offset += safeMtu) {
        chunks.append(packet.mid(offset, safeMtu));
    }
    if (chunks.isEmpty()) {
        chunks.append(QByteArray());
    }
    return chunks;
}

QString FeeaCodec::toHexString(const QByteArray &bytes) {
    return QString::fromLatin1(bytes.toHex(' ').toUpper());
}

WatchAppIcon FeeaCodec::mapAppNameToIcon(const QString &appIdOrName) {
    const QString lower = appIdOrName.toLower();
    if (lower.contains(QStringLiteral("whatsapp"))) return WatchAppIcon::WhatsApp;
    if (lower.contains(QStringLiteral("telegram"))) return WatchAppIcon::Telegram;
    if (lower.contains(QStringLiteral("gmail")) || lower.contains(QStringLiteral("thunderbird")) || lower.contains(QStringLiteral("mail"))) return WatchAppIcon::Gmail;
    if (lower.contains(QStringLiteral("slack"))) return WatchAppIcon::Slack;
    if (lower.contains(QStringLiteral("calendar")) || lower.contains(QStringLiteral("evolution"))) return WatchAppIcon::Calendar;
    if (lower.contains(QStringLiteral("instagram"))) return WatchAppIcon::Instagram;
    if (lower.contains(QStringLiteral("twitter")) || lower.contains(QStringLiteral("x.com"))) return WatchAppIcon::TwitterX;
    if (lower.contains(QStringLiteral("facebook")) || lower.contains(QStringLiteral("messenger"))) return WatchAppIcon::Facebook;
    if (lower.contains(QStringLiteral("sms")) || lower.contains(QStringLiteral("messaging")) || lower.contains(QStringLiteral("messages"))) return WatchAppIcon::Sms;
    if (lower.contains(QStringLiteral("phone")) || lower.contains(QStringLiteral("dialer")) || lower.contains(QStringLiteral("call"))) return WatchAppIcon::IncomingCall;
    if (lower.contains(QStringLiteral("skype"))) return WatchAppIcon::Skype;
    return WatchAppIcon::OtherAll;
}

} // namespace fitlink
