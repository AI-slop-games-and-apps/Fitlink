#include "BleWatchManager.h"

#include <QBluetoothHostInfo>
#include <QBluetoothLocalDevice>
#include <QCoreApplication>
#include <QDateTime>
#include <QPair>
#include <algorithm>
#include <cstdlib>

#if defined(FITLINK_PLATFORM_LINUX_DBUS)
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#endif

#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
#include <QBluetoothPermission>
#include <QPermission>
#endif

namespace fitlink {

DiscoveredDevicesModel::DiscoveredDevicesModel(QObject *parent)
    : QAbstractListModel(parent) {}

int DiscoveredDevicesModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant DiscoveredDevicesModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) {
        return {};
    }
    const Entry &entry = m_entries.at(index.row());
    switch (role) {
    case DeviceIdRole: return entry.id;
    case NameRole: return entry.name;
    case RssiRole: return entry.rssi;
    case HasFeeaUuidRole: return entry.hasFeeaUuid;
    default: return {};
    }
}

QHash<int, QByteArray> DiscoveredDevicesModel::roleNames() const {
    return {
        { DeviceIdRole, "deviceId" },
        { NameRole, "name" },
        { RssiRole, "rssi" },
        { HasFeeaUuidRole, "hasFeeaUuid" }
    };
}

void DiscoveredDevicesModel::clear() {
    if (m_entries.isEmpty()) {
        return;
    }
    beginResetModel();
    m_entries.clear();
    endResetModel();
    emit countChanged();
}

void DiscoveredDevicesModel::upsertDevice(const QString &id, const QString &name, int rssi, bool hasFeeaUuid) {
    for (int i = 0; i < m_entries.size(); ++i) {
        Entry &existing = m_entries[i];
        if (existing.id == id) {
            QList<int> changedRoles;
            if (existing.name != name && !name.isEmpty()) {
                existing.name = name;
                changedRoles.append(NameRole);
            }
            if (existing.hasFeeaUuid != hasFeeaUuid) {
                existing.hasFeeaUuid = hasFeeaUuid;
                changedRoles.append(HasFeeaUuidRole);
            }
            // Ignore sub-3 dBm RSSI advertisement jitter to avoid unnecessary UI repaints
            if (std::abs(existing.rssi - rssi) >= 3 || (existing.rssi == 0 && rssi != 0)) {
                existing.rssi = rssi;
                changedRoles.append(RssiRole);
            }
            if (!changedRoles.isEmpty()) {
                const QModelIndex idx = index(i, 0);
                emit dataChanged(idx, idx, changedRoles);
            }
            return;
        }
    }

    const int insertRow = static_cast<int>(m_entries.size());
    beginInsertRows(QModelIndex(), insertRow, insertRow);
    m_entries.append(Entry{id, name, rssi, hasFeeaUuid});
    endInsertRows();
    emit countChanged();
}

BleWatchManager::BleWatchManager(QObject *parent)
    : QObject(parent)
    , m_discoveredDevicesModel(this) {
    m_serviceDiscoveryTimer.setSingleShot(true);
    connect(&m_serviceDiscoveryTimer, &QTimer::timeout,
            this, &BleWatchManager::onServiceDiscoveryTimeout);

    m_gattOpTimer.setSingleShot(true);
    connect(&m_gattOpTimer, &QTimer::timeout,
            this, &BleWatchManager::processGattOpQueue);

    m_gattOpTimeoutTimer.setSingleShot(true);
    connect(&m_gattOpTimeoutTimer, &QTimer::timeout,
            this, &BleWatchManager::onGattOpTimeout);

    m_historyStartTimer.setSingleShot(true);
    connect(&m_historyStartTimer, &QTimer::timeout,
            this, &BleWatchManager::startHistorySync);

    m_historyProbeTimer.setSingleShot(true);
    connect(&m_historyProbeTimer, &QTimer::timeout,
            this, &BleWatchManager::onHistoryProbeTimeout);

    m_historyInterProbeTimer.setSingleShot(true);
    connect(&m_historyInterProbeTimer, &QTimer::timeout,
            this, &BleWatchManager::sendNextHistoryProbe);

    checkBluetoothAvailability();
}

void BleWatchManager::ensureDiscoveryAgent() {
    if (m_discoveryAgent) {
        return;
    }
    m_discoveryAgent = new QBluetoothDeviceDiscoveryAgent(this);
    m_discoveryAgent->setLowEnergyDiscoveryTimeout(12000);

    connect(m_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &BleWatchManager::onDeviceDiscovered);
    connect(m_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::finished,
            this, &BleWatchManager::onScanFinished);
    connect(m_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::errorOccurred,
            this, &BleWatchManager::onScanError);
}

bool BleWatchManager::checkBluetoothAvailability() {
    bool available = true;
    QString message = tr("Bluetooth Ready");

#if defined(FITLINK_PLATFORM_LINUX_DBUS)
    QDBusConnection sysBus = QDBusConnection::systemBus();
    if (!sysBus.isConnected() || !sysBus.interface()) {
        available = false;
        message = tr("System D-Bus is unavailable. BlueZ cannot be queried on this system.");
    } else if (!sysBus.interface()->isServiceRegistered(QStringLiteral("org.bluez"))) {
        available = false;
        message = tr("BlueZ Bluetooth service is not installed or running. Install and start 'bluez' to connect BLE watches.");
    } else {
        const auto adapters = QBluetoothLocalDevice::allDevices();
        if (adapters.isEmpty()) {
            available = false;
            message = tr("BlueZ is running, but no Bluetooth adapter was detected.");
        } else {
            bool anyPoweredOn = false;
            for (const auto &hostInfo : adapters) {
                QBluetoothLocalDevice local(hostInfo.address());
                if (local.isValid() && local.hostMode() != QBluetoothLocalDevice::HostPoweredOff) {
                    anyPoweredOn = true;
                    break;
                }
            }
            if (!anyPoweredOn) {
                available = false;
                message = tr("Bluetooth adapter is powered off. Enable Bluetooth to connect a watch.");
            } else {
                available = true;
                message = tr("Bluetooth Ready (BlueZ)");
            }
        }
    }
#elif !defined(Q_OS_ANDROID)
    const auto adapters = QBluetoothLocalDevice::allDevices();
    if (adapters.isEmpty()) {
        available = false;
        message = tr("No Bluetooth adapter was detected on this device.");
    }
#endif

    if (m_bluetoothAvailable != available || m_bluetoothStatusMessage != message) {
        m_bluetoothAvailable = available;
        m_bluetoothStatusMessage = message;
        emit bluetoothAvailabilityChanged();
    }
    return m_bluetoothAvailable;
}

BleWatchManager::~BleWatchManager() {
    cleanupConnection();
}

void BleWatchManager::setState(ConnectionState newState) {
    if (m_state != newState) {
        m_state = newState;
        emit stateChanged(m_state);
    }
}

void BleWatchManager::setShowAllDevices(bool showAll) {
    m_showAllDevices = showAll;
}

void BleWatchManager::setProtocolPreference(ProtocolPreference pref) {
    if (m_protocolPref != pref) {
        m_protocolPref = pref;
        emit protocolChanged();
    }
}

void BleWatchManager::setMtuSize(int mtu) {
    m_mtuSize = std::clamp(mtu, 20, 244);
}

void BleWatchManager::setWriteDelayMs(int delayMs) {
    m_writeDelayMs = std::clamp(delayMs, 20, 200);
}

void BleWatchManager::setNotificationFormat(NotificationFormat format) {
    m_notificationFormat = format;
}

void BleWatchManager::setPreferWriteNoResponse(bool prefer) {
    if (m_preferWriteNoResponse != prefer) {
        m_preferWriteNoResponse = prefer;
        emit protocolChanged();
    }
}

QString BleWatchManager::deviceIdentifier(const QBluetoothDeviceInfo &info) {
#if defined(Q_OS_DARWIN)
    return info.deviceUuid().toString();
#else
    return info.address().toString();
#endif
}

void BleWatchManager::startScan() {
    if (!checkBluetoothAvailability()) {
        emit errorOccurred(m_bluetoothStatusMessage);
        return;
    }
    ensureBluetoothPermissionsAndScan();
}

void BleWatchManager::ensureBluetoothPermissionsAndScan() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0) && defined(Q_OS_ANDROID)
    QBluetoothPermission btPermission;
    btPermission.setCommunicationModes(QBluetoothPermission::Access);
    switch (qApp->checkPermission(btPermission)) {
    case Qt::PermissionStatus::Undetermined:
        qApp->requestPermission(btPermission, this, [this](const QPermission &permission) {
            if (permission.status() == Qt::PermissionStatus::Granted) {
                beginScanInternal();
            } else {
                emit errorOccurred(tr("Bluetooth permission is required to scan for BLE watches."));
            }
        });
        return;
    case Qt::PermissionStatus::Denied:
        emit errorOccurred(tr("Bluetooth permission was denied. Enable Nearby Devices in Android settings."));
        return;
    case Qt::PermissionStatus::Granted:
        break;
    }
#endif
    beginScanInternal();
}

void BleWatchManager::beginScanInternal() {
    ensureDiscoveryAgent();

    m_discoveredDevices.clear();
    m_discoveredDevicesModel.clear();
    emit discoveredDevicesChanged();

    if (m_discoveryAgent->isActive()) {
        m_discoveryAgent->stop();
    }
    setState(ConnectionState::Scanning);
    m_discoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
}

void BleWatchManager::stopScan() {
    if (m_discoveryAgent && m_discoveryAgent->isActive()) {
        m_discoveryAgent->stop();
    }
    if (m_state == ConnectionState::Scanning) {
        setState(ConnectionState::Disconnected);
    }
}

void BleWatchManager::onDeviceDiscovered(const QBluetoothDeviceInfo &info) {
    if (!(info.coreConfigurations() & QBluetoothDeviceInfo::LowEnergyCoreConfiguration)) {
        return;
    }

    const QString name = info.name().trimmed();
    const bool hasFeeaService = info.serviceUuids().contains(GattUuids::ServiceFeea);
    const bool matchesWatchHeuristic = hasFeeaService
        || name.contains(QStringLiteral("Watch"), Qt::CaseInsensitive)
        || name.contains(QStringLiteral("Band"), Qt::CaseInsensitive);

    if (!m_showAllDevices && !matchesWatchHeuristic) {
        return;
    }

    const QString id = deviceIdentifier(info);
    const QString displayName = name.isEmpty() ? tr("Unnamed BLE Device") : name;
    for (int i = 0; i < m_discoveredDevices.size(); ++i) {
        if (deviceIdentifier(m_discoveredDevices.at(i)) == id) {
            m_discoveredDevices[i] = info;
            m_discoveredDevicesModel.upsertDevice(id, displayName, info.rssi(), hasFeeaService);
            return;
        }
    }

    m_discoveredDevices.append(info);
    m_discoveredDevicesModel.upsertDevice(id, displayName, info.rssi(), hasFeeaService);
    emit discoveredDevicesChanged();
}

void BleWatchManager::onScanFinished() {
    if (m_state == ConnectionState::Scanning) {
        setState(ConnectionState::Disconnected);
    }
}

void BleWatchManager::onScanError(QBluetoothDeviceDiscoveryAgent::Error error) {
    if (error == QBluetoothDeviceDiscoveryAgent::NoError) {
        return;
    }
    setState(ConnectionState::Disconnected);
    emit errorOccurred(tr("Bluetooth scan failed: %1").arg(m_discoveryAgent->errorString()));
}

void BleWatchManager::connectToDevice(const QString &addressOrId) {
    stopScan();
    cleanupConnection();

    QBluetoothDeviceInfo target;
    bool found = false;
    for (const auto &info : m_discoveredDevices) {
        if (deviceIdentifier(info) == addressOrId) {
            target = info;
            found = true;
            break;
        }
    }
    if (!found) {
        emit errorOccurred(tr("Selected watch is no longer in the scan list. Please scan again."));
        return;
    }

    m_deviceName = target.name().isEmpty() ? tr("BLE Watch") : target.name();
    m_deviceAddress = addressOrId;
    m_batteryLevel = -1;
    m_deviceInfo.clear();
    m_detectedProtocol = ProtocolVersion::Unknown;
    emit connectedDeviceChanged();
    emit batteryLevelChanged(m_batteryLevel);
    emit deviceInfoChanged();
    emit protocolChanged();

    setState(ConnectionState::Connecting);
    m_controller = QLowEnergyController::createCentral(target, this);

    connect(m_controller, &QLowEnergyController::connected,
            this, &BleWatchManager::onControllerConnected);
    connect(m_controller, &QLowEnergyController::disconnected,
            this, &BleWatchManager::onControllerDisconnected);
    connect(m_controller, &QLowEnergyController::errorOccurred,
            this, &BleWatchManager::onControllerError);
    connect(m_controller, &QLowEnergyController::serviceDiscovered,
            this, &BleWatchManager::onServiceDiscovered);
    connect(m_controller, &QLowEnergyController::discoveryFinished,
            this, &BleWatchManager::onServiceDiscoveryFinished, Qt::QueuedConnection);
    connect(m_controller, &QLowEnergyController::mtuChanged,
            this, &BleWatchManager::onControllerMtuChanged);

    m_controller->connectToDevice();
}

void BleWatchManager::disconnectDevice() {
    cleanupConnection();
    m_deviceName.clear();
    m_deviceAddress.clear();
    m_batteryLevel = -1;
    m_deviceInfo.clear();
    m_detectedProtocol = ProtocolVersion::Unknown;
    emit connectedDeviceChanged();
    emit batteryLevelChanged(m_batteryLevel);
    emit deviceInfoChanged();
    emit protocolChanged();
    setState(ConnectionState::Disconnected);
}

void BleWatchManager::cleanupConnection() {
    m_serviceDiscoveryTimer.stop();
    m_pendingServiceDiscoveries.clear();
    m_discoveringService = nullptr;
    m_initializingGatt = false;
    m_feeaConfigured = false;
    m_feeaDetailsRetried = false;
    m_deviceInfoQueried = false;

    m_gattOpTimer.stop();
    m_gattOpTimeoutTimer.stop();
    m_gattOpQueue.clear();
    m_gattOpInFlight = false;

    m_rxAssemblyBuffer.clear();
    m_rxExpectedLength = 0;
    m_rxLastChunkMs = 0;
    m_discoveredServiceUuids.clear();

    m_historyStartTimer.stop();
    m_historyProbeTimer.stop();
    m_historyInterProbeTimer.stop();
    m_historySyncToken += 1;
    m_awaitingTodayActivity = false;
    m_historySyncActive = false;
    m_detectedHistoryStrategy = HistoryStepStrategy::None;
    m_historyProbeToken = 0;
    m_historyProbeStrategyIdx = 0;
    m_historyProbeDayOffset = 0;
    m_pendingHistoryCommand = 0;
    m_historyDaysReceived = 0;
    m_lastTodaySteps = -1;
    m_lastTodayDistance = -1;
    m_lastToday0x81RawHex.clear();

    auto deleteService = [](QLowEnergyService *&svc) {
        if (svc) {
            svc->disconnect();
            svc->deleteLater();
            svc = nullptr;
        }
    };
    deleteService(m_feeaService);
    deleteService(m_batteryService);
    deleteService(m_deviceInfoService);
    deleteService(m_immediateAlertService);
    deleteService(m_heartRateService);
    deleteService(m_pulseOximeterService);
    deleteService(m_alertNotificationService);

    m_activityChar = QLowEnergyCharacteristic();
    m_auxReadChar = QLowEnergyCharacteristic();
    m_dataOutChar = QLowEnergyCharacteristic();
    m_dataInChar = QLowEnergyCharacteristic();
    m_batteryChar = QLowEnergyCharacteristic();
    m_alertLevelChar = QLowEnergyCharacteristic();
    m_heartRateChar = QLowEnergyCharacteristic();
    m_spo2Char = QLowEnergyCharacteristic();
    m_newAlertChar = QLowEnergyCharacteristic();

    if (m_controller) {
        m_controller->disconnect();
        m_controller->disconnectFromDevice();
        m_controller->deleteLater();
        m_controller = nullptr;
    }
}

void BleWatchManager::onControllerConnected() {
    if (m_controller) {
        const int negotiatedMtu = m_controller->mtu();
        if (negotiatedMtu > 23) {
            const int payloadMtu = std::clamp(negotiatedMtu - 3, 20, 244);
            if (payloadMtu != m_mtuSize) {
                m_mtuSize = payloadMtu;
                emit protocolChanged();
            }
        }
    }
    emit packetLogged(QStringLiteral("system"),
                      tr("BLE Connected — Discovering Services"),
                      FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                      QStringLiteral("%1 · ATT payload %2B").arg(m_deviceAddress).arg(m_mtuSize),
                      0,
                      QStringLiteral("ack"));
    m_discoveredServiceUuids.clear();
    m_controller->discoverServices();
}

void BleWatchManager::onControllerMtuChanged(int mtu) {
    if (mtu <= 23) {
        return;
    }
    const int payloadMtu = std::clamp(mtu - 3, 20, 244);
    if (payloadMtu != m_mtuSize) {
        m_mtuSize = payloadMtu;
        emit protocolChanged();
    }
    emit packetLogged(QStringLiteral("system"),
                      tr("Negotiated ATT MTU"),
                      FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                      QStringLiteral("MTU %1 → %2B payload").arg(mtu).arg(m_mtuSize),
                      0,
                      QStringLiteral("ack"));
}

void BleWatchManager::onControllerDisconnected() {
    const QString prevAddr = m_deviceAddress;
    cleanupConnection();
    m_deviceName.clear();
    m_deviceAddress.clear();
    m_batteryLevel = -1;
    m_deviceInfo.clear();
    m_detectedProtocol = ProtocolVersion::Unknown;
    emit connectedDeviceChanged();
    emit batteryLevelChanged(m_batteryLevel);
    emit deviceInfoChanged();
    emit protocolChanged();
    setState(ConnectionState::Disconnected);
    emit packetLogged(QStringLiteral("system"),
                      tr("BLE Disconnected"),
                      QStringLiteral("-"),
                      prevAddr,
                      0,
                      QStringLiteral("sent"));
}

void BleWatchManager::onControllerError(QLowEnergyController::Error error) {
    if (error == QLowEnergyController::NoError) {
        return;
    }
    emit errorOccurred(tr("Bluetooth connection error: %1").arg(m_controller->errorString()));
    cleanupConnection();
    setState(ConnectionState::Disconnected);
}

void BleWatchManager::onServiceDiscovered(const QBluetoothUuid &serviceUuid) {
    if (!m_controller) {
        return;
    }
    m_discoveredServiceUuids.append(serviceUuid.toString(QUuid::WithoutBraces));

    if (serviceUuid == GattUuids::ServiceFeea && !m_feeaService) {
        m_feeaService = m_controller->createServiceObject(serviceUuid, this);
    } else if (serviceUuid == GattUuids::ServiceBattery && !m_batteryService) {
        m_batteryService = m_controller->createServiceObject(serviceUuid, this);
    } else if (serviceUuid == GattUuids::ServiceDeviceInfo && !m_deviceInfoService) {
        m_deviceInfoService = m_controller->createServiceObject(serviceUuid, this);
    } else if (serviceUuid == GattUuids::ServiceImmediateAlert && !m_immediateAlertService) {
        m_immediateAlertService = m_controller->createServiceObject(serviceUuid, this);
    } else if (serviceUuid == GattUuids::ServiceHeartRate && !m_heartRateService) {
        m_heartRateService = m_controller->createServiceObject(serviceUuid, this);
    } else if (serviceUuid == GattUuids::ServicePulseOximeter && !m_pulseOximeterService) {
        m_pulseOximeterService = m_controller->createServiceObject(serviceUuid, this);
    } else if (serviceUuid == GattUuids::ServiceAlertNotification && !m_alertNotificationService) {
        m_alertNotificationService = m_controller->createServiceObject(serviceUuid, this);
    }
}

void BleWatchManager::attachServiceSignals(QLowEnergyService *service) {
    if (!service) {
        return;
    }
    connect(service, &QLowEnergyService::characteristicChanged,
            this, &BleWatchManager::onCharacteristicChanged);
    connect(service, &QLowEnergyService::characteristicRead,
            this, &BleWatchManager::onCharacteristicRead);
    connect(service, &QLowEnergyService::characteristicWritten,
            this, &BleWatchManager::onCharacteristicWritten);
    connect(service, &QLowEnergyService::descriptorWritten,
            this, &BleWatchManager::onDescriptorWritten);
    connect(service, &QLowEnergyService::errorOccurred,
            this, &BleWatchManager::onServiceError);
}

void BleWatchManager::onServiceDiscoveryFinished() {
    // Safety net for BlueZ/cached GATT tables: ensure every service reported by controller->services()
    // is instantiated even if an individual serviceDiscovered signal was missed.
    if (m_controller) {
        const auto allServices = m_controller->services();
        for (const auto &uuid : allServices) {
            if (!m_discoveredServiceUuids.contains(uuid.toString(QUuid::WithoutBraces))) {
                onServiceDiscovered(uuid);
            }
        }
    }

    emit packetLogged(QStringLiteral("system"),
                      tr("Discovered %1 GATT services").arg(m_discoveredServiceUuids.size()),
                      FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                      m_discoveredServiceUuids.join(QStringLiteral(", ")),
                      0,
                      QStringLiteral("ack"));

    if (!m_feeaService) {
        emit errorOccurred(tr("Connected device does not expose BLE service 0xFEEA."));
    }

    m_pendingServiceDiscoveries.clear();
    m_gattOpQueue.clear();
    m_gattOpInFlight = false;
    m_initializingGatt = true;
    m_feeaConfigured = false;
    m_feeaDetailsRetried = false;
    m_deviceInfoQueried = false;

    // Discover service details STRICTLY ONE AT A TIME for Android BluetoothGatt & BlueZ D-Bus stability.
    // Order: 0xFEEA first so primary command/telemetry characteristics are guaranteed ready immediately,
    // followed by Device Info (for V1/V2 detection), Battery, Heart Rate, Pulse Oximeter, Immediate Alert, ANS.
    if (m_feeaService) {
        attachServiceSignals(m_feeaService);
        connect(m_feeaService, &QLowEnergyService::stateChanged,
                this, &BleWatchManager::onFeeaServiceStateChanged);
        m_pendingServiceDiscoveries.enqueue(m_feeaService);
    }
    if (m_deviceInfoService) {
        attachServiceSignals(m_deviceInfoService);
        connect(m_deviceInfoService, &QLowEnergyService::stateChanged,
                this, &BleWatchManager::onDeviceInfoServiceStateChanged);
        m_pendingServiceDiscoveries.enqueue(m_deviceInfoService);
    }
    if (m_batteryService) {
        attachServiceSignals(m_batteryService);
        connect(m_batteryService, &QLowEnergyService::stateChanged,
                this, &BleWatchManager::onBatteryServiceStateChanged);
        m_pendingServiceDiscoveries.enqueue(m_batteryService);
    }
    if (m_heartRateService) {
        attachServiceSignals(m_heartRateService);
        connect(m_heartRateService, &QLowEnergyService::stateChanged,
                this, &BleWatchManager::onHeartRateServiceStateChanged);
        m_pendingServiceDiscoveries.enqueue(m_heartRateService);
    }
    if (m_pulseOximeterService) {
        attachServiceSignals(m_pulseOximeterService);
        connect(m_pulseOximeterService, &QLowEnergyService::stateChanged,
                this, &BleWatchManager::onPulseOximeterServiceStateChanged);
        m_pendingServiceDiscoveries.enqueue(m_pulseOximeterService);
    }
    if (m_immediateAlertService) {
        attachServiceSignals(m_immediateAlertService);
        connect(m_immediateAlertService, &QLowEnergyService::stateChanged,
                this, &BleWatchManager::onImmediateAlertServiceStateChanged);
        m_pendingServiceDiscoveries.enqueue(m_immediateAlertService);
    }
    if (m_alertNotificationService) {
        attachServiceSignals(m_alertNotificationService);
        connect(m_alertNotificationService, &QLowEnergyService::stateChanged,
                this, &BleWatchManager::onAlertNotificationServiceStateChanged);
        m_pendingServiceDiscoveries.enqueue(m_alertNotificationService);
    }

    // Brief breather before kicking off service detail discovery so BlueZ D-Bus object paths finish settling.
    QTimer::singleShot(80, this, &BleWatchManager::discoverNextService);
}

void BleWatchManager::handleServiceDetailsReady(QLowEnergyService *service) {
    if (!service) {
        return;
    }
    if (service == m_feeaService) {
        onFeeaServiceStateChanged(QLowEnergyService::RemoteServiceDiscovered);
    } else if (service == m_deviceInfoService) {
        onDeviceInfoServiceStateChanged(QLowEnergyService::RemoteServiceDiscovered);
    } else if (service == m_batteryService) {
        onBatteryServiceStateChanged(QLowEnergyService::RemoteServiceDiscovered);
    } else if (service == m_heartRateService) {
        onHeartRateServiceStateChanged(QLowEnergyService::RemoteServiceDiscovered);
    } else if (service == m_pulseOximeterService) {
        onPulseOximeterServiceStateChanged(QLowEnergyService::RemoteServiceDiscovered);
    } else if (service == m_immediateAlertService) {
        onImmediateAlertServiceStateChanged(QLowEnergyService::RemoteServiceDiscovered);
    } else if (service == m_alertNotificationService) {
        onAlertNotificationServiceStateChanged(QLowEnergyService::RemoteServiceDiscovered);
    }
}

void BleWatchManager::discoverNextService() {
    m_serviceDiscoveryTimer.stop();
    m_discoveringService = nullptr;

    while (!m_pendingServiceDiscoveries.isEmpty()) {
        QPointer<QLowEnergyService> next = m_pendingServiceDiscoveries.dequeue();
        if (!next) {
            continue;
        }
        const auto currentState = next->state();
        if (currentState == QLowEnergyService::InvalidService) {
            continue;
        }
        m_discoveringService = next;
        // On Linux BlueZ D-Bus, services cached/resolved by bluetoothd may already be in RemoteServiceDiscovered.
        // Calling discoverDetails() in that state is a no-op and will not re-emit stateChanged().
        if (currentState == QLowEnergyService::RemoteServiceDiscovered) {
            handleServiceDetailsReady(next);
            return;
        }
        m_serviceDiscoveryTimer.start(8000);
        if (currentState != QLowEnergyService::RemoteServiceDiscovering) {
            // SkipValueDiscovery discovers all characteristics & descriptors (including CCCD) without
            // auto-reading every readable attribute — preventing BlueZ/watch stalls on write/notify chars.
            next->discoverDetails(QLowEnergyService::SkipValueDiscovery);
        }
        return;
    }

    // All service details discovered — now drain the serialized initial GATT setup queue
    // (0xFEE3/0xFEE1 CCCD enables, Device Info reads, Battery read) before emitting Connected.
    processGattOpQueue();
}

void BleWatchManager::advanceServiceDiscovery(QLowEnergyService *completedService) {
    if (m_discoveringService == completedService) {
        m_serviceDiscoveryTimer.stop();
        m_discoveringService = nullptr;
        QTimer::singleShot(35, this, &BleWatchManager::discoverNextService);
    }
}

void BleWatchManager::onServiceDiscoveryTimeout() {
    QPointer<QLowEnergyService> timedOut = m_discoveringService;
    m_discoveringService = nullptr;
    if (timedOut) {
        const auto chars = timedOut->characteristics();
        emit packetLogged(QStringLiteral("system"),
                          tr("Service Detail Timeout"),
                          QStringLiteral("-"),
                          QStringLiteral("%1 (state=%2, chars=%3)")
                              .arg(timedOut->serviceUuid().toString(QUuid::WithoutBraces))
                              .arg(static_cast<int>(timedOut->state()))
                              .arg(chars.size()),
                          0,
                          QStringLiteral("error"));

        if (!chars.isEmpty()) {
            m_discoveringService = timedOut;
            handleServiceDetailsReady(timedOut);
            return;
        }
        if (timedOut == m_feeaService && !m_feeaDetailsRetried && m_controller) {
            retryFeeaDiscovery();
            return;
        }
    }
    discoverNextService();
}

void BleWatchManager::retryFeeaDiscovery() {
    if (!m_controller || m_feeaDetailsRetried) {
        discoverNextService();
        return;
    }
    m_feeaDetailsRetried = true;
    emit packetLogged(QStringLiteral("system"),
                      tr("Retrying 0xFEEA Discovery"),
                      FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                      QStringLiteral("Recreating 0xFEEA service handle"),
                      0,
                      QStringLiteral("sent"));

    if (m_feeaService) {
        m_feeaService->disconnect();
        m_feeaService->deleteLater();
        m_feeaService = nullptr;
    }

    QTimer::singleShot(350, this, [this]() {
        if (!m_controller) {
            return;
        }
        m_feeaService = m_controller->createServiceObject(GattUuids::ServiceFeea, this);
        if (!m_feeaService) {
            discoverNextService();
            return;
        }
        attachServiceSignals(m_feeaService);
        connect(m_feeaService, &QLowEnergyService::stateChanged,
                this, &BleWatchManager::onFeeaServiceStateChanged);

        if (m_initializingGatt) {
            m_discoveringService = m_feeaService;
            if (m_feeaService->state() == QLowEnergyService::RemoteServiceDiscovered) {
                handleServiceDetailsReady(m_feeaService);
                return;
            }
            m_serviceDiscoveryTimer.start(8000);
            m_feeaService->discoverDetails(QLowEnergyService::SkipValueDiscovery);
        } else {
            if (m_feeaService->state() == QLowEnergyService::RemoteServiceDiscovered) {
                onFeeaServiceStateChanged(QLowEnergyService::RemoteServiceDiscovered);
            } else {
                m_feeaService->discoverDetails(QLowEnergyService::SkipValueDiscovery);
            }
        }
    });
}

void BleWatchManager::onDeviceInfoServiceStateChanged(QLowEnergyService::ServiceState newState) {
    if (newState == QLowEnergyService::InvalidService) {
        advanceServiceDiscovery(m_deviceInfoService);
        return;
    }
    if (newState != QLowEnergyService::RemoteServiceDiscovered || !m_deviceInfoService) {
        return;
    }
    const QList<QPair<QBluetoothUuid, QString>> charsToRead = {
        { GattUuids::CharManufacturerName, tr("Read Manufacturer") },
        { GattUuids::CharModelNumber,      tr("Read Model Number") },
        { GattUuids::CharFirmwareRevision, tr("Read Firmware Rev") },
        { GattUuids::CharSoftwareRevision, tr("Read Software Rev") },
        { GattUuids::CharHardwareRevision, tr("Read Hardware Rev") },
        { GattUuids::CharSerialNumber,     tr("Read Serial Number") }
    };
    for (const auto &entry : charsToRead) {
        const auto ch = m_deviceInfoService->characteristic(entry.first);
        if (ch.isValid()) {
            enqueueReadChar(m_deviceInfoService, ch, entry.second);
        }
    }
    advanceServiceDiscovery(m_deviceInfoService);
}

bool BleWatchManager::populateFeeaCharacteristics(bool enqueueSetupOps) {
    if (!m_feeaService) {
        return false;
    }

    const auto chars = m_feeaService->characteristics();
    if (chars.isEmpty()) {
        return false;
    }

    m_activityChar = m_feeaService->characteristic(GattUuids::CharActivity);
    m_auxReadChar = m_feeaService->characteristic(GattUuids::CharAuxRead);
    m_dataOutChar = m_feeaService->characteristic(GattUuids::CharDataOut);
    if (!m_dataOutChar.isValid()) {
        m_dataOutChar = m_feeaService->characteristic(GattUuids::CharDataOutAlt);
    }
    m_dataInChar = m_feeaService->characteristic(GattUuids::CharDataIn);

    QStringList charSummary;
    for (const auto &ch : chars) {
        QStringList props;
        if (ch.properties() & QLowEnergyCharacteristic::Read) props << QStringLiteral("R");
        if (ch.properties() & QLowEnergyCharacteristic::Write) props << QStringLiteral("W");
        if (ch.properties() & QLowEnergyCharacteristic::WriteNoResponse) props << QStringLiteral("WNR");
        if (ch.properties() & QLowEnergyCharacteristic::Notify) props << QStringLiteral("N");
        if (ch.properties() & QLowEnergyCharacteristic::Indicate) props << QStringLiteral("I");
        charSummary << QStringLiteral("%1[%2]")
            .arg(ch.uuid().toString(QUuid::WithoutBraces).left(8), props.join(QStringLiteral(",")));

        if (!m_dataOutChar.isValid()
            && (ch.properties() & (QLowEnergyCharacteristic::Write | QLowEnergyCharacteristic::WriteNoResponse))) {
            m_dataOutChar = ch;
        }
        if (!m_dataInChar.isValid()
            && ch.uuid() != GattUuids::CharActivity
            && (ch.properties() & (QLowEnergyCharacteristic::Notify | QLowEnergyCharacteristic::Indicate))) {
            m_dataInChar = ch;
        }
    }

    emit packetLogged(QStringLiteral("system"),
                      tr("0xFEEA Characteristics"),
                      FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                      charSummary.join(QStringLiteral(" ")),
                      0,
                      QStringLiteral("ack"));

    if (enqueueSetupOps && !m_feeaConfigured) {
        m_feeaConfigured = true;
        if (m_dataInChar.isValid()) {
            enqueueSubscribeToNotify(m_feeaService, m_dataInChar, tr("Enable 0xFEE3 Notify"));
        }
        if (m_activityChar.isValid()) {
            if (m_activityChar.properties() & (QLowEnergyCharacteristic::Notify | QLowEnergyCharacteristic::Indicate)) {
                enqueueSubscribeToNotify(m_feeaService, m_activityChar, tr("Enable 0xFEE1 Notify"));
            }
            if (m_activityChar.properties() & QLowEnergyCharacteristic::Read) {
                enqueueReadChar(m_feeaService, m_activityChar, tr("Read Activity (0xFEE1)"));
            }
        }

        // Subscribe to any additional Notify characteristics inside 0xFEEA so no watch telemetry is missed
        for (const auto &ch : chars) {
            if (ch.uuid() != m_dataInChar.uuid()
                && ch.uuid() != m_activityChar.uuid()
                && (ch.properties() & (QLowEnergyCharacteristic::Notify | QLowEnergyCharacteristic::Indicate))) {
                enqueueSubscribeToNotify(m_feeaService, ch, tr("Enable 0xFEEA Aux Notify"));
            }
        }
    }

    return m_dataOutChar.isValid() || m_activityChar.isValid();
}

bool BleWatchManager::ensureFeeaCharacteristics() {
    if (!m_feeaService) {
        return false;
    }
    if (m_dataOutChar.isValid() && m_activityChar.isValid()) {
        return true;
    }
    if (!m_feeaService->characteristics().isEmpty()) {
        populateFeeaCharacteristics(!m_feeaConfigured);
    } else if (m_feeaService->state() == QLowEnergyService::RemoteService) {
        m_feeaService->discoverDetails(QLowEnergyService::SkipValueDiscovery);
    } else if (!m_feeaDetailsRetried && m_controller
               && m_feeaService->state() == QLowEnergyService::RemoteServiceDiscovered) {
        retryFeeaDiscovery();
    }
    return m_dataOutChar.isValid() || m_activityChar.isValid();
}

void BleWatchManager::onFeeaServiceStateChanged(QLowEnergyService::ServiceState newState) {
    if (newState == QLowEnergyService::InvalidService) {
        advanceServiceDiscovery(m_feeaService);
        return;
    }
    if (newState != QLowEnergyService::RemoteServiceDiscovered || !m_feeaService) {
        return;
    }

    const bool foundAny = populateFeeaCharacteristics(true);
    if (!foundAny && !m_feeaDetailsRetried && m_controller) {
        // BlueZ D-Bus can occasionally mark 0xFEEA discovered before child characteristics appear.
        m_serviceDiscoveryTimer.stop();
        retryFeeaDiscovery();
        return;
    }

    advanceServiceDiscovery(m_feeaService);

    // If 0xFEEA completed discovery after initial GATT startup already transitioned to Connected,
    // immediately query authoritative Manufacturer/Firmware info via 0x5A.
    if (!m_initializingGatt && m_state == ConnectionState::Connected && m_dataOutChar.isValid() && !m_deviceInfoQueried) {
        enqueueDeviceInfoQueries();
    }
}

void BleWatchManager::onBatteryServiceStateChanged(QLowEnergyService::ServiceState newState) {
    if (newState == QLowEnergyService::InvalidService) {
        advanceServiceDiscovery(m_batteryService);
        return;
    }
    if (newState != QLowEnergyService::RemoteServiceDiscovered || !m_batteryService) {
        return;
    }
    m_batteryChar = m_batteryService->characteristic(GattUuids::CharBatteryLevel);
    if (m_batteryChar.isValid()) {
        enqueueReadChar(m_batteryService, m_batteryChar, tr("Read Battery"));
        if (m_batteryChar.properties() & (QLowEnergyCharacteristic::Notify | QLowEnergyCharacteristic::Indicate)) {
            enqueueSubscribeToNotify(m_batteryService, m_batteryChar, tr("Enable Battery Notify"));
        }
    }
    advanceServiceDiscovery(m_batteryService);
}

void BleWatchManager::onImmediateAlertServiceStateChanged(QLowEnergyService::ServiceState newState) {
    if (newState == QLowEnergyService::InvalidService) {
        advanceServiceDiscovery(m_immediateAlertService);
        return;
    }
    if (newState != QLowEnergyService::RemoteServiceDiscovered || !m_immediateAlertService) {
        return;
    }
    m_alertLevelChar = m_immediateAlertService->characteristic(GattUuids::CharAlertLevel);
    advanceServiceDiscovery(m_immediateAlertService);
}

void BleWatchManager::onHeartRateServiceStateChanged(QLowEnergyService::ServiceState newState) {
    if (newState == QLowEnergyService::InvalidService) {
        advanceServiceDiscovery(m_heartRateService);
        return;
    }
    if (newState != QLowEnergyService::RemoteServiceDiscovered || !m_heartRateService) {
        return;
    }
    m_heartRateChar = m_heartRateService->characteristic(GattUuids::CharHeartRateMeasurement);
    if (m_heartRateChar.isValid()
        && (m_heartRateChar.properties() & (QLowEnergyCharacteristic::Notify | QLowEnergyCharacteristic::Indicate))) {
        enqueueSubscribeToNotify(m_heartRateService, m_heartRateChar, tr("Enable HR Notify"));
    }
    advanceServiceDiscovery(m_heartRateService);
}

void BleWatchManager::onPulseOximeterServiceStateChanged(QLowEnergyService::ServiceState newState) {
    if (newState == QLowEnergyService::InvalidService) {
        advanceServiceDiscovery(m_pulseOximeterService);
        return;
    }
    if (newState != QLowEnergyService::RemoteServiceDiscovered || !m_pulseOximeterService) {
        return;
    }
    m_spo2Char = m_pulseOximeterService->characteristic(GattUuids::CharPlxContinuous);
    if (!m_spo2Char.isValid()) {
        m_spo2Char = m_pulseOximeterService->characteristic(GattUuids::CharPlxSpotCheck);
    }
    if (m_spo2Char.isValid()
        && (m_spo2Char.properties() & (QLowEnergyCharacteristic::Notify | QLowEnergyCharacteristic::Indicate))) {
        enqueueSubscribeToNotify(m_pulseOximeterService, m_spo2Char, tr("Enable SpO2 Notify"));
    }
    advanceServiceDiscovery(m_pulseOximeterService);
}

void BleWatchManager::onAlertNotificationServiceStateChanged(QLowEnergyService::ServiceState newState) {
    if (newState == QLowEnergyService::InvalidService) {
        advanceServiceDiscovery(m_alertNotificationService);
        return;
    }
    if (newState != QLowEnergyService::RemoteServiceDiscovered || !m_alertNotificationService) {
        return;
    }
    m_newAlertChar = m_alertNotificationService->characteristic(GattUuids::CharNewAlert);
    if (m_newAlertChar.isValid()) {
        emit packetLogged(QStringLiteral("system"),
                          tr("Alert Notification Service (0x1811)"),
                          QStringLiteral("BLE ANS"),
                          QStringLiteral("0x2A46 New Alert ready"),
                          0,
                          QStringLiteral("ack"));
        emit protocolChanged();
    }
    advanceServiceDiscovery(m_alertNotificationService);
}

void BleWatchManager::enqueueReadChar(QLowEnergyService *service,
                                      const QLowEnergyCharacteristic &characteristic,
                                      const QString &label) {
    if (!service || !characteristic.isValid()) {
        return;
    }
    GattOp op;
    op.type = GattOp::Type::ReadChar;
    op.service = service;
    op.characteristic = characteristic;
    op.label = label;
    op.postDelayMs = 35;
    m_gattOpQueue.enqueue(op);

    if (!m_initializingGatt && !m_gattOpInFlight && !m_gattOpTimer.isActive()) {
        processGattOpQueue();
    }
}

void BleWatchManager::enqueueSubscribeToNotify(QLowEnergyService *service,
                                               const QLowEnergyCharacteristic &characteristic,
                                               const QString &label) {
    if (!service || !characteristic.isValid()) {
        return;
    }
    QLowEnergyDescriptor cccd = characteristic.clientCharacteristicConfiguration();
    if (!cccd.isValid()) {
        cccd = characteristic.descriptor(QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration);
    }
    if (!cccd.isValid()) {
        return;
    }
    const bool supportsNotify = (characteristic.properties() & QLowEnergyCharacteristic::Notify) != 0;
    const QByteArray enableValue = supportsNotify
        ? QLowEnergyCharacteristic::CCCDEnableNotification
        : QLowEnergyCharacteristic::CCCDEnableIndication;

    GattOp op;
    op.type = GattOp::Type::WriteDescriptor;
    op.service = service;
    op.characteristic = characteristic;
    op.descriptor = cccd;
    op.value = enableValue;
    op.label = label;
    op.postDelayMs = 40;
    m_gattOpQueue.enqueue(op);

    if (!m_initializingGatt && !m_gattOpInFlight && !m_gattOpTimer.isActive()) {
        processGattOpQueue();
    }
}

void BleWatchManager::processGattOpQueue() {
    if (m_gattOpInFlight || m_gattOpTimer.isActive()) {
        return;
    }

    while (!m_gattOpQueue.isEmpty()) {
        GattOp op = m_gattOpQueue.dequeue();
        if (!op.service) {
            continue;
        }

        m_activeGattOp = op;
        m_gattOpInFlight = true;

        if (op.type == GattOp::Type::ReadChar) {
            if (!op.characteristic.isValid()) {
                finishActiveGattOp(10);
                return;
            }
            m_gattOpTimeoutTimer.start(1500);
            op.service->readCharacteristic(op.characteristic);
            return;
        }

        if (op.type == GattOp::Type::WriteDescriptor) {
            if (!op.descriptor.isValid()) {
                finishActiveGattOp(10);
                return;
            }
            m_gattOpTimeoutTimer.start(1500);
            op.service->writeDescriptor(op.descriptor, op.value);
            return;
        }

        if (op.type == GattOp::Type::WriteChar) {
            if (!op.characteristic.isValid()) {
                finishActiveGattOp(10);
                return;
            }
            if (op.writeMode == QLowEnergyService::WriteWithResponse) {
                // Per protocol spec, the write-success notification arrives AFTER the watch emits its 0xFEE3 responses.
                m_gattOpTimeoutTimer.start(3000);
                op.service->writeCharacteristic(op.characteristic, op.value, QLowEnergyService::WriteWithResponse);
            } else {
                op.service->writeCharacteristic(op.characteristic, op.value, QLowEnergyService::WriteWithoutResponse);
                finishActiveGattOp(op.postDelayMs);
            }
            return;
        }
    }

    // Queue drained: if initial GATT discovery + setup just finished, transition to Connected!
    if (m_initializingGatt) {
        m_initializingGatt = false;
        ensureFeeaCharacteristics();
        const auto activeVer = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
        emit packetLogged(QStringLiteral("system"),
                          tr("GATT Ready"),
                          FeeaCodec::versionLabel(activeVer),
                          m_dataOutChar.isValid() ? tr("TX 0xFEE2 ready") : tr("TX characteristic unavailable"),
                          0,
                          m_dataOutChar.isValid() ? QStringLiteral("ack") : QStringLiteral("error"));
        setState(ConnectionState::Connected);
        // Query authoritative watch-reported Manufacturer/Protocol (0x5A 00) and Firmware (0x5A 01)
        if (m_dataOutChar.isValid()) {
            enqueueDeviceInfoQueries();
        }
    }
}

void BleWatchManager::enqueueDeviceInfoQueries() {
    if (!m_dataOutChar.isValid()) {
        return;
    }
    m_deviceInfoQueried = true;
    const auto activeVer = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    enqueuePacket(
        FeeaCodec::encodeGetDeviceInfo(activeVer, FeeaCodec::SubCmdDeviceInfoManufacturer),
        tr("Query Device Info (0x5A 00)")
    );
    enqueuePacket(
        FeeaCodec::encodeGetDeviceInfo(activeVer, FeeaCodec::SubCmdDeviceInfoFirmware),
        tr("Query Firmware Info (0x5A 01)")
    );
}

void BleWatchManager::finishActiveGattOp(int delayMs) {
    m_gattOpTimeoutTimer.stop();
    const GattOp finishedOp = m_activeGattOp;
    m_gattOpInFlight = false;

    if (finishedOp.type == GattOp::Type::WriteChar && finishedOp.historySyncToken == m_historySyncToken) {
        if (finishedOp.isTodayActivityQuery && m_awaitingTodayActivity) {
            // Start settle timeout only after 0x81 is actually sent on the air
            m_historyStartTimer.start(950);
        } else if (finishedOp.isHistoryProbe
                   && m_historySyncActive
                   && finishedOp.historyProbeToken == m_historyProbeToken) {
            // Start reply timeout only after this probe packet actually transmitted
            m_historyProbeTimer.start(1600);
        }
    }

    const int wait = std::max(10, delayMs);
    m_gattOpTimer.start(wait);
}

void BleWatchManager::onGattOpTimeout() {
    if (!m_gattOpInFlight) {
        return;
    }
    emit packetLogged(QStringLiteral("system"),
                      tr("GATT Op Timeout: %1").arg(m_activeGattOp.label),
                      FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                      FeeaCodec::toHexString(m_activeGattOp.value),
                      0,
                      QStringLiteral("error"));
    finishActiveGattOp(30);
}

void BleWatchManager::onCharacteristicWritten(const QLowEnergyCharacteristic &characteristic, const QByteArray &value) {
    Q_UNUSED(value)
    if (m_gattOpInFlight
        && m_activeGattOp.type == GattOp::Type::WriteChar
        && m_activeGattOp.characteristic.uuid() == characteristic.uuid()) {
        finishActiveGattOp(m_activeGattOp.postDelayMs);
    }
}

void BleWatchManager::onDescriptorWritten(const QLowEnergyDescriptor &descriptor, const QByteArray &value) {
    Q_UNUSED(descriptor)
    Q_UNUSED(value)
    if (m_gattOpInFlight && m_activeGattOp.type == GattOp::Type::WriteDescriptor) {
        finishActiveGattOp(m_activeGattOp.postDelayMs);
    }
}

void BleWatchManager::onServiceError(QLowEnergyService::ServiceError error) {
    if (error == QLowEnergyService::NoError) {
        return;
    }
    emit packetLogged(QStringLiteral("system"),
                      tr("GATT Error (%1)").arg(static_cast<int>(error)),
                      FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                      m_activeGattOp.label,
                      0,
                      QStringLiteral("error"));
    if (m_gattOpInFlight) {
        finishActiveGattOp(40);
    }
}

void BleWatchManager::handleParsedHealth(const ParsedHealthPacket &parsed) {
    if (!parsed.valid) {
        return;
    }
    if (parsed.hasSteps) {
        auto isActivityCmd = [](uint8_t cmd) {
            return cmd == FeeaCodec::CmdGetTodayActivity
                || cmd == FeeaCodec::CmdGetActivityLegacy
                || (cmd >= FeeaCodec::CmdGetPastActivityBase && cmd <= 0x87);
        };

        int resolvedDayOffset = parsed.dayOffset;

        // During strategy discovery, never latch on an all-zero response or an explicit today echo
        if (m_historySyncActive
            && m_historyProbeDayOffset == 1
            && m_detectedHistoryStrategy == HistoryStepStrategy::None
            && isActivityCmd(parsed.sourceCommand)) {
            if (parsed.steps == 0 && parsed.distanceMeters == 0) {
                emit packetLogged(QStringLiteral("system"),
                                  tr("History probe returned zero steps — trying next opcode"),
                                  FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                                  QStringLiteral("0x%1").arg(parsed.sourceCommand, 2, 16, QLatin1Char('0')).toUpper(),
                                  0,
                                  QStringLiteral("sent"));
                m_historyProbeTimer.stop();
                onHistoryProbeTimeout();
                return;
            }
            if (parsed.hasExplicitDayOffset
                && parsed.dayOffset == 0
                && m_lastTodaySteps > 0
                && parsed.steps == m_lastTodaySteps
                && parsed.distanceMeters == m_lastTodayDistance) {
                emit packetLogged(QStringLiteral("system"),
                                  tr("History probe echoed today's total — trying next opcode"),
                                  FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                                  QStringLiteral("0x%1").arg(parsed.sourceCommand, 2, 16, QLatin1Char('0')).toUpper(),
                                  0,
                                  QStringLiteral("sent"));
                m_historyProbeTimer.stop();
                onHistoryProbeTimeout();
                return;
            }
        }

        if (m_historySyncActive
            && m_historyProbeDayOffset > 0
            && !parsed.hasExplicitDayOffset
            && (parsed.sourceCommand == m_pendingHistoryCommand
                || (isActivityCmd(parsed.sourceCommand) && isActivityCmd(m_pendingHistoryCommand)))) {
            // Guard against watches that ignore the trailing dayOffset byte on 0x81 and echo today's total
            if (parsed.sourceCommand == FeeaCodec::CmdGetTodayActivity
                && m_historyProbeDayOffset == 1
                && m_detectedHistoryStrategy == HistoryStepStrategy::None
                && m_lastTodaySteps > 0
                && parsed.steps == m_lastTodaySteps
                && parsed.distanceMeters == m_lastTodayDistance) {
                emit packetLogged(QStringLiteral("system"),
                                  tr("History probe 0x81 01 echoed today's total — trying next opcode"),
                                  FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                                  QStringLiteral("%1 steps").arg(parsed.steps),
                                  0,
                                  QStringLiteral("sent"));
                m_historyProbeTimer.stop();
                onHistoryProbeTimeout();
                return;
            }
            resolvedDayOffset = m_historyProbeDayOffset;
        }

        if (resolvedDayOffset == 0 && (parsed.steps > 0 || m_lastTodaySteps < 0)) {
            m_lastTodaySteps = parsed.steps;
            m_lastTodayDistance = parsed.distanceMeters;
            if (m_awaitingTodayActivity
                && (parsed.sourceCommand == FeeaCodec::CmdGetTodayActivity
                    || parsed.sourceCommand == FeeaCodec::CmdGetActivityLegacy)) {
                m_awaitingTodayActivity = false;
                // Today's 0x81 reply arrived — wait briefly for trailing bytes, then begin past-day probing
                m_historyStartTimer.start(160);
            }
        }

        emit activityDataReceived(resolvedDayOffset, parsed.steps, parsed.distanceMeters);

        if (m_historySyncActive && m_historyProbeDayOffset > 0 && resolvedDayOffset == m_historyProbeDayOffset) {
            m_historyProbeTimer.stop();
            static const HistoryStepStrategy kStrategies[] = {
                HistoryStepStrategy::Cmd81DayOffset,
                HistoryStepStrategy::Cmd82Sequential,
                HistoryStepStrategy::Cmd82DayOffset,
                HistoryStepStrategy::Cmd09DayOffset
            };
            if (m_detectedHistoryStrategy == HistoryStepStrategy::None
                && m_historyProbeStrategyIdx >= 0
                && m_historyProbeStrategyIdx < 4) {
                m_detectedHistoryStrategy = kStrategies[m_historyProbeStrategyIdx];
                emit packetLogged(QStringLiteral("system"),
                                  tr("History Strategy Matched"),
                                  FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                                  FeeaCodec::historyStrategyCommandLabel(1, m_detectedHistoryStrategy),
                                  0,
                                  QStringLiteral("ack"));
            }
            m_historyDaysReceived += 1;
            m_historyProbeDayOffset += 1;
            m_historyProbeToken += 1;
            if (m_historyProbeDayOffset <= 6) {
                m_historyInterProbeTimer.start(120);
            } else {
                finishHistorySync();
            }
        }
    }
    if (parsed.hasHeartRate) {
        emit heartRateReceived(parsed.heartRateBpm);
    }
    if (parsed.hasSpo2) {
        // Ignore short 0x82 frames while actively probing past-day step history (0x82 = yesterday)
        if (!(m_historySyncActive
              && parsed.sourceCommand == FeeaCodec::CmdGetPastActivityBase
              && m_pendingHistoryCommand == FeeaCodec::CmdGetPastActivityBase)) {
            emit spo2Received(parsed.spo2Percent);
        }
    }
    if (parsed.hasBloodPressure) {
        emit bloodPressureReceived(parsed.systolicMmHg, parsed.diastolicMmHg);
    }
    if (parsed.hasBattery && parsed.batteryPercent >= 0 && parsed.batteryPercent <= 100) {
        m_batteryLevel = parsed.batteryPercent;
        emit batteryLevelChanged(m_batteryLevel);
    }
    if (parsed.hasWatchAction && parsed.watchActionCode >= 0) {
        emit watchActionReceived(parsed.watchActionCode);
    }
    if (parsed.hasManufacturer && !parsed.manufacturer.isEmpty()) {
        m_deviceInfo[QStringLiteral("manufacturer")] = parsed.manufacturer;
        const auto detected = FeeaCodec::detectFromManufacturer(parsed.manufacturer);
        if (detected != ProtocolVersion::Unknown) {
            m_detectedProtocol = detected;
            emit protocolChanged();
        }
        emit deviceInfoChanged();
    }
    if (parsed.hasFirmware && !parsed.firmware.isEmpty()) {
        m_deviceInfo[QStringLiteral("firmware")] = parsed.firmware;
        emit deviceInfoChanged();
    }
}

void BleWatchManager::onCharacteristicRead(const QLowEnergyCharacteristic &characteristic, const QByteArray &value) {
    if (characteristic.uuid() == GattUuids::CharBatteryLevel && !value.isEmpty()) {
        m_batteryLevel = static_cast<uint8_t>(value.at(0));
        emit batteryLevelChanged(m_batteryLevel);
    } else if (characteristic.uuid() == GattUuids::CharActivity) {
        emit packetLogged(QStringLiteral("rx"),
                          tr("Activity Telemetry (0xFEE1)"),
                          FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                          FeeaCodec::toHexString(value),
                          1,
                          QStringLiteral("ack"));
        handleParsedHealth(FeeaCodec::parseFee1Activity(value));
    } else if (characteristic.uuid() == GattUuids::CharAuxRead) {
        emit packetLogged(QStringLiteral("rx"),
                          tr("Activity Aux (0xFEE4)"),
                          FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                          FeeaCodec::toHexString(value),
                          1,
                          QStringLiteral("ack"));
    } else {
        QByteArray cleaned = value;
        cleaned.replace('\0', QByteArray());
        const QString text = QString::fromUtf8(cleaned).trimmed();
        if (!text.isEmpty()) {
            if (characteristic.uuid() == GattUuids::CharManufacturerName) {
                m_deviceInfo[QStringLiteral("manufacturer")] = text;
                m_detectedProtocol = FeeaCodec::detectFromManufacturer(text);
                emit protocolChanged();
                emit deviceInfoChanged();
            } else if (characteristic.uuid() == GattUuids::CharModelNumber) {
                m_deviceInfo[QStringLiteral("model")] = text;
                emit deviceInfoChanged();
            } else if (characteristic.uuid() == GattUuids::CharFirmwareRevision) {
                m_deviceInfo[QStringLiteral("firmware")] = text;
                emit deviceInfoChanged();
            } else if (characteristic.uuid() == GattUuids::CharSoftwareRevision) {
                m_deviceInfo[QStringLiteral("software")] = text;
                if (m_deviceInfo.value(QStringLiteral("firmware")).toString().trimmed().isEmpty()) {
                    m_deviceInfo[QStringLiteral("firmware")] = text;
                }
                emit deviceInfoChanged();
            } else if (characteristic.uuid() == GattUuids::CharHardwareRevision) {
                m_deviceInfo[QStringLiteral("hardware")] = text;
                emit deviceInfoChanged();
            } else if (characteristic.uuid() == GattUuids::CharSerialNumber) {
                m_deviceInfo[QStringLiteral("serial")] = text;
                emit deviceInfoChanged();
            }
        }
    }

    if (m_gattOpInFlight
        && m_activeGattOp.type == GattOp::Type::ReadChar
        && m_activeGattOp.characteristic.uuid() == characteristic.uuid()) {
        finishActiveGattOp(m_activeGattOp.postDelayMs);
    }
}

void BleWatchManager::onCharacteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &value) {
    if (characteristic.uuid() == GattUuids::CharBatteryLevel && !value.isEmpty()) {
        m_batteryLevel = static_cast<uint8_t>(value.at(0));
        emit batteryLevelChanged(m_batteryLevel);
        return;
    }

    if (characteristic.uuid() == GattUuids::CharHeartRateMeasurement) {
        const int bpm = FeeaCodec::parseStandardHeartRate(value);
        if (bpm > 0) {
            emit heartRateReceived(bpm);
        }
        return;
    }

    if (characteristic.uuid() == GattUuids::CharPlxContinuous
        || characteristic.uuid() == GattUuids::CharPlxSpotCheck) {
        const int spo2 = FeeaCodec::parseStandardSpo2(value);
        if (spo2 > 0) {
            emit spo2Received(spo2);
        }
        return;
    }

    if (characteristic.uuid() == GattUuids::CharActivity) {
        emit packetLogged(QStringLiteral("rx"),
                          tr("Activity Update (0xFEE1)"),
                          FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                          FeeaCodec::toHexString(value),
                          1,
                          QStringLiteral("ack"));
        handleParsedHealth(FeeaCodec::parseFee1Activity(value));
        return;
    }

    // Auto-learn V1 vs V2 from the watch's own 0xFE 0xEA frame header if not already known
    const auto frameVer = FeeaCodec::detectFromIncomingFrame(value);
    if (frameVer != ProtocolVersion::Unknown && m_detectedProtocol == ProtocolVersion::Unknown) {
        m_detectedProtocol = frameVer;
        emit protocolChanged();
    }

    const QString protoLabel = FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref));

    // Reassemble multi-chunk 0xFEEA frames (and handle multiple or split-header frames across notifies)
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool bufferFresh = (m_rxLastChunkMs > 0 && (nowMs - m_rxLastChunkMs) <= 1200);
    const bool midFrameActive = bufferFresh
        && m_rxExpectedLength > 0
        && m_rxAssemblyBuffer.size() < m_rxExpectedLength;
    const bool partialHeaderActive = bufferFresh
        && !m_rxAssemblyBuffer.isEmpty()
        && m_rxExpectedLength == 0
        && m_rxAssemblyBuffer.size() < 4;

    auto isValidHeaderPrefix = [](const QByteArray &buf) -> bool {
        if (buf.isEmpty() || static_cast<uint8_t>(buf.at(0)) != FeeaCodec::HeaderByte0) {
            return false;
        }
        if (buf.size() >= 2 && static_cast<uint8_t>(buf.at(1)) != FeeaCodec::HeaderByte1) {
            return false;
        }
        if (buf.size() >= 3) {
            const uint8_t prefix = static_cast<uint8_t>(buf.at(2)) & 0xF0;
            if (prefix != FeeaCodec::V1Prefix && prefix != FeeaCodec::V2Prefix) {
                return false;
            }
        }
        return true;
    };

    if (midFrameActive) {
        m_rxAssemblyBuffer.append(value);
        m_rxLastChunkMs = nowMs;
    } else if (partialHeaderActive) {
        m_rxAssemblyBuffer.append(value);
        m_rxLastChunkMs = nowMs;
        if (m_rxAssemblyBuffer.size() < 4) {
            if (!isValidHeaderPrefix(m_rxAssemblyBuffer)) {
                m_rxAssemblyBuffer.clear();
            }
            return;
        }
        const int resolvedLen = FeeaCodec::expectedFrameLength(m_rxAssemblyBuffer);
        if (resolvedLen > 0) {
            m_rxExpectedLength = resolvedLen;
        } else {
            const QByteArray raw = m_rxAssemblyBuffer;
            m_rxAssemblyBuffer.clear();
            m_rxExpectedLength = 0;
            emit packetLogged(QStringLiteral("rx"),
                              FeeaCodec::describeIncomingFrame(raw),
                              protoLabel,
                              FeeaCodec::toHexString(raw),
                              1,
                              QStringLiteral("ack"));
            handleParsedHealth(FeeaCodec::parseFeeaHealthResponse(raw));
            return;
        }
    } else {
        const int expLen = FeeaCodec::expectedFrameLength(value);
        if (expLen > 0) {
            m_rxAssemblyBuffer = value;
            m_rxExpectedLength = expLen;
            m_rxLastChunkMs = nowMs;
        } else if (value.size() < 4 && isValidHeaderPrefix(value)) {
            m_rxAssemblyBuffer = value;
            m_rxExpectedLength = 0;
            m_rxLastChunkMs = nowMs;
            return;
        } else {
            m_rxAssemblyBuffer.clear();
            m_rxExpectedLength = 0;
            emit packetLogged(QStringLiteral("rx"),
                              FeeaCodec::describeIncomingFrame(value),
                              protoLabel,
                              FeeaCodec::toHexString(value),
                              1,
                              QStringLiteral("ack"));
            handleParsedHealth(FeeaCodec::parseFeeaHealthResponse(value));
            return;
        }
    }

    while (m_rxExpectedLength > 0 && m_rxAssemblyBuffer.size() >= m_rxExpectedLength) {
        const QByteArray completeFrame = m_rxAssemblyBuffer.left(m_rxExpectedLength);
        m_rxAssemblyBuffer.remove(0, m_rxExpectedLength);
        if (m_rxAssemblyBuffer.isEmpty()) {
            m_rxExpectedLength = 0;
        } else if (m_rxAssemblyBuffer.size() < 4) {
            if (isValidHeaderPrefix(m_rxAssemblyBuffer)) {
                m_rxExpectedLength = 0;
            } else {
                m_rxAssemblyBuffer.clear();
                m_rxExpectedLength = 0;
            }
        } else {
            m_rxExpectedLength = FeeaCodec::expectedFrameLength(m_rxAssemblyBuffer);
            if (m_rxExpectedLength < 0) {
                m_rxAssemblyBuffer.clear();
                m_rxExpectedLength = 0;
            }
        }

        const QString frameHex = FeeaCodec::toHexString(completeFrame);
        emit packetLogged(QStringLiteral("rx"),
                          FeeaCodec::describeIncomingFrame(completeFrame),
                          protoLabel,
                          frameHex,
                          1,
                          QStringLiteral("ack"));

        const ParsedHealthPacket parsed = FeeaCodec::parseFeeaHealthResponse(completeFrame);
        const uint8_t frameCmd = (completeFrame.size() >= 5) ? static_cast<uint8_t>(completeFrame.at(4)) : 0;

        if (m_awaitingTodayActivity && frameCmd == FeeaCodec::CmdGetTodayActivity) {
            m_lastToday0x81RawHex = frameHex;
            m_awaitingTodayActivity = false;
            m_historyStartTimer.start(140);
        }

        // Fast-skip probes during strategy discovery that return a non-step reply (e.g. 4B 00 00 00 00)
        // or an exact byte-for-byte echo of today's 0x81 reply.
        if (m_historySyncActive
            && m_historyProbeDayOffset == 1
            && m_detectedHistoryStrategy == HistoryStepStrategy::None
            && frameCmd == m_pendingHistoryCommand
            && (!parsed.hasSteps || (!m_lastToday0x81RawHex.isEmpty() && frameHex == m_lastToday0x81RawHex))) {
            emit packetLogged(QStringLiteral("system"),
                              tr("History probe returned non-step or echoed reply — trying next opcode"),
                              protoLabel,
                              QStringLiteral("0x%1").arg(frameCmd, 2, 16, QLatin1Char('0')).toUpper(),
                              0,
                              QStringLiteral("sent"));
            m_historyProbeTimer.stop();
            onHistoryProbeTimeout();
            continue;
        }

        handleParsedHealth(parsed);
    }
}

bool BleWatchManager::enqueuePacket(const QByteArray &packet,
                                    const QString &actionLabel,
                                    bool isTodayActivityQuery,
                                    bool isHistoryProbe,
                                    quint32 historySyncToken,
                                    int historyProbeToken) {
    if (m_state != ConnectionState::Connected) {
        emit errorOccurred(tr("Connect a watch before sending commands."));
        return false;
    }
    ensureFeeaCharacteristics();
    if (!m_feeaService) {
        emit errorOccurred(tr("Connected device does not expose BLE service 0xFEEA."));
        return false;
    }
    if (!m_dataOutChar.isValid()) {
        if (m_feeaService->state() == QLowEnergyService::RemoteServiceDiscovering) {
            emit errorOccurred(tr("Still discovering 0xFEEA characteristics — please try again in a moment."));
        } else {
            emit errorOccurred(tr("Watch 0xFEEA write characteristic (0xFEE2) is unavailable."));
        }
        return false;
    }

    const bool supportsWrite = (m_dataOutChar.properties() & QLowEnergyCharacteristic::Write) != 0;
    const bool supportsWriteNoResp = (m_dataOutChar.properties() & QLowEnergyCharacteristic::WriteNoResponse) != 0;
    const auto mode = (m_preferWriteNoResponse && supportsWriteNoResp)
        ? QLowEnergyService::WriteWithoutResponse
        : (supportsWrite ? QLowEnergyService::WriteWithResponse : QLowEnergyService::WriteWithoutResponse);

    const auto activeVersion = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    const auto chunks = FeeaCodec::chunkPacket(packet, m_mtuSize);
    for (int i = 0; i < chunks.size(); ++i) {
        const bool isLastChunk = (i + 1 == chunks.size());
        GattOp op;
        op.type = GattOp::Type::WriteChar;
        op.service = m_feeaService;
        op.characteristic = m_dataOutChar;
        op.value = chunks.at(i);
        op.writeMode = mode;
        op.label = actionLabel;
        op.postDelayMs = isLastChunk ? m_writeDelayMs : std::min(m_writeDelayMs, 20);
        if (isLastChunk) {
            op.isTodayActivityQuery = isTodayActivityQuery;
            op.isHistoryProbe = isHistoryProbe;
            op.historySyncToken = historySyncToken;
            op.historyProbeToken = historyProbeToken;
        }
        m_gattOpQueue.enqueue(op);
    }

    emit packetLogged(QStringLiteral("tx"),
                      actionLabel,
                      FeeaCodec::versionLabel(activeVersion),
                      FeeaCodec::toHexString(packet),
                      chunks.size(),
                      QStringLiteral("sent"));

    if (!m_gattOpInFlight && !m_gattOpTimer.isActive()) {
        processGattOpQueue();
    }
    return true;
}

bool BleWatchManager::sendSyncTime(const QDateTime &dateTime, int utcOffsetMinutes) {
    const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    const QByteArray packet = FeeaCodec::encodeSyncTime(version, dateTime, utcOffsetMinutes);
    return enqueuePacket(packet, tr("Sync Time"));
}

bool BleWatchManager::sendTimeFormat(bool use24Hour) {
    const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    const QByteArray packet = FeeaCodec::encodeTimeFormat(version, use24Hour);
    return enqueuePacket(packet, use24Hour ? tr("Set 24h Format") : tr("Set 12h Format"));
}

bool BleWatchManager::sendNotification(WatchAppIcon icon,
                                       const QString &title,
                                       const QString &body,
                                       int formatOverride) {
    const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    const int maxTextBytes = FeeaCodec::maxNotificationTextBytes(
        version,
        m_deviceInfo.value(QStringLiteral("firmware")).toString()
    );
    const auto activeFormat = (formatOverride >= 0 && formatOverride < NotificationFormatCount)
        ? static_cast<NotificationFormat>(formatOverride)
        : m_notificationFormat;
    const QByteArray packet = FeeaCodec::encodeNotification(
        version, icon, title, body, maxTextBytes, activeFormat
    );
    const QString label = (formatOverride >= 0 && formatOverride < NotificationFormatCount)
        ? tr("Formula #%1 (0x41)").arg(formatOverride + 1)
        : tr("Push Notification (0x41)");
    const bool sent = enqueuePacket(packet, label);

    // Also push via standard BLE Alert Notification Service (0x1811 / 0x2A46) on normal sends
    // (skip during 0xFEEA formula test iterations so ANS does not mask which 0x41/0x64 formula worked)
    if (sent && formatOverride < 0 && m_alertNotificationService && m_newAlertChar.isValid()
        && (m_newAlertChar.properties() & (QLowEnergyCharacteristic::Write | QLowEnergyCharacteristic::WriteNoResponse))) {
        const QByteArray ansPayload = FeeaCodec::encodeStandardNewAlert(icon, title, body);
        GattOp op;
        op.type = GattOp::Type::WriteChar;
        op.service = m_alertNotificationService;
        op.characteristic = m_newAlertChar;
        op.value = ansPayload;
        op.writeMode = (m_newAlertChar.properties() & QLowEnergyCharacteristic::WriteNoResponse)
            ? QLowEnergyService::WriteWithoutResponse
            : QLowEnergyService::WriteWithResponse;
        op.label = tr("BLE New Alert (0x2A46)");
        op.postDelayMs = 40;
        m_gattOpQueue.enqueue(op);
        emit packetLogged(QStringLiteral("tx"),
                          tr("BLE New Alert (0x2A46)"),
                          QStringLiteral("BLE ANS"),
                          FeeaCodec::toHexString(ansPayload),
                          1,
                          QStringLiteral("sent"));
        if (!m_gattOpInFlight && !m_gattOpTimer.isActive()) {
            processGattOpQueue();
        }
    }
    return sent;
}

bool BleWatchManager::sendFindWatch() {
    const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    const QByteArray packet = FeeaCodec::encodeFindWatch(version);
    const bool sent = enqueuePacket(packet, tr("Find Watch"));

    // Also ping standard BLE Immediate Alert (0x1802) through the serialized GATT queue if present
    if (m_immediateAlertService && m_alertLevelChar.isValid()) {
        GattOp op;
        op.type = GattOp::Type::WriteChar;
        op.service = m_immediateAlertService;
        op.characteristic = m_alertLevelChar;
        op.value = QByteArray(1, static_cast<char>(0x02));
        op.writeMode = (m_alertLevelChar.properties() & QLowEnergyCharacteristic::WriteNoResponse)
            ? QLowEnergyService::WriteWithoutResponse
            : QLowEnergyService::WriteWithResponse;
        op.label = tr("Immediate Alert");
        op.postDelayMs = 40;
        m_gattOpQueue.enqueue(op);
        if (!m_gattOpInFlight && !m_gattOpTimer.isActive()) {
            processGattOpQueue();
        }
    }
    return sent;
}

void BleWatchManager::refreshBattery() {
    if (m_batteryService && m_batteryChar.isValid()) {
        enqueueReadChar(m_batteryService, m_batteryChar, tr("Refresh Battery"));
    }
}

void BleWatchManager::refreshDeviceInfo() {
    if (m_state != ConnectionState::Connected) {
        return;
    }
    if (m_deviceInfoService) {
        const QList<QPair<QBluetoothUuid, QString>> charsToRead = {
            { GattUuids::CharManufacturerName, tr("Read Manufacturer") },
            { GattUuids::CharModelNumber,      tr("Read Model Number") },
            { GattUuids::CharFirmwareRevision, tr("Read Firmware Rev") },
            { GattUuids::CharSoftwareRevision, tr("Read Software Rev") },
            { GattUuids::CharHardwareRevision, tr("Read Hardware Rev") },
            { GattUuids::CharSerialNumber,     tr("Read Serial Number") }
        };
        for (const auto &entry : charsToRead) {
            const auto ch = m_deviceInfoService->characteristic(entry.first);
            if (ch.isValid()) {
                enqueueReadChar(m_deviceInfoService, ch, entry.second);
            }
        }
    }
    refreshBattery();
    ensureFeeaCharacteristics();
    if (m_dataOutChar.isValid()) {
        enqueueDeviceInfoQueries();
    }
}

bool BleWatchManager::requestHealthSync() {
    if (m_state != ConnectionState::Connected) {
        emit errorOccurred(tr("Connect a watch before refreshing steps and distance."));
        return false;
    }
    ensureFeeaCharacteristics();
    if (!m_feeaService) {
        emit errorOccurred(tr("Connected device does not expose BLE service 0xFEEA."));
        return false;
    }

    // Cancel any prior history sync cycle before starting a fresh one
    m_historyStartTimer.stop();
    m_historyProbeTimer.stop();
    m_historyInterProbeTimer.stop();
    m_historySyncToken += 1;
    m_awaitingTodayActivity = false;
    m_historySyncActive = false;
    m_historyDaysReceived = 0;
    m_historyProbeDayOffset = 0;
    m_pendingHistoryCommand = 0;
    m_lastToday0x81RawHex.clear();

    bool sentAny = false;
    // 1. Read live steps/distance characteristic (0xFEE1) if exposed as readable
    if (m_activityChar.isValid() && (m_activityChar.properties() & QLowEnergyCharacteristic::Read)) {
        enqueueReadChar(m_feeaService, m_activityChar, tr("Read Steps & Distance (0xFEE1)"));
        sentAny = true;
    }
    // 1b. Passively read 0xFEE4 if exposed as readable (logs auxiliary telemetry/sleep/history bytes)
    if (m_auxReadChar.isValid() && (m_auxReadChar.properties() & QLowEnergyCharacteristic::Read)) {
        enqueueReadChar(m_feeaService, m_auxReadChar, tr("Read Activity Aux (0xFEE4)"));
    }

    // 2. Query today's steps & distance via 0x81 (empty-payload get request).
    //    Past-day probing starts automatically AFTER 0x81 transmits and today's reply settles.
    if (m_dataOutChar.isValid()) {
        const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
        m_awaitingTodayActivity = true;
        if (enqueuePacket(FeeaCodec::encodeGetTodayActivity(version),
                          tr("Get Steps & Distance (0x81)"),
                          true,
                          false,
                          m_historySyncToken,
                          0)) {
            sentAny = true;
        } else {
            m_awaitingTodayActivity = false;
        }
    }

    if (!sentAny) {
        if (m_feeaService->state() == QLowEnergyService::RemoteServiceDiscovering) {
            emit errorOccurred(tr("Still discovering 0xFEEA characteristics — please try again in a moment."));
        } else {
            emit errorOccurred(tr("Watch does not expose 0xFEE1 or 0xFEE2 for steps and distance."));
        }
    }
    return sentAny;
}

void BleWatchManager::startHistorySync() {
    m_awaitingTodayActivity = false;
    if (m_state != ConnectionState::Connected || !m_dataOutChar.isValid()) {
        finishHistorySync();
        return;
    }
    m_historySyncActive = true;
    m_historyProbeDayOffset = 1;
    m_historyProbeStrategyIdx = 0;
    m_historyDaysReceived = 0;
    sendNextHistoryProbe();
}

void BleWatchManager::sendNextHistoryProbe() {
    m_historyInterProbeTimer.stop();
    if (!m_historySyncActive || m_state != ConnectionState::Connected || !m_dataOutChar.isValid()) {
        finishHistorySync();
        return;
    }

    static const HistoryStepStrategy kStrategies[] = {
        HistoryStepStrategy::Cmd81DayOffset,
        HistoryStepStrategy::Cmd82Sequential,
        HistoryStepStrategy::Cmd82DayOffset,
        HistoryStepStrategy::Cmd09DayOffset
    };

    HistoryStepStrategy activeStrategy = m_detectedHistoryStrategy;
    if (activeStrategy == HistoryStepStrategy::None) {
        if (m_historyProbeStrategyIdx < 0 || m_historyProbeStrategyIdx >= 4) {
            finishHistorySync();
            return;
        }
        activeStrategy = kStrategies[m_historyProbeStrategyIdx];
    }

    const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    const QByteArray packet = FeeaCodec::encodeGetHistoryActivity(version, m_historyProbeDayOffset, activeStrategy);
    const QString label = FeeaCodec::historyStrategyCommandLabel(m_historyProbeDayOffset, activeStrategy);

    m_pendingHistoryCommand = (packet.size() >= 5) ? static_cast<uint8_t>(packet.at(4)) : 0;
    m_historyProbeToken += 1;
    // m_historyProbeTimer starts inside finishActiveGattOp() once this packet actually transmits
    if (!enqueuePacket(packet, label, false, true, m_historySyncToken, m_historyProbeToken)) {
        finishHistorySync();
        return;
    }
}

void BleWatchManager::onHistoryProbeTimeout() {
    if (!m_historySyncActive) {
        return;
    }

    if (m_detectedHistoryStrategy == HistoryStepStrategy::None) {
        // Still probing dayOffset == 1: advance to next fallback opcode family
        m_historyProbeStrategyIdx += 1;
        if (m_historyProbeStrategyIdx < 4) {
            sendNextHistoryProbe();
        } else {
            finishHistorySync();
        }
        return;
    }

    // Strategy already latched: advance to next past day (watch may only keep 2-3 days in flash)
    m_historyProbeDayOffset += 1;
    if (m_historyProbeDayOffset <= 6) {
        sendNextHistoryProbe();
    } else {
        finishHistorySync();
    }
}

void BleWatchManager::finishHistorySync() {
    m_historyStartTimer.stop();
    m_historyProbeTimer.stop();
    m_historyInterProbeTimer.stop();
    m_awaitingTodayActivity = false;
    const bool wasActive = m_historySyncActive;
    const int syncedDays = m_historyDaysReceived;
    if (wasActive && syncedDays == 0 && m_detectedHistoryStrategy != HistoryStepStrategy::None) {
        // Previously latched strategy returned zero days — allow next sync to re-probe all strategies
        m_detectedHistoryStrategy = HistoryStepStrategy::None;
    }
    if (wasActive && syncedDays == 0) {
        emit packetLogged(QStringLiteral("system"),
                          tr("No Past-Day Steps Reply"),
                          FeeaCodec::versionLabel(FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref)),
                          QStringLiteral("Probed 0x81 01, 0x82..0x87, 0x82 01, 0x09 01"),
                          0,
                          QStringLiteral("sent"));
    }
    m_historySyncActive = false;
    m_historyProbeDayOffset = 0;
    m_pendingHistoryCommand = 0;
    m_historyProbeToken += 1;
    emit healthSyncFinished(syncedDays);
}

bool BleWatchManager::requestHeartRateReading() {
    if (m_state != ConnectionState::Connected) {
        emit errorOccurred(tr("Connect a watch before measuring heart rate."));
        return false;
    }
    const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    return enqueuePacket(FeeaCodec::encodeMeasureHeartRate(version), tr("Measure Heart Rate (0x6D)"));
}

bool BleWatchManager::requestSpo2Reading() {
    if (m_state != ConnectionState::Connected) {
        emit errorOccurred(tr("Connect a watch before measuring SpO2."));
        return false;
    }
    const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    return enqueuePacket(FeeaCodec::encodeMeasureSpo2(version), tr("Measure SpO2 (0x6B)"));
}

bool BleWatchManager::requestBloodPressureReading() {
    if (m_state != ConnectionState::Connected) {
        emit errorOccurred(tr("Connect a watch before measuring blood pressure."));
        return false;
    }
    const auto version = FeeaCodec::resolveVersion(m_detectedProtocol, m_protocolPref);
    return enqueuePacket(FeeaCodec::encodeMeasureBloodPressure(version), tr("Measure Blood Pressure (0x69)"));
}

} // namespace fitlink
