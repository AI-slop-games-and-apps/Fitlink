#include "AppController.h"

#if defined(FITLINK_PLATFORM_ANDROID)
#include "notifications/AndroidNotificationBridge.h"
#include <QJniEnvironment>
#include <QJniObject>
#include <jni.h>
#elif defined(FITLINK_PLATFORM_LINUX_DBUS)
#include "notifications/LinuxDbusNotificationBridge.h"
#else
#include "notifications/StubNotificationBridge.h"
#endif

#include <QDir>
#include <QEvent>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTime>
#include <QTimeZone>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace fitlink {

PacketLogModel::PacketLogModel(QObject *parent)
    : QAbstractListModel(parent) {}

int PacketLogModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant PacketLogModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) {
        return {};
    }
    const Entry &e = m_entries.at(index.row());
    switch (role) {
    case TimestampRole: return e.timestamp;
    case DirectionRole: return e.direction;
    case ActionLabelRole: return e.actionLabel;
    case ProtocolLabelRole: return e.protocolLabel;
    case HexPreviewRole: return e.hexPreview;
    case ChunkCountRole: return e.chunkCount;
    case StatusRole: return e.status;
    default: return {};
    }
}

QHash<int, QByteArray> PacketLogModel::roleNames() const {
    return {
        { TimestampRole, "timestamp" },
        { DirectionRole, "direction" },
        { ActionLabelRole, "actionLabel" },
        { ProtocolLabelRole, "protocolLabel" },
        { HexPreviewRole, "hexPreview" },
        { ChunkCountRole, "chunkCount" },
        { StatusRole, "status" }
    };
}

void PacketLogModel::prependEntry(Entry entry, int maxEntries) {
    const int prevCount = static_cast<int>(m_entries.size());
    beginInsertRows(QModelIndex(), 0, 0);
    m_entries.prepend(std::move(entry));
    endInsertRows();

    if (m_entries.size() > maxEntries) {
        const int firstOverflow = maxEntries;
        const int lastOverflow = static_cast<int>(m_entries.size()) - 1;
        beginRemoveRows(QModelIndex(), firstOverflow, lastOverflow);
        m_entries.resize(maxEntries);
        endRemoveRows();
    }

    if (static_cast<int>(m_entries.size()) != prevCount) {
        emit countChanged();
    }
}

void PacketLogModel::clear() {
    if (m_entries.isEmpty()) {
        return;
    }
    beginResetModel();
    m_entries.clear();
    endResetModel();
    emit countChanged();
}

QVariantList PacketLogModel::recentEntries(int limit) const {
    const int count = std::min<int>(limit, static_cast<int>(m_entries.size()));
    QVariantList list;
    list.reserve(count);
    for (int i = 0; i < count; ++i) {
        list.append(get(i));
    }
    return list;
}

QVariantMap PacketLogModel::get(int row) const {
    if (row < 0 || row >= m_entries.size()) {
        return {};
    }
    const Entry &e = m_entries.at(row);
    return {
        { QStringLiteral("timestamp"), e.timestamp },
        { QStringLiteral("direction"), e.direction },
        { QStringLiteral("actionLabel"), e.actionLabel },
        { QStringLiteral("protocolLabel"), e.protocolLabel },
        { QStringLiteral("hexPreview"), e.hexPreview },
        { QStringLiteral("chunkCount"), e.chunkCount },
        { QStringLiteral("status"), e.status }
    };
}

QString PacketLogModel::toTsv() const {
    QStringList lines;
    lines.reserve(m_entries.size());
    for (const Entry &e : m_entries) {
        lines.append(QStringLiteral("%1\t%2\t%3\t%4\t%5")
                         .arg(e.timestamp, e.direction, e.actionLabel, e.hexPreview)
                         .arg(e.chunkCount));
    }
    return lines.join(QLatin1Char('\n'));
}

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_ble(new BleWatchManager(this))
    , m_packetLogModel(this) {
#if defined(FITLINK_PLATFORM_ANDROID)
    m_osBridge = new AndroidNotificationBridge(this);
#elif defined(FITLINK_PLATFORM_LINUX_DBUS)
    m_osBridge = new LinuxDbusNotificationBridge(this);
#else
    m_osBridge = new StubNotificationBridge(this);
#endif

    connect(m_ble, &BleWatchManager::stateChanged, this, &AppController::onBleStateChanged);
    connect(m_ble, &BleWatchManager::bluetoothAvailabilityChanged, this, &AppController::bluetoothAvailabilityChanged);
    connect(m_ble, &BleWatchManager::discoveredDevicesChanged, this, &AppController::discoveredDevicesChanged);
    connect(m_ble, &BleWatchManager::connectedDeviceChanged, this, &AppController::deviceChanged);
    connect(m_ble, &BleWatchManager::batteryLevelChanged, this, &AppController::batteryChanged);
    connect(m_ble, &BleWatchManager::deviceInfoChanged, this, &AppController::deviceInfoChanged);
    connect(m_ble, &BleWatchManager::deviceInfoChanged, this, &AppController::maxNotificationBytesChanged);
    connect(m_ble, &BleWatchManager::protocolChanged, this, &AppController::protocolChanged);
    connect(m_ble, &BleWatchManager::protocolChanged, this, &AppController::maxNotificationBytesChanged);
    connect(m_ble, &BleWatchManager::activityDataReceived, this, &AppController::onActivityDataReceived);
    connect(m_ble, &BleWatchManager::healthSyncFinished, this, &AppController::onHealthSyncFinished);
    connect(m_ble, &BleWatchManager::heartRateReceived, this, &AppController::onHeartRateReceived);
    connect(m_ble, &BleWatchManager::spo2Received, this, &AppController::onSpo2Received);
    connect(m_ble, &BleWatchManager::bloodPressureReceived, this, &AppController::onBloodPressureReceived);
    connect(m_ble, &BleWatchManager::watchActionReceived, this, &AppController::onWatchActionReceived);
    connect(m_ble, &BleWatchManager::packetLogged, this, &AppController::onPacketLogged);
    connect(m_ble, &BleWatchManager::errorOccurred, this, [this](const QString &msg) {
        emit toastMessage(msg, true);
    });

    connect(m_osBridge, &PlatformNotificationBridge::stateChanged, this, &AppController::mirroringChanged);
    connect(m_osBridge, &PlatformNotificationBridge::notificationReceived, this, &AppController::onOsNotificationReceived);
    connect(m_osBridge, &PlatformNotificationBridge::bridgeError, this, [this](const QString &msg) {
        emit toastMessage(msg, true);
    });

    m_saveStateTimer.setSingleShot(true);
    m_saveStateTimer.setInterval(400);
    connect(&m_saveStateTimer, &QTimer::timeout, this, &AppController::flushPersistedState);

    m_autoSyncTimer.setSingleShot(true);
    m_autoSyncTimer.setInterval(450);
    connect(&m_autoSyncTimer, &QTimer::timeout, this, [this]() {
        if (isConnected() && m_autoSyncOnConnect) {
            syncTimeNow();
        }
    });

    m_schedulerTimer.setSingleShot(true);
    connect(&m_schedulerTimer, &QTimer::timeout, this, &AppController::onSchedulerTick);

    loadPersistedState();
    rearmSchedulerTimer();
    QTimer::singleShot(0, this, &AppController::refreshBleLocationState);

    if (qGuiApp) {
        connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) {
                refreshBleLocationState();
                onSchedulerTick();
            } else {
                flushPersistedState();
            }
        });
    }

    m_hrMeasureTimer.setSingleShot(true);
    m_hrMeasureTimer.setInterval(kHrStartupTimeoutMs);
    connect(&m_hrMeasureTimer, &QTimer::timeout, this, [this]() {
        bool changed = false;
        if (m_isMeasuringHeartRate) {
            m_isMeasuringHeartRate = false;
            changed = true;
        }
        if (m_isContinuousHeartRate) {
            m_hrLoopDelayTimer.stop();
            m_isContinuousHeartRate = false;
            m_hrContinuousStep = 0;
            m_hrTapTimestamps.clear();
            changed = true;
            emit toastMessage(tr("Heart rate reading timed out \u2014 continuous monitoring stopped"), true);
        }
        if (changed) {
            emit vitalsChanged();
        }
    });

    // Stream-end idle detector: fires once no new HR packets arrive for kHrStreamEndIdleMs
    m_hrLoopDelayTimer.setSingleShot(true);
    m_hrLoopDelayTimer.setInterval(kHrStreamEndIdleMs);
    connect(&m_hrLoopDelayTimer, &QTimer::timeout, this, [this]() {
        if (!m_isContinuousHeartRate || !isConnected()) {
            resetContinuousHeartRate(false);
            return;
        }
        if (m_hrContinuousStep < kContinuousHrReadings) {
            m_hrContinuousStep += 1;
            emit vitalsChanged();
            if (!startSingleHeartRateReading(true)) {
                resetContinuousHeartRate(false);
            }
        } else {
            m_isMeasuringHeartRate = false;
            m_isContinuousHeartRate = false;
            m_hrContinuousStep = 0;
            m_hrTapTimestamps.clear();
            emit vitalsChanged();
            emit toastMessage(
                tr("Continuous heart rate monitoring complete (%1/%1)").arg(kContinuousHrReadings),
                false
            );
        }
    });

    m_spo2MeasureTimer.setSingleShot(true);
    m_spo2MeasureTimer.setInterval(30000);
    connect(&m_spo2MeasureTimer, &QTimer::timeout, this, [this]() {
        if (m_isMeasuringSpo2) {
            m_isMeasuringSpo2 = false;
            emit vitalsChanged();
        }
    });

    m_bpMeasureTimer.setSingleShot(true);
    m_bpMeasureTimer.setInterval(35000);
    connect(&m_bpMeasureTimer, &QTimer::timeout, this, [this]() {
        if (m_isMeasuringBloodPressure) {
            m_isMeasuringBloodPressure = false;
            emit vitalsChanged();
        }
    });

    m_activitySyncTimeoutTimer.setSingleShot(true);
    m_activitySyncTimeoutTimer.setInterval(24000);
    connect(&m_activitySyncTimeoutTimer, &QTimer::timeout, this, [this]() {
        if (m_isSyncingActivity) {
            m_isSyncingActivity = false;
            emit activityChanged();
        }
    });

    m_formatTestTimer.setInterval(1500);
    connect(&m_formatTestTimer, &QTimer::timeout, this, [this]() {
        if (!m_isTestingFormats || !isConnected()) {
            stopFormatTest();
            return;
        }
        if (m_formatTestIndex >= NotificationFormatCount) {
            stopFormatTest();
            emit toastMessage(tr("Finished testing all %1 formulas \u2014 pick the # shown on your watch").arg(NotificationFormatCount), false);
            return;
        }
        const int step = m_formatTestIndex;
        m_formatTestIndex += 1;
        const QString label = FeeaCodec::notificationFormatLabel(static_cast<NotificationFormat>(step));
        m_formatTestStatus = tr("Testing %1/%2: %3").arg(step + 1).arg(NotificationFormatCount).arg(label);
        emit formatTestChanged();
        m_ble->sendNotification(
            m_formatTestIcon,
            QStringLiteral("%1 #%2").arg(m_formatTestTitle).arg(step + 1),
            m_formatTestBody,
            step
        );
    });
}

AppController::~AppController() {
    flushPersistedState();
}

int AppController::connectionState() const {
    return static_cast<int>(m_ble->state());
}

QString AppController::connectionStateText() const {
    switch (m_ble->state()) {
    case BleWatchManager::ConnectionState::Scanning: return tr("Scanning");
    case BleWatchManager::ConnectionState::Connecting: return tr("Connecting");
    case BleWatchManager::ConnectionState::Connected: return tr("Connected");
    default: return tr("Disconnected");
    }
}

bool AppController::bluetoothAvailable() const {
    return m_ble->bluetoothAvailable();
}

QString AppController::bluetoothStatusMessage() const {
    return m_ble->bluetoothStatusMessage();
}

bool AppController::isConnected() const {
    return m_ble->state() == BleWatchManager::ConnectionState::Connected;
}

bool AppController::isScanning() const {
    return m_ble->state() == BleWatchManager::ConnectionState::Scanning;
}

bool AppController::showAllBleDevices() const { return m_ble->showAllDevices(); }

void AppController::setShowAllBleDevices(bool showAll) {
    m_ble->setShowAllDevices(showAll);
    emit scanOptionsChanged();
}

QObject *AppController::discoveredDevices() const { return m_ble->discoveredDevicesModel(); }
QString AppController::deviceName() const { return m_ble->deviceName(); }
QString AppController::deviceAddress() const { return m_ble->deviceAddress(); }
int AppController::batteryLevel() const { return m_ble->batteryLevel(); }
QVariantMap AppController::deviceInfo() const { return m_ble->deviceInfo(); }

int AppController::protocolPreference() const {
    return static_cast<int>(m_ble->protocolPreference());
}

void AppController::setProtocolPreference(int pref) {
    const auto clamped = static_cast<ProtocolPreference>(std::clamp(pref, 0, 2));
    m_ble->setProtocolPreference(clamped);
    saveSettingsState();
}

QString AppController::activeProtocolLabel() const {
    const auto active = FeeaCodec::resolveVersion(m_ble->detectedProtocol(), m_ble->protocolPreference());
    return FeeaCodec::versionLabel(active);
}

QString AppController::detectedProtocolLabel() const {
    return FeeaCodec::versionLabel(m_ble->detectedProtocol());
}

int AppController::mtuSize() const { return m_ble->mtuSize(); }

void AppController::setMtuSize(int mtu) {
    if (m_ble->mtuSize() == std::clamp(mtu, 20, 244)) {
        return;
    }
    m_ble->setMtuSize(mtu);
    emit protocolChanged();
    scheduleSaveSettings();
}

int AppController::writeDelayMs() const { return m_ble->writeDelayMs(); }

void AppController::setWriteDelayMs(int delayMs) {
    if (m_ble->writeDelayMs() == std::clamp(delayMs, 20, 200)) {
        return;
    }
    m_ble->setWriteDelayMs(delayMs);
    emit protocolChanged();
    scheduleSaveSettings();
}

void AppController::setUse24Hour(bool use24h) {
    if (m_use24Hour == use24h) return;
    m_use24Hour = use24h;
    emit timeSettingsChanged();
    emit vitalsChanged();
    saveSettingsState();
    if (isConnected()) {
        m_ble->sendTimeFormat(m_use24Hour);
        emit toastMessage(m_use24Hour ? tr("Watch set to 24-hour clock") : tr("Watch set to 12-hour clock"), false);
    }
}

void AppController::setAutoSyncOnConnect(bool enabled) {
    if (m_autoSyncOnConnect == enabled) return;
    m_autoSyncOnConnect = enabled;
    emit timeSettingsChanged();
    saveSettingsState();
}

QString AppController::lastSyncedTime() const {
    return m_lastSyncedAt.isValid()
        ? m_lastSyncedAt.toString(m_use24Hour ? QStringLiteral("yyyy-MM-dd HH:mm:ss") : QStringLiteral("yyyy-MM-dd hh:mm:ss AP"))
        : tr("Never synced");
}

QString AppController::osBridgePlatform() const { return m_osBridge->platformLabel(); }
bool AppController::osBridgeAvailable() const { return m_osBridge->isAvailable(); }
bool AppController::osBridgeHasPermission() const { return m_osBridge->hasPermission(); }
bool AppController::osMirroringEnabled() const { return m_osBridge->isEnabled(); }

void AppController::setOsMirroringEnabled(bool enabled) {
    m_osBridge->setEnabled(enabled);
    saveSettingsState();
}

void AppController::recheckBluetoothAvailability() {
    refreshBleLocationState();
    const bool ok = m_ble->checkBluetoothAvailability();
    emit toastMessage(m_ble->bluetoothStatusMessage(), !ok);
}

void AppController::refreshBleLocationState() {
#if defined(FITLINK_PLATFORM_ANDROID)
    QJniEnvironment env;
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        env.checkAndClearExceptions();
        return;
    }
    const jboolean needed = QJniObject::callStaticMethod<jboolean>(
        "org/fitlink/watch/FitLinkSystemHelper",
        "isLegacyBleLocationRequired",
        "(Landroid/content/Context;)Z",
        context.object<jobject>()
    );
    if (env.checkAndClearExceptions()) {
        return;
    }
    const bool required = (needed == JNI_TRUE);
    if (m_legacyBleLocationRequired != required) {
        m_legacyBleLocationRequired = required;
        emit bluetoothAvailabilityChanged();
    }
#endif
}

void AppController::openLocationSettings() {
#if defined(FITLINK_PLATFORM_ANDROID)
    QJniEnvironment env;
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        env.checkAndClearExceptions();
        return;
    }
    QJniObject::callStaticMethod<void>(
        "org/fitlink/watch/FitLinkSystemHelper",
        "openLocationSettings",
        "(Landroid/content/Context;)V",
        context.object<jobject>()
    );
    env.checkAndClearExceptions();
#endif
}

void AppController::startScan() { m_ble->startScan(); }
void AppController::stopScan() { m_ble->stopScan(); }
void AppController::connectToDevice(const QString &addressOrId) { m_ble->connectToDevice(addressOrId); }
void AppController::disconnectDevice() { m_ble->disconnectDevice(); }
void AppController::refreshBattery() { m_ble->refreshBattery(); }

void AppController::refreshDeviceInfo() {
    if (!isConnected()) {
        emit toastMessage(tr("Connect a watch before refreshing device information"), true);
        return;
    }
    m_ble->refreshDeviceInfo();
    emit toastMessage(tr("Device information refresh requested"), false);
}

void AppController::triggerFindWatch() {
    if (m_ble->sendFindWatch()) {
        emit toastMessage(tr("Find Watch alert sent"), false);
    }
}

void AppController::syncTimeNow() {
    const QDateTime now = QDateTime::currentDateTime();
    const int offsetMinutes = now.offsetFromUtc() / 60;
    if (m_ble->sendSyncTime(now, offsetMinutes)) {
        m_ble->sendTimeFormat(m_use24Hour);
        m_lastSyncedAt = now;
        emit timeSettingsChanged();
        emit toastMessage(tr("Time synchronized with watch"), false);
    }
}

void AppController::syncCustomTime(const QString &isoDateTime, int utcOffsetMinutes) {
    const QString trimmed = isoDateTime.trimmed();
    const int clampedOffsetMinutes = std::clamp(utcOffsetMinutes, -720, 840);
    static const QRegularExpression explicitTzRe(
        QStringLiteral(R"(T\d{2}:\d{2}(?::\d{2}(?:\.\d+)?)?(?:Z|[+-]\d{2}:?\d{2})$)"),
        QRegularExpression::CaseInsensitiveOption
    );

    QDateTime dt;
    if (explicitTzRe.match(trimmed).hasMatch()) {
        dt = QDateTime::fromString(trimmed, Qt::ISODate);
    } else {
        // Interpret wall-clock date/time in the user's selected UTC offset rather than host OS timezone
        const QDateTime naive = QDateTime::fromString(trimmed, Qt::ISODate);
        if (naive.isValid()) {
            dt = QDateTime(naive.date(), naive.time(), QTimeZone(clampedOffsetMinutes * 60));
        }
    }

    if (!dt.isValid()) {
        emit toastMessage(tr("Invalid custom date/time format"), true);
        return;
    }
    if (m_ble->sendSyncTime(dt, clampedOffsetMinutes)) {
        m_ble->sendTimeFormat(m_use24Hour);
        m_lastSyncedAt = dt;
        emit timeSettingsChanged();
        emit toastMessage(tr("Custom time pushed to watch"), false);
    }
}

int AppController::notificationFormat() const {
    return static_cast<int>(m_ble->notificationFormat());
}

QStringList AppController::notificationFormatLabels() const {
    return FeeaCodec::notificationFormatLabels();
}

int AppController::maxNotificationBytes() const {
    const auto active = FeeaCodec::resolveVersion(m_ble->detectedProtocol(), m_ble->protocolPreference());
    const QString fw = m_ble->deviceInfo().value(QStringLiteral("firmware")).toString();
    return FeeaCodec::maxNotificationTextBytes(active, fw);
}

void AppController::setNotificationFormat(int format) {
    const int clamped = std::clamp(format, 0, NotificationFormatCount - 1);
    const auto next = static_cast<NotificationFormat>(clamped);
    if (m_ble->notificationFormat() == next) {
        return;
    }
    m_ble->setNotificationFormat(next);
    emit notificationFormatChanged();
    saveSettingsState();
}

bool AppController::preferWriteNoResponse() const {
    return m_ble->preferWriteNoResponse();
}

void AppController::setPreferWriteNoResponse(bool prefer) {
    if (m_ble->preferWriteNoResponse() == prefer) {
        return;
    }
    m_ble->setPreferWriteNoResponse(prefer);
    saveSettingsState();
}

bool AppController::hasAlertNotificationService() const {
    return m_ble->hasAlertNotificationService();
}

static WatchAppIcon toWatchIcon(int iconId) {
    if (iconId == 0x80 || iconId == 0xFF) {
        return WatchAppIcon::OtherAll;
    }
    return static_cast<WatchAppIcon>(std::clamp(iconId, 0, 15));
}

void AppController::sendManualNotification(int iconId, const QString &title, const QString &body) {
    if (title.trimmed().isEmpty() && body.trimmed().isEmpty()) {
        emit toastMessage(tr("Enter a title or message body before sending"), true);
        return;
    }
    const auto icon = toWatchIcon(iconId);
    if (m_ble->sendNotification(icon, title, body)) {
        emit toastMessage(tr("Notification pushed to watch"), false);
    }
}

void AppController::testAllNotificationFormats(int iconId, const QString &title, const QString &body) {
    if (!isConnected()) {
        emit toastMessage(tr("Connect a watch before testing notification formulas"), true);
        return;
    }
    if (m_isTestingFormats) {
        stopFormatTest();
        return;
    }
    m_formatTestIcon = toWatchIcon(iconId);
    m_formatTestTitle = title.trimmed().isEmpty() ? QStringLiteral("FitLink") : title.trimmed();
    m_formatTestBody = body.trimmed().isEmpty() ? QStringLiteral("Hi") : body.trimmed();
    m_formatTestIndex = 1;
    m_isTestingFormats = true;
    const QString firstLabel = FeeaCodec::notificationFormatLabel(NotificationFormat::Standard);
    m_formatTestStatus = tr("Testing 1/%1: %2").arg(NotificationFormatCount).arg(firstLabel);
    emit formatTestChanged();

    m_ble->sendNotification(
        m_formatTestIcon,
        QStringLiteral("%1 #1").arg(m_formatTestTitle),
        m_formatTestBody,
        0
    );
    m_formatTestTimer.start();
}

void AppController::stopFormatTest() {
    m_formatTestTimer.stop();
    if (m_isTestingFormats || !m_formatTestStatus.isEmpty()) {
        m_isTestingFormats = false;
        m_formatTestStatus.clear();
        emit formatTestChanged();
    }
}

int AppController::utf8ByteLength(const QString &title, const QString &body) const {
    QString formatted = (!title.trimmed().isEmpty() && !body.trimmed().isEmpty())
        ? title.trimmed() + QStringLiteral(":") + body.trimmed()
        : (title.trimmed().isEmpty() ? body.trimmed() : title.trimmed());
    return formatted.toUtf8().size();
}

int AppController::estimatedChunkCount(const QString &title, const QString &body) const {
    const int bytes = std::min(maxNotificationBytes(), utf8ByteLength(title, body)) + 6; // header (5) + icon (1)
    const int mtu = std::max(20, m_ble->mtuSize());
    return std::max(1, (bytes + mtu - 1) / mtu);
}

void AppController::saveTemplate(int iconId, const QString &title, const QString &body) {
    if (title.trimmed().isEmpty() && body.trimmed().isEmpty()) {
        return;
    }
    QVariantMap tpl;
    tpl[QStringLiteral("id")] = QUuid::createUuid().toString(QUuid::WithoutBraces);
    tpl[QStringLiteral("iconId")] = static_cast<int>(toWatchIcon(iconId));
    tpl[QStringLiteral("title")] = title.trimmed();
    tpl[QStringLiteral("body")] = body.trimmed();
    m_templates.prepend(tpl);
    emit templatesChanged();
    scheduleSaveJsonState();
    emit toastMessage(tr("Saved notification template"), false);
}

void AppController::deleteTemplate(const QString &templateId) {
    for (int i = 0; i < m_templates.size(); ++i) {
        if (m_templates.at(i).toMap().value(QStringLiteral("id")).toString() == templateId) {
            m_templates.removeAt(i);
            emit templatesChanged();
            scheduleSaveJsonState();
            return;
        }
    }
}

void AppController::toggleAppFilter(const QString &appId, bool enabled) {
    for (int i = 0; i < m_appFilters.size(); ++i) {
        QVariantMap item = m_appFilters.at(i).toMap();
        if (item.value(QStringLiteral("appId")).toString() == appId) {
            item[QStringLiteral("enabled")] = enabled;
            m_appFilters[i] = item;
            emit appFiltersChanged();
            scheduleSaveJsonState();
            return;
        }
    }
}

void AppController::openOsNotificationSettings() { m_osBridge->openPermissionSettings(); }
void AppController::refreshOsNotificationPermission() { m_osBridge->refreshPermissionState(); }

qint64 AppController::computeNextRunMs(const QString &mode, const QString &targetHHMM, int intervalMinutes) const {
    const QDateTime now = QDateTime::currentDateTime();
    if (mode == QStringLiteral("interval")) {
        return now.addSecs(std::max(1, intervalMinutes) * 60).toMSecsSinceEpoch();
    }
    const QTime targetTime = QTime::fromString(targetHHMM, QStringLiteral("HH:mm"));
    if (!targetTime.isValid()) {
        return now.addSecs(300).toMSecsSinceEpoch();
    }
    QDateTime next(now.date(), targetTime);
    if (next <= now) {
        next = next.addDays(1);
    }
    return next.toMSecsSinceEpoch();
}

void AppController::addScheduledAlert(int iconId,
                                      const QString &title,
                                      const QString &body,
                                      const QString &mode,
                                      const QString &targetTimeHHMM,
                                      int intervalMinutes) {
    if (title.trimmed().isEmpty()) {
        emit toastMessage(tr("Alert title is required"), true);
        return;
    }
    QVariantMap alert;
    alert[QStringLiteral("id")] = QUuid::createUuid().toString(QUuid::WithoutBraces);
    alert[QStringLiteral("iconId")] = static_cast<int>(toWatchIcon(iconId));
    alert[QStringLiteral("title")] = title.trimmed();
    alert[QStringLiteral("body")] = body.trimmed();
    alert[QStringLiteral("mode")] = (mode == QStringLiteral("interval")) ? QStringLiteral("interval") : QStringLiteral("once");
    alert[QStringLiteral("targetTime")] = targetTimeHHMM;
    alert[QStringLiteral("intervalMinutes")] = std::max(1, intervalMinutes);
    alert[QStringLiteral("enabled")] = true;
    alert[QStringLiteral("nextRunMs")] = computeNextRunMs(alert[QStringLiteral("mode")].toString(), targetTimeHHMM, intervalMinutes);

    m_scheduledAlerts.prepend(alert);
    emit scheduledAlertsChanged();
    rearmSchedulerTimer();
    scheduleSaveJsonState();
    emit toastMessage(tr("Scheduled alert added"), false);
}

void AppController::toggleScheduledAlert(const QString &alertId, bool enabled) {
    for (int i = 0; i < m_scheduledAlerts.size(); ++i) {
        QVariantMap alert = m_scheduledAlerts.at(i).toMap();
        if (alert.value(QStringLiteral("id")).toString() == alertId) {
            alert[QStringLiteral("enabled")] = enabled;
            if (enabled) {
                alert[QStringLiteral("nextRunMs")] = computeNextRunMs(
                    alert.value(QStringLiteral("mode")).toString(),
                    alert.value(QStringLiteral("targetTime")).toString(),
                    alert.value(QStringLiteral("intervalMinutes")).toInt()
                );
            }
            m_scheduledAlerts[i] = alert;
            emit scheduledAlertsChanged();
            rearmSchedulerTimer();
            scheduleSaveJsonState();
            return;
        }
    }
}

void AppController::deleteScheduledAlert(const QString &alertId) {
    for (int i = 0; i < m_scheduledAlerts.size(); ++i) {
        if (m_scheduledAlerts.at(i).toMap().value(QStringLiteral("id")).toString() == alertId) {
            m_scheduledAlerts.removeAt(i);
            emit scheduledAlertsChanged();
            rearmSchedulerTimer();
            scheduleSaveJsonState();
            return;
        }
    }
}

void AppController::fireScheduledAlertNow(const QString &alertId) {
    for (const auto &v : m_scheduledAlerts) {
        const QVariantMap alert = v.toMap();
        if (alert.value(QStringLiteral("id")).toString() == alertId) {
            sendManualNotification(
                alert.value(QStringLiteral("iconId")).toInt(),
                alert.value(QStringLiteral("title")).toString(),
                alert.value(QStringLiteral("body")).toString()
            );
            return;
        }
    }
}

void AppController::clearPacketLog() {
    m_packetLogModel.clear();
    emit packetLogChanged();
}

void AppController::setDistanceUnit(const QString &unit) {
    const QString normalized = (unit == QStringLiteral("mi")) ? QStringLiteral("mi") : QStringLiteral("km");
    if (m_distanceUnit == normalized) {
        return;
    }
    m_distanceUnit = normalized;
    emit activityChanged();
    saveSettingsState();
}

void AppController::setDailyDistanceGoalMeters(int meters) {
    const int clamped = std::clamp(meters, 1000, 50000);
    if (m_dailyDistanceGoalMeters == clamped) {
        return;
    }
    m_dailyDistanceGoalMeters = clamped;
    emit activityChanged();
    saveSettingsState();
}

int AppController::todaySteps() const {
    const QString key = QDate::currentDate().toString(Qt::ISODate);
    if (!m_dailyActivityByDate.contains(key)) {
        return -1;
    }
    return m_dailyActivityByDate.value(key).toMap().value(QStringLiteral("steps"), 0).toInt();
}

int AppController::todayDistanceMeters() const {
    const QString key = QDate::currentDate().toString(Qt::ISODate);
    if (!m_dailyActivityByDate.contains(key)) {
        return -1;
    }
    return m_dailyActivityByDate.value(key).toMap().value(QStringLiteral("distanceMeters"), 0).toInt();
}

QVariantList AppController::weeklyActivity() const {
    const QDate today = QDate::currentDate();
    if (m_weeklyCacheValid && m_cachedWeeklyDate == today) {
        return m_cachedWeeklyActivity;
    }

    const int daysSinceMonday = today.dayOfWeek() - 1; // Qt::Monday == 1
    const QDate monday = today.addDays(-daysSinceMonday);

    static const char *shortNames[7] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    static const char *fullNames[7] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };

    QVariantList result;
    result.reserve(7);
    for (int i = 0; i < 7; ++i) {
        const QDate day = monday.addDays(i);
        const QString key = day.toString(Qt::ISODate);
        const bool hasData = m_dailyActivityByDate.contains(key);
        const QVariantMap stored = m_dailyActivityByDate.value(key).toMap();

        QVariantMap row;
        row[QStringLiteral("dateKey")] = key;
        row[QStringLiteral("dayShort")] = QString::fromLatin1(shortNames[i]);
        row[QStringLiteral("dayFull")] = QString::fromLatin1(fullNames[i]);
        row[QStringLiteral("dateLabel")] = day.toString(QStringLiteral("MMM d"));
        row[QStringLiteral("isToday")] = (day == today);
        row[QStringLiteral("hasData")] = hasData;
        row[QStringLiteral("steps")] = hasData ? stored.value(QStringLiteral("steps"), 0).toInt() : 0;
        row[QStringLiteral("distanceMeters")] = hasData ? stored.value(QStringLiteral("distanceMeters"), 0).toInt() : 0;
        result.append(row);
    }

    m_cachedWeeklyActivity = result;
    m_cachedWeeklyDate = today;
    m_weeklyCacheValid = true;
    return m_cachedWeeklyActivity;
}

QString AppController::heartRateUpdatedAt() const {
    return m_heartRateUpdatedAt.isValid()
        ? m_heartRateUpdatedAt.toString(m_use24Hour ? QStringLiteral("HH:mm") : QStringLiteral("hh:mm AP"))
        : tr("No reading");
}

QString AppController::spo2UpdatedAt() const {
    return m_spo2UpdatedAt.isValid()
        ? m_spo2UpdatedAt.toString(m_use24Hour ? QStringLiteral("HH:mm") : QStringLiteral("hh:mm AP"))
        : tr("No reading");
}

QString AppController::bloodPressureUpdatedAt() const {
    return m_bloodPressureUpdatedAt.isValid()
        ? m_bloodPressureUpdatedAt.toString(m_use24Hour ? QStringLiteral("HH:mm") : QStringLiteral("hh:mm AP"))
        : tr("No reading");
}

QString AppController::lastActivitySyncText() const {
    return m_lastActivitySyncedAt.isValid()
        ? tr("Synced %1").arg(m_lastActivitySyncedAt.toString(m_use24Hour ? QStringLiteral("HH:mm:ss") : QStringLiteral("hh:mm:ss AP")))
        : tr("Not synced yet");
}

QString AppController::formatDistance(int meters) const {
    const double km = static_cast<double>(std::max(0, meters)) / 1000.0;
    const double val = (m_distanceUnit == QStringLiteral("mi")) ? (km * 0.621371) : km;
    return QString::number(val, 'f', 2);
}

QString AppController::formatDistanceWithUnit(int meters) const {
    return QStringLiteral("%1 %2").arg(formatDistance(meters), m_distanceUnit);
}

int AppController::currentYear() const {
    return QDate::currentDate().year();
}

int AppController::currentMonth() const {
    return QDate::currentDate().month();
}

int AppController::dailyStepGoal() const {
    // Equivalent daily step target derived from dailyDistanceGoalMeters (~0.75m stride)
    return std::max(1000, static_cast<int>(std::lround(static_cast<double>(m_dailyDistanceGoalMeters) / 0.75)));
}

QString AppController::formatCompactSteps(int steps) const {
    if (steps <= 0) {
        return QStringLiteral("--");
    }
    if (steps >= 10000) {
        return QStringLiteral("%1k").arg(static_cast<int>(std::lround(steps / 1000.0)));
    }
    if (steps >= 1000) {
        const double k = static_cast<double>(steps) / 1000.0;
        return QStringLiteral("%1k").arg(QString::number(k, 'f', 1));
    }
    return QString::number(steps);
}

QString AppController::monthTitle(int year, int month) const {
    const QDate first(year, std::clamp(month, 1, 12), 1);
    if (!first.isValid()) {
        return QDate::currentDate().toString(QStringLiteral("MMMM yyyy"));
    }
    return first.toString(QStringLiteral("MMMM yyyy"));
}

QVariantList AppController::monthlyActivity(int year, int month) const {
    const int safeMonth = std::clamp(month, 1, 12);
    const QDate firstOfMonth(year, safeMonth, 1);
    if (!firstOfMonth.isValid()) {
        return {};
    }

    const QDate today = QDate::currentDate();
    const int daysInMonth = firstOfMonth.daysInMonth();
    const int leadingEmpty = firstOfMonth.dayOfWeek() - 1; // Monday == 1 -> 0 leading pads
    const int stepGoal = dailyStepGoal();

    static const char *shortNames[7] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    static const char *fullNames[7] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };

    QVariantList cells;
    cells.reserve(leadingEmpty + daysInMonth);

    for (int i = 0; i < leadingEmpty; ++i) {
        QVariantMap pad;
        pad[QStringLiteral("isPadding")] = true;
        pad[QStringLiteral("dateKey")] = QString();
        pad[QStringLiteral("dayNumber")] = 0;
        pad[QStringLiteral("steps")] = 0;
        pad[QStringLiteral("distanceMeters")] = 0;
        pad[QStringLiteral("hasData")] = false;
        pad[QStringLiteral("isToday")] = false;
        pad[QStringLiteral("isFuture")] = false;
        pad[QStringLiteral("goalProgress")] = 0.0;
        pad[QStringLiteral("goalPercent")] = 0;
        pad[QStringLiteral("metGoal")] = false;
        cells.append(pad);
    }

    for (int dayNum = 1; dayNum <= daysInMonth; ++dayNum) {
        const QDate date(year, safeMonth, dayNum);
        const QString key = date.toString(Qt::ISODate);
        const bool hasData = m_dailyActivityByDate.contains(key);
        const QVariantMap stored = m_dailyActivityByDate.value(key).toMap();
        const int steps = hasData ? stored.value(QStringLiteral("steps"), 0).toInt() : 0;
        const int dist = hasData ? stored.value(QStringLiteral("distanceMeters"), 0).toInt() : 0;

        const double stepRatio = (stepGoal > 0) ? (static_cast<double>(steps) / static_cast<double>(stepGoal)) : 0.0;
        const double distRatio = (m_dailyDistanceGoalMeters > 0)
            ? (static_cast<double>(dist) / static_cast<double>(m_dailyDistanceGoalMeters))
            : 0.0;
        const double rawRatio = (dist > 0) ? std::max(stepRatio, distRatio) : stepRatio;
        const double clampedProgress = std::clamp(rawRatio, 0.0, 1.0);
        const int goalPct = static_cast<int>(std::lround(rawRatio * 100.0));
        const int dowIdx = std::clamp(date.dayOfWeek() - 1, 0, 6);

        QVariantMap cell;
        cell[QStringLiteral("isPadding")] = false;
        cell[QStringLiteral("dateKey")] = key;
        cell[QStringLiteral("dayNumber")] = dayNum;
        cell[QStringLiteral("dayShort")] = QString::fromLatin1(shortNames[dowIdx]);
        cell[QStringLiteral("dayFull")] = QString::fromLatin1(fullNames[dowIdx]);
        cell[QStringLiteral("dateLabel")] = date.toString(QStringLiteral("MMM d"));
        cell[QStringLiteral("steps")] = steps;
        cell[QStringLiteral("compactSteps")] = formatCompactSteps(steps);
        cell[QStringLiteral("distanceMeters")] = dist;
        cell[QStringLiteral("hasData")] = hasData && (steps > 0 || dist > 0);
        cell[QStringLiteral("isToday")] = (date == today);
        cell[QStringLiteral("isFuture")] = (date > today);
        cell[QStringLiteral("goalProgress")] = clampedProgress;
        cell[QStringLiteral("goalPercent")] = goalPct;
        cell[QStringLiteral("metGoal")] = (hasData && (steps >= stepGoal || dist >= m_dailyDistanceGoalMeters));
        cells.append(cell);
    }

    return cells;
}

void AppController::refreshActivity() {
    if (!isConnected()) {
        emit toastMessage(tr("Connect a watch before refreshing activity data"), true);
        return;
    }
    m_activitySyncTimeoutTimer.stop();
    m_isSyncingActivity = true;
    emit activityChanged();
    if (m_ble->requestHealthSync()) {
        m_lastActivitySyncedAt = QDateTime::currentDateTime();
        emit vitalsChanged();
        emit toastMessage(tr("Syncing today and previous days from watch"), false);
        // Cancellable fallback safety timeout covering full multi-day opcode probing
        m_activitySyncTimeoutTimer.start();
    } else {
        m_isSyncingActivity = false;
        emit activityChanged();
    }
}

void AppController::onHealthSyncFinished(int pastDaysSynced) {
    m_activitySyncTimeoutTimer.stop();
    if (m_isSyncingActivity) {
        m_isSyncingActivity = false;
        emit activityChanged();
    }
    if (pastDaysSynced > 0) {
        emit toastMessage(
            tr("Synced today + %1 previous %2 from watch")
                .arg(pastDaysSynced)
                .arg(pastDaysSynced == 1 ? tr("day") : tr("days")),
            false
        );
    } else {
        emit toastMessage(
            tr("Synced today's steps · No past-day reply received (check Device packet log)"),
            false
        );
    }
}

bool AppController::startSingleHeartRateReading(bool silentToast) {
    if (!isConnected()) {
        return false;
    }
    if (m_ble->requestHeartRateReading()) {
        m_hrLoopDelayTimer.stop();
        m_isMeasuringHeartRate = true;
        m_hrMeasureTimer.start(kHrStartupTimeoutMs);
        emit vitalsChanged();
        if (!silentToast) {
            emit toastMessage(tr("Heart rate reading started on watch"), false);
        }
        return true;
    }
    return false;
}

void AppController::resetContinuousHeartRate(bool notifyUser) {
    m_hrMeasureTimer.stop();
    m_hrLoopDelayTimer.stop();
    m_hrTapTimestamps.clear();
    const bool wasActive = m_isContinuousHeartRate;
    const bool wasMeasuring = m_isMeasuringHeartRate;
    m_isMeasuringHeartRate = false;
    m_isContinuousHeartRate = false;
    m_hrContinuousStep = 0;
    if (wasActive || wasMeasuring) {
        emit vitalsChanged();
        if (wasActive && notifyUser) {
            emit toastMessage(tr("Continuous heart rate monitoring stopped"), false);
        }
    }
}

void AppController::stopContinuousHeartRate() {
    resetContinuousHeartRate(true);
}

void AppController::measureHeartRate() {
    if (!isConnected()) {
        emit toastMessage(tr("Connect a watch before measuring heart rate"), true);
        return;
    }

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    QList<qint64> recentTaps;
    for (qint64 ts : std::as_const(m_hrTapTimestamps)) {
        if (nowMs - ts <= 2500) {
            recentTaps.append(ts);
        }
    }
    recentTaps.append(nowMs);
    m_hrTapTimestamps = recentTaps;

    // 3 or 4 rapid taps activate the 4-reading continuous monitoring loop
    if (static_cast<int>(m_hrTapTimestamps.size()) >= 3 && !m_isContinuousHeartRate) {
        m_hrTapTimestamps.clear();
        m_isContinuousHeartRate = true;
        m_hrContinuousStep = 1;
        emit vitalsChanged();
        emit toastMessage(tr("Continuous monitoring active (%1 readings)").arg(kContinuousHrReadings), false);
        if (!m_isMeasuringHeartRate) {
            if (!startSingleHeartRateReading(true)) {
                resetContinuousHeartRate(false);
            }
        }
        return;
    }

    // Ignore extra rapid taps (e.g., 4th tap) while already measuring or looping
    if (m_isContinuousHeartRate || m_isMeasuringHeartRate) {
        return;
    }

    startSingleHeartRateReading(false);
}

void AppController::measureSpo2() {
    if (!isConnected()) {
        emit toastMessage(tr("Connect a watch before measuring SpO2"), true);
        return;
    }
    if (m_ble->requestSpo2Reading()) {
        m_isMeasuringSpo2 = true;
        m_spo2MeasureTimer.start();
        emit vitalsChanged();
        emit toastMessage(tr("SpO2 reading started on watch"), false);
    }
}

void AppController::measureBloodPressure() {
    if (!isConnected()) {
        emit toastMessage(tr("Connect a watch before measuring blood pressure"), true);
        return;
    }
    if (m_ble->requestBloodPressureReading()) {
        m_isMeasuringBloodPressure = true;
        m_bpMeasureTimer.start();
        emit vitalsChanged();
        emit toastMessage(tr("Blood pressure reading started on watch"), false);
    }
}

void AppController::onBleStateChanged(BleWatchManager::ConnectionState state) {
    emit connectionStateChanged();
    if (state == BleWatchManager::ConnectionState::Connected) {
        if (m_autoSyncOnConnect) {
            // Brief settle delay so post-connect 0x5A protocol detection completes before 0x31 time sync
            m_autoSyncTimer.start();
        }
        return;
    }

    m_autoSyncTimer.stop();
    stopFormatTest();
    bool vitalsUpdated = false;
    bool activityUpdated = false;
    if (m_isMeasuringHeartRate) {
        m_hrMeasureTimer.stop();
        m_isMeasuringHeartRate = false;
        vitalsUpdated = true;
    }
    if (m_isContinuousHeartRate || m_hrLoopDelayTimer.isActive()) {
        m_hrLoopDelayTimer.stop();
        m_isContinuousHeartRate = false;
        m_hrContinuousStep = 0;
        m_hrTapTimestamps.clear();
        vitalsUpdated = true;
    }
    if (m_isMeasuringSpo2) {
        m_spo2MeasureTimer.stop();
        m_isMeasuringSpo2 = false;
        vitalsUpdated = true;
    }
    if (m_isMeasuringBloodPressure) {
        m_bpMeasureTimer.stop();
        m_isMeasuringBloodPressure = false;
        vitalsUpdated = true;
    }
    if (m_isSyncingActivity || m_activitySyncTimeoutTimer.isActive()) {
        m_activitySyncTimeoutTimer.stop();
        m_isSyncingActivity = false;
        activityUpdated = true;
    }
    if (vitalsUpdated) {
        emit vitalsChanged();
    }
    if (activityUpdated) {
        emit activityChanged();
    }
}

void AppController::onActivityDataReceived(int dayOffset, int steps, int distanceMeters) {
    const QDate targetDate = QDate::currentDate().addDays(-std::clamp(dayOffset, 0, 30));
    const QString key = targetDate.toString(Qt::ISODate);
    const int cleanSteps = std::max(0, steps);
    const int cleanDist = std::max(0, distanceMeters);

    const bool hasExisting = m_dailyActivityByDate.contains(key);
    const QVariantMap existing = hasExisting ? m_dailyActivityByDate.value(key).toMap() : QVariantMap();
    const int prevSteps = hasExisting ? existing.value(QStringLiteral("steps"), 0).toInt() : 0;
    const int prevDist = hasExisting ? existing.value(QStringLiteral("distanceMeters"), 0).toInt() : 0;

    // Keep existing non-zero totals if an idle or trailing zero packet arrives for the same date.
    if (cleanSteps == 0 && cleanDist == 0 && (prevSteps > 0 || prevDist > 0)) {
        return;
    }

    const int nextSteps = (cleanSteps > 0) ? cleanSteps : prevSteps;
    const int nextDist = (cleanDist > 0) ? cleanDist : prevDist;
    m_lastActivitySyncedAt = QDateTime::currentDateTime();
    emit vitalsChanged();

    if (hasExisting && nextSteps == prevSteps && nextDist == prevDist) {
        scheduleSaveJsonState();
        return;
    }

    QVariantMap entry;
    entry[QStringLiteral("steps")] = nextSteps;
    entry[QStringLiteral("distanceMeters")] = nextDist;
    m_dailyActivityByDate[key] = entry;
    invalidateWeeklyActivityCache();
    emit activityChanged();
    scheduleSaveJsonState();
}

void AppController::onHeartRateReceived(int bpm) {
    if (bpm < 30 || bpm > 220) {
        return;
    }
    // Stream has started arriving - cancel the initial startup-wait timeout
    m_hrMeasureTimer.stop();
    m_latestHeartRate = bpm;
    m_heartRateUpdatedAt = QDateTime::currentDateTime();
    m_heartRateSamples.append(bpm);
    while (m_heartRateSamples.size() > 12) {
        m_heartRateSamples.removeFirst();
    }
    m_lastActivitySyncedAt = m_heartRateUpdatedAt;

    if (m_isContinuousHeartRate && m_isMeasuringHeartRate) {
        // Stay on the current step while the watch is streaming samples;
        // restart the idle timer on each packet so the next cycle only starts after the stream ends.
        m_hrLoopDelayTimer.start(kHrStreamEndIdleMs);
    } else {
        m_isMeasuringHeartRate = false;
    }

    emit vitalsChanged();
    scheduleSaveJsonState();
}

void AppController::onSpo2Received(int percent) {
    if (percent < 70 || percent > 100) {
        return;
    }
    m_spo2MeasureTimer.stop();
    m_isMeasuringSpo2 = false;
    m_latestSpo2 = percent;
    m_spo2UpdatedAt = QDateTime::currentDateTime();
    m_spo2Samples.append(percent);
    while (m_spo2Samples.size() > 12) {
        m_spo2Samples.removeFirst();
    }
    m_lastActivitySyncedAt = m_spo2UpdatedAt;
    emit vitalsChanged();
    scheduleSaveJsonState();
}

void AppController::onBloodPressureReceived(int systolic, int diastolic) {
    if (systolic < 70 || systolic > 240 || diastolic < 40 || diastolic > 150 || systolic <= diastolic) {
        return;
    }
    m_bpMeasureTimer.stop();
    m_isMeasuringBloodPressure = false;
    m_latestSystolic = systolic;
    m_latestDiastolic = diastolic;
    m_bloodPressureUpdatedAt = QDateTime::currentDateTime();

    QVariantMap sample;
    sample[QStringLiteral("systolic")] = systolic;
    sample[QStringLiteral("diastolic")] = diastolic;
    m_bloodPressureSamples.append(sample);
    while (m_bloodPressureSamples.size() > 12) {
        m_bloodPressureSamples.removeFirst();
    }
    m_lastActivitySyncedAt = m_bloodPressureUpdatedAt;
    emit vitalsChanged();
    scheduleSaveJsonState();
}

void AppController::onWatchActionReceived(int actionCode) {
    if (actionCode == FeeaCodec::WatchActionRejectCall) {
        const bool ended = m_osBridge && m_osBridge->endIncomingCall();
        emit toastMessage(
            ended ? tr("Call rejected from watch")
                  : tr("Watch button pressed: Reject / Cut Call (0x67 03)"),
            false
        );
        return;
    }
    const QString hex = QStringLiteral("%1").arg(actionCode & 0xFF, 2, 16, QLatin1Char('0')).toUpper();
    emit toastMessage(tr("Watch control event received (0x67 %1)").arg(hex), false);
}

void AppController::ensureCurrentWeekBuckets() {
    // Retain up to 365 days (12 months) of synced daily step history for the Monthly Calendar view
    const QDate cutoff = QDate::currentDate().addDays(-365);
    const QStringList keys = m_dailyActivityByDate.keys();
    for (const QString &k : keys) {
        const QDate d = QDate::fromString(k, Qt::ISODate);
        if (!d.isValid() || d < cutoff) {
            m_dailyActivityByDate.remove(k);
        }
    }
    invalidateWeeklyActivityCache();
}

void AppController::onPacketLogged(const QString &direction,
                                   const QString &actionLabel,
                                   const QString &protocolLabel,
                                   const QString &hexPreview,
                                   int chunkCount,
                                   const QString &status) {
    PacketLogModel::Entry entry;
    entry.timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    entry.direction = direction;
    entry.actionLabel = actionLabel;
    entry.protocolLabel = protocolLabel;
    entry.hexPreview = hexPreview;
    entry.chunkCount = chunkCount;
    entry.status = status;

    m_packetLogModel.prependEntry(std::move(entry), 100);
    emit packetLogChanged();
}

void AppController::onOsNotificationReceived(const QString &appId,
                                             const QString &appName,
                                             const QString &title,
                                             const QString &body) {
    const QString cleanId = appId.trimmed();
    const QString cleanName = appName.trimmed();
    if (cleanId.isEmpty() && cleanName.isEmpty()) {
        return;
    }

    // Check if an explicit app filter rule exists; auto-register newly seen apps as enabled.
    bool allowed = true;
    bool known = false;
    WatchAppIcon mappedIcon = FeeaCodec::mapAppNameToIcon(cleanId + QStringLiteral(" ") + cleanName);

    // Pass 1: Exact match on appId or displayName
    for (const auto &v : std::as_const(m_appFilters)) {
        const QVariantMap rule = v.toMap();
        const QString ruleId = rule.value(QStringLiteral("appId")).toString().trimmed();
        const QString ruleName = rule.value(QStringLiteral("displayName")).toString().trimmed();
        if ((!ruleId.isEmpty() && !cleanId.isEmpty() && ruleId.compare(cleanId, Qt::CaseInsensitive) == 0)
            || (!ruleName.isEmpty() && !cleanName.isEmpty() && ruleName.compare(cleanName, Qt::CaseInsensitive) == 0)) {
            known = true;
            allowed = rule.value(QStringLiteral("enabled")).toBool();
            mappedIcon = static_cast<WatchAppIcon>(rule.value(QStringLiteral("iconId")).toInt());
            break;
        }
    }

    // Pass 2: Safe non-empty token/package substring match (minimum 3 characters to prevent wildcard collisions)
    if (!known) {
        for (const auto &v : std::as_const(m_appFilters)) {
            const QVariantMap rule = v.toMap();
            const QString ruleId = rule.value(QStringLiteral("appId")).toString().trimmed();
            const QString ruleName = rule.value(QStringLiteral("displayName")).toString().trimmed();
            const bool idMatch = (ruleId.size() >= 3 && !cleanId.isEmpty()
                                  && cleanId.contains(ruleId, Qt::CaseInsensitive));
            const bool nameMatch = (ruleName.size() >= 4 && !cleanName.isEmpty()
                                    && cleanName.contains(ruleName, Qt::CaseInsensitive));
            if (idMatch || nameMatch) {
                known = true;
                allowed = rule.value(QStringLiteral("enabled")).toBool();
                mappedIcon = static_cast<WatchAppIcon>(rule.value(QStringLiteral("iconId")).toInt());
                break;
            }
        }
    }

    if (!known) {
        QVariantMap newRule;
        newRule[QStringLiteral("appId")] = cleanId.isEmpty() ? cleanName.toLower() : cleanId;
        newRule[QStringLiteral("displayName")] = cleanName.isEmpty() ? cleanId : cleanName;
        newRule[QStringLiteral("iconId")] = static_cast<int>(mappedIcon);
        newRule[QStringLiteral("enabled")] = true;
        m_appFilters.append(newRule);
        emit appFiltersChanged();
        scheduleSaveJsonState();
    }

    if (allowed && isConnected()) {
        m_ble->sendNotification(mappedIcon, title.isEmpty() ? (cleanName.isEmpty() ? cleanId : cleanName) : title, body);
    }
}

void AppController::rearmSchedulerTimer() {
    m_schedulerTimer.stop();
    qint64 earliestMs = std::numeric_limits<qint64>::max();
    for (const auto &v : std::as_const(m_scheduledAlerts)) {
        const QVariantMap alert = v.toMap();
        if (!alert.value(QStringLiteral("enabled")).toBool()) {
            continue;
        }
        const qint64 nextRunMs = alert.value(QStringLiteral("nextRunMs")).toLongLong();
        if (nextRunMs > 0 && nextRunMs < earliestMs) {
            earliestMs = nextRunMs;
        }
    }
    if (earliestMs == std::numeric_limits<qint64>::max()) {
        return;
    }
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const int delayMs = static_cast<int>(std::clamp<qint64>(
        earliestMs - nowMs,
        0LL,
        static_cast<qint64>(std::numeric_limits<int>::max())
    ));
    m_schedulerTimer.start(delayMs);
}

void AppController::onSchedulerTick() {
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    bool changed = false;

    for (int i = 0; i < m_scheduledAlerts.size(); ++i) {
        QVariantMap alert = m_scheduledAlerts.at(i).toMap();
        if (!alert.value(QStringLiteral("enabled")).toBool()) {
            continue;
        }
        const qint64 nextRunMs = alert.value(QStringLiteral("nextRunMs")).toLongLong();
        if (nextRunMs > 0 && nowMs >= nextRunMs) {
            if (isConnected()) {
                m_ble->sendNotification(
                    static_cast<WatchAppIcon>(alert.value(QStringLiteral("iconId")).toInt()),
                    alert.value(QStringLiteral("title")).toString(),
                    alert.value(QStringLiteral("body")).toString()
                );
            }
            if (alert.value(QStringLiteral("mode")).toString() == QStringLiteral("interval")) {
                alert[QStringLiteral("nextRunMs")] = nowMs + std::max(1, alert.value(QStringLiteral("intervalMinutes")).toInt()) * 60000LL;
            } else {
                alert[QStringLiteral("enabled")] = false;
            }
            m_scheduledAlerts[i] = alert;
            changed = true;
        }
    }

    rearmSchedulerTimer();
    if (changed) {
        emit scheduledAlertsChanged();
        scheduleSaveJsonState();
    }
}

QString AppController::stateFilePath() const {
    const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dirPath);
    return dirPath + QStringLiteral("/fitlink-state.json");
}

void AppController::seedDefaultFiltersAndTemplates() {
    if (m_appFilters.isEmpty()) {
        auto addRule = [this](const QString &id, const QString &name, WatchAppIcon icon, bool enabled) {
            QVariantMap m;
            m[QStringLiteral("appId")] = id;
            m[QStringLiteral("displayName")] = name;
            m[QStringLiteral("iconId")] = static_cast<int>(icon);
            m[QStringLiteral("enabled")] = enabled;
            m_appFilters.append(m);
        };
        addRule(QStringLiteral("whatsapp"), QStringLiteral("WhatsApp"), WatchAppIcon::WhatsApp, true);
        addRule(QStringLiteral("telegram"), QStringLiteral("Telegram"), WatchAppIcon::Telegram, true);
        addRule(QStringLiteral("gmail"), QStringLiteral("Gmail / Thunderbird"), WatchAppIcon::Gmail, true);
        addRule(QStringLiteral("slack"), QStringLiteral("Slack"), WatchAppIcon::Slack, true);
        addRule(QStringLiteral("calendar"), QStringLiteral("Calendar"), WatchAppIcon::Calendar, true);
        addRule(QStringLiteral("sms"), QStringLiteral("SMS / Messages"), WatchAppIcon::Sms, true);
    }
    if (m_templates.isEmpty()) {
        auto addTpl = [this](WatchAppIcon icon, const QString &title, const QString &body) {
            QVariantMap m;
            m[QStringLiteral("id")] = QUuid::createUuid().toString(QUuid::WithoutBraces);
            m[QStringLiteral("iconId")] = static_cast<int>(icon);
            m[QStringLiteral("title")] = title;
            m[QStringLiteral("body")] = body;
            m_templates.append(m);
        };
        addTpl(WatchAppIcon::Calendar, QStringLiteral("Standup Reminder"), QStringLiteral("Daily sync starts in 5 minutes"));
        addTpl(WatchAppIcon::GenericOther, QStringLiteral("Hydration Break"), QStringLiteral("Drink a glass of water and stretch"));
    }
}

void AppController::loadPersistedState() {
    QSettings settings;
    m_use24Hour = settings.value(QStringLiteral("time/use24Hour"), true).toBool();
    m_autoSyncOnConnect = settings.value(QStringLiteral("time/autoSyncOnConnect"), false).toBool();
    m_distanceUnit = settings.value(QStringLiteral("activity/distanceUnit"), QStringLiteral("km")).toString();
    if (m_distanceUnit != QStringLiteral("mi")) {
        m_distanceUnit = QStringLiteral("km");
    }
    m_dailyDistanceGoalMeters = std::clamp(settings.value(QStringLiteral("activity/goalMeters"), 5000).toInt(), 1000, 50000);
    m_ble->setProtocolPreference(static_cast<ProtocolPreference>(settings.value(QStringLiteral("protocol/pref"), 0).toInt()));
    m_ble->setMtuSize(settings.value(QStringLiteral("protocol/mtu"), 20).toInt());
    m_ble->setWriteDelayMs(settings.value(QStringLiteral("protocol/delayMs"), 50).toInt());
    const int savedFormat = settings.value(QStringLiteral("notifications/payloadFormat"), 0).toInt();
    m_ble->setNotificationFormat(static_cast<NotificationFormat>(
        (savedFormat >= 0 && savedFormat < NotificationFormatCount) ? savedFormat : 0
    ));
    m_ble->setPreferWriteNoResponse(settings.value(QStringLiteral("notifications/preferWriteNoResponse"), true).toBool());
    m_osBridge->setEnabled(settings.value(QStringLiteral("notifications/osMirroringEnabled"), true).toBool());

    QFile file(stateFilePath());
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        m_appFilters = root.value(QStringLiteral("appFilters")).toArray().toVariantList();
        m_templates = root.value(QStringLiteral("templates")).toArray().toVariantList();
        m_scheduledAlerts = root.value(QStringLiteral("scheduledAlerts")).toArray().toVariantList();
        m_dailyActivityByDate = root.value(QStringLiteral("dailyActivity")).toObject().toVariantMap();
        m_latestHeartRate = root.value(QStringLiteral("latestHeartRate")).toInt(-1);
        m_heartRateUpdatedAt = QDateTime::fromString(root.value(QStringLiteral("heartRateUpdatedAt")).toString(), Qt::ISODate);
        m_heartRateSamples = root.value(QStringLiteral("heartRateSamples")).toArray().toVariantList();
        m_latestSpo2 = root.value(QStringLiteral("latestSpo2")).toInt(-1);
        m_spo2UpdatedAt = QDateTime::fromString(root.value(QStringLiteral("spo2UpdatedAt")).toString(), Qt::ISODate);
        m_spo2Samples = root.value(QStringLiteral("spo2Samples")).toArray().toVariantList();
        m_latestSystolic = root.value(QStringLiteral("latestSystolic")).toInt(-1);
        m_latestDiastolic = root.value(QStringLiteral("latestDiastolic")).toInt(-1);
        m_bloodPressureUpdatedAt = QDateTime::fromString(root.value(QStringLiteral("bloodPressureUpdatedAt")).toString(), Qt::ISODate);
        m_bloodPressureSamples = root.value(QStringLiteral("bloodPressureSamples")).toArray().toVariantList();
        m_lastActivitySyncedAt = QDateTime::fromString(root.value(QStringLiteral("lastActivitySyncedAt")).toString(), Qt::ISODate);
    }
    ensureCurrentWeekBuckets();
    seedDefaultFiltersAndTemplates();
}

void AppController::saveSettingsState() const {
    QSettings settings;
    settings.setValue(QStringLiteral("time/use24Hour"), m_use24Hour);
    settings.setValue(QStringLiteral("time/autoSyncOnConnect"), m_autoSyncOnConnect);
    settings.setValue(QStringLiteral("activity/distanceUnit"), m_distanceUnit);
    settings.setValue(QStringLiteral("activity/goalMeters"), m_dailyDistanceGoalMeters);
    settings.setValue(QStringLiteral("protocol/pref"), static_cast<int>(m_ble->protocolPreference()));
    settings.setValue(QStringLiteral("protocol/mtu"), m_ble->mtuSize());
    settings.setValue(QStringLiteral("protocol/delayMs"), m_ble->writeDelayMs());
    settings.setValue(QStringLiteral("notifications/payloadFormat"), static_cast<int>(m_ble->notificationFormat()));
    settings.setValue(QStringLiteral("notifications/preferWriteNoResponse"), m_ble->preferWriteNoResponse());
    settings.setValue(QStringLiteral("notifications/osMirroringEnabled"), m_osBridge->isEnabled());
}

void AppController::scheduleSaveSettings() {
    m_settingsDirty = true;
    m_saveStateTimer.start();
}

void AppController::scheduleSaveJsonState() {
    m_jsonDirty = true;
    m_saveStateTimer.start();
}

void AppController::flushPersistedState() {
    m_saveStateTimer.stop();
    if (m_settingsDirty) {
        m_settingsDirty = false;
        saveSettingsState();
    }
    if (m_jsonDirty) {
        m_jsonDirty = false;
        writeJsonStateNow();
    }
}

void AppController::writeJsonStateNow() const {
    QJsonObject root;
    root[QStringLiteral("appFilters")] = QJsonArray::fromVariantList(m_appFilters);
    root[QStringLiteral("templates")] = QJsonArray::fromVariantList(m_templates);
    root[QStringLiteral("scheduledAlerts")] = QJsonArray::fromVariantList(m_scheduledAlerts);
    root[QStringLiteral("dailyActivity")] = QJsonObject::fromVariantMap(m_dailyActivityByDate);
    root[QStringLiteral("latestHeartRate")] = m_latestHeartRate;
    root[QStringLiteral("heartRateUpdatedAt")] = m_heartRateUpdatedAt.isValid() ? m_heartRateUpdatedAt.toString(Qt::ISODate) : QString();
    root[QStringLiteral("heartRateSamples")] = QJsonArray::fromVariantList(m_heartRateSamples);
    root[QStringLiteral("latestSpo2")] = m_latestSpo2;
    root[QStringLiteral("spo2UpdatedAt")] = m_spo2UpdatedAt.isValid() ? m_spo2UpdatedAt.toString(Qt::ISODate) : QString();
    root[QStringLiteral("spo2Samples")] = QJsonArray::fromVariantList(m_spo2Samples);
    root[QStringLiteral("latestSystolic")] = m_latestSystolic;
    root[QStringLiteral("latestDiastolic")] = m_latestDiastolic;
    root[QStringLiteral("bloodPressureUpdatedAt")] = m_bloodPressureUpdatedAt.isValid() ? m_bloodPressureUpdatedAt.toString(Qt::ISODate) : QString();
    root[QStringLiteral("bloodPressureSamples")] = QJsonArray::fromVariantList(m_bloodPressureSamples);
    root[QStringLiteral("lastActivitySyncedAt")] = m_lastActivitySyncedAt.isValid() ? m_lastActivitySyncedAt.toString(Qt::ISODate) : QString();

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Compact);
    QSaveFile saveFile(stateFilePath());
    if (saveFile.open(QIODevice::WriteOnly)) {
        saveFile.write(payload);
        saveFile.commit();
    }
}

} // namespace fitlink
