#pragma once

#include "protocol/FeeaCodec.h"

#include <QAbstractListModel>
#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QLowEnergyController>
#include <QLowEnergyDescriptor>
#include <QLowEnergyService>
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace fitlink {

class DiscoveredDevicesModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int length READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        DeviceIdRole = Qt::UserRole + 1,
        NameRole,
        RssiRole,
        HasFeeaUuidRole
    };

    struct Entry {
        QString id;
        QString name;
        int rssi = 0;
        bool hasFeeaUuid = false;
    };

    explicit DiscoveredDevicesModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void clear();
    void upsertDevice(const QString &id, const QString &name, int rssi, bool hasFeeaUuid);

signals:
    void countChanged();

private:
    QList<Entry> m_entries;
};

struct GattOp {
    enum class Type {
        ReadChar,
        WriteDescriptor,
        WriteChar
    };

    Type type = Type::WriteChar;
    QPointer<QLowEnergyService> service;
    QLowEnergyCharacteristic characteristic;
    QLowEnergyDescriptor descriptor;
    QByteArray value;
    QLowEnergyService::WriteMode writeMode = QLowEnergyService::WriteWithoutResponse;
    QString label;
    int postDelayMs = 40;
    bool isTodayActivityQuery = false;
    bool isHistoryProbe = false;
    quint32 historySyncToken = 0;
    int historyProbeToken = 0;
};

class BleWatchManager : public QObject {
    Q_OBJECT

public:
    enum class ConnectionState {
        Disconnected = 0,
        Scanning,
        Connecting,
        Connected
    };
    Q_ENUM(ConnectionState)

    explicit BleWatchManager(QObject *parent = nullptr);
    ~BleWatchManager() override;

    ConnectionState state() const { return m_state; }
    bool bluetoothAvailable() const { return m_bluetoothAvailable; }
    QString bluetoothStatusMessage() const { return m_bluetoothStatusMessage; }
    bool checkBluetoothAvailability();

    bool showAllDevices() const { return m_showAllDevices; }
    void setShowAllDevices(bool showAll);

    ProtocolVersion detectedProtocol() const { return m_detectedProtocol; }
    ProtocolPreference protocolPreference() const { return m_protocolPref; }
    void setProtocolPreference(ProtocolPreference pref);

    int mtuSize() const { return m_mtuSize; }
    void setMtuSize(int mtu);

    int writeDelayMs() const { return m_writeDelayMs; }
    void setWriteDelayMs(int delayMs);

    NotificationFormat notificationFormat() const { return m_notificationFormat; }
    void setNotificationFormat(NotificationFormat format);

    bool preferWriteNoResponse() const { return m_preferWriteNoResponse; }
    void setPreferWriteNoResponse(bool prefer);

    bool hasAlertNotificationService() const { return m_alertNotificationService != nullptr && m_newAlertChar.isValid(); }

    QString deviceName() const { return m_deviceName; }
    QString deviceAddress() const { return m_deviceAddress; }
    int batteryLevel() const { return m_batteryLevel; }
    QVariantMap deviceInfo() const { return m_deviceInfo; }
    DiscoveredDevicesModel *discoveredDevicesModel() { return &m_discoveredDevicesModel; }

    void startScan();
    void stopScan();
    void connectToDevice(const QString &addressOrId);
    void disconnectDevice();

    bool sendSyncTime(const QDateTime &dateTime, int utcOffsetMinutes);
    bool sendTimeFormat(bool use24Hour);
    bool sendNotification(WatchAppIcon icon,
                          const QString &title,
                          const QString &body,
                          int formatOverride = -1);
    bool sendFindWatch();
    void refreshBattery();
    void refreshDeviceInfo();
    bool requestHealthSync();
    bool requestHeartRateReading();
    bool requestSpo2Reading();
    bool requestBloodPressureReading();

signals:
    void stateChanged(ConnectionState state);
    void bluetoothAvailabilityChanged();
    void discoveredDevicesChanged();
    void connectedDeviceChanged();
    void batteryLevelChanged(int level);
    void deviceInfoChanged();
    void protocolChanged();
    void activityDataReceived(int dayOffset, int steps, int distanceMeters);
    void healthSyncFinished(int pastDaysSynced);
    void heartRateReceived(int bpm);
    void spo2Received(int percent);
    void bloodPressureReceived(int systolic, int diastolic);
    void watchActionReceived(int actionCode);
    void packetLogged(const QString &direction,
                      const QString &actionLabel,
                      const QString &protocolLabel,
                      const QString &hexPreview,
                      int chunkCount,
                      const QString &status);
    void errorOccurred(const QString &message);

private slots:
    void onDeviceDiscovered(const QBluetoothDeviceInfo &info);
    void onScanFinished();
    void onScanError(QBluetoothDeviceDiscoveryAgent::Error error);

    void onControllerConnected();
    void onControllerDisconnected();
    void onControllerError(QLowEnergyController::Error error);
    void onControllerMtuChanged(int mtu);
    void onServiceDiscovered(const QBluetoothUuid &serviceUuid);
    void onServiceDiscoveryFinished();

    void onFeeaServiceStateChanged(QLowEnergyService::ServiceState newState);
    void onBatteryServiceStateChanged(QLowEnergyService::ServiceState newState);
    void onDeviceInfoServiceStateChanged(QLowEnergyService::ServiceState newState);
    void onImmediateAlertServiceStateChanged(QLowEnergyService::ServiceState newState);
    void onHeartRateServiceStateChanged(QLowEnergyService::ServiceState newState);
    void onPulseOximeterServiceStateChanged(QLowEnergyService::ServiceState newState);
    void onAlertNotificationServiceStateChanged(QLowEnergyService::ServiceState newState);

    void onCharacteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &value);
    void onCharacteristicRead(const QLowEnergyCharacteristic &characteristic, const QByteArray &value);
    void onCharacteristicWritten(const QLowEnergyCharacteristic &characteristic, const QByteArray &value);
    void onDescriptorWritten(const QLowEnergyDescriptor &descriptor, const QByteArray &value);
    void onServiceError(QLowEnergyService::ServiceError error);

    void discoverNextService();
    void onServiceDiscoveryTimeout();
    void processGattOpQueue();
    void onGattOpTimeout();
    void onHistoryProbeTimeout();

private:
    void setState(ConnectionState newState);
    void ensureDiscoveryAgent();
    void ensureBluetoothPermissionsAndScan();
    void beginScanInternal();
    void cleanupConnection();
    void attachServiceSignals(QLowEnergyService *service);
    void advanceServiceDiscovery(QLowEnergyService *completedService);
    void handleServiceDetailsReady(QLowEnergyService *service);
    bool populateFeeaCharacteristics(bool enqueueSetupOps);
    bool ensureFeeaCharacteristics();
    void retryFeeaDiscovery();
    void enqueueDeviceInfoQueries();

    void enqueueReadChar(QLowEnergyService *service, const QLowEnergyCharacteristic &characteristic, const QString &label);
    void enqueueSubscribeToNotify(QLowEnergyService *service, const QLowEnergyCharacteristic &characteristic, const QString &label);
    bool enqueuePacket(const QByteArray &packet,
                       const QString &actionLabel,
                       bool isTodayActivityQuery = false,
                       bool isHistoryProbe = false,
                       quint32 historySyncToken = 0,
                       int historyProbeToken = 0);
    void finishActiveGattOp(int delayMs);
    void startHistorySync();
    void sendNextHistoryProbe();
    void finishHistorySync();
    void handleParsedHealth(const ParsedHealthPacket &parsed);
    static QString deviceIdentifier(const QBluetoothDeviceInfo &info);

    ConnectionState m_state = ConnectionState::Disconnected;
    bool m_bluetoothAvailable = false;
    QString m_bluetoothStatusMessage;
    bool m_showAllDevices = false;

    ProtocolVersion m_detectedProtocol = ProtocolVersion::Unknown;
    ProtocolPreference m_protocolPref = ProtocolPreference::Auto;
    int m_mtuSize = 20;
    int m_writeDelayMs = 50;
    NotificationFormat m_notificationFormat = NotificationFormat::Standard;
    bool m_preferWriteNoResponse = true;

    QBluetoothDeviceDiscoveryAgent *m_discoveryAgent = nullptr;
    QList<QBluetoothDeviceInfo> m_discoveredDevices;
    DiscoveredDevicesModel m_discoveredDevicesModel;

    QLowEnergyController *m_controller = nullptr;
    QLowEnergyService *m_feeaService = nullptr;
    QLowEnergyService *m_batteryService = nullptr;
    QLowEnergyService *m_deviceInfoService = nullptr;
    QLowEnergyService *m_immediateAlertService = nullptr;
    QLowEnergyService *m_heartRateService = nullptr;
    QLowEnergyService *m_pulseOximeterService = nullptr;
    QLowEnergyService *m_alertNotificationService = nullptr;

    QLowEnergyCharacteristic m_activityChar;
    QLowEnergyCharacteristic m_auxReadChar;
    QLowEnergyCharacteristic m_dataOutChar;
    QLowEnergyCharacteristic m_dataInChar;
    QLowEnergyCharacteristic m_batteryChar;
    QLowEnergyCharacteristic m_alertLevelChar;
    QLowEnergyCharacteristic m_heartRateChar;
    QLowEnergyCharacteristic m_spo2Char;
    QLowEnergyCharacteristic m_newAlertChar;

    QString m_deviceName;
    QString m_deviceAddress;
    int m_batteryLevel = -1;
    QVariantMap m_deviceInfo;
    QStringList m_discoveredServiceUuids;

    // Serialized service detail discovery (Android GATT allows only one in-flight op at a time)
    QQueue<QPointer<QLowEnergyService>> m_pendingServiceDiscoveries;
    QPointer<QLowEnergyService> m_discoveringService;
    QTimer m_serviceDiscoveryTimer;
    bool m_initializingGatt = false;
    bool m_feeaConfigured = false;
    bool m_feeaDetailsRetried = false;
    bool m_deviceInfoQueried = false;

    // Unified serialized GATT operation queue (reads, CCCD writes, and command writes)
    QQueue<GattOp> m_gattOpQueue;
    GattOp m_activeGattOp;
    bool m_gattOpInFlight = false;
    QTimer m_gattOpTimer;
    QTimer m_gattOpTimeoutTimer;

    // Multi-chunk 0xFEE3 notification frame reassembly buffer
    QByteArray m_rxAssemblyBuffer;
    int m_rxExpectedLength = 0;
    qint64 m_rxLastChunkMs = 0;

    // Adaptive multi-day step history prober state
    HistoryStepStrategy m_detectedHistoryStrategy = HistoryStepStrategy::None;
    bool m_awaitingTodayActivity = false;
    bool m_historySyncActive = false;
    quint32 m_historySyncToken = 0;
    int m_historyProbeToken = 0;
    int m_historyProbeStrategyIdx = 0;
    int m_historyProbeDayOffset = 0;
    uint8_t m_pendingHistoryCommand = 0;
    int m_historyDaysReceived = 0;
    int m_lastTodaySteps = -1;
    int m_lastTodayDistance = -1;
    QString m_lastToday0x81RawHex;
    QTimer m_historyStartTimer;
    QTimer m_historyProbeTimer;
    QTimer m_historyInterProbeTimer;
};

} // namespace fitlink
