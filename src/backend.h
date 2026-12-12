#pragma once

#include <QObject>
#include <QFutureWatcher>
#include <QJsonObject>
#include <QList>
#include <QProcess>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList sections READ sections NOTIFY sectionsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString refreshedAt READ refreshedAt NOTIFY sectionsChanged)
    Q_PROPERTY(QVariantMap vitals READ vitals NOTIFY sectionsChanged)
    Q_PROPERTY(QVariantList wifiNetworks READ wifiNetworks NOTIFY wifiNetworksChanged)
    Q_PROPERTY(bool scanningWifi READ scanningWifi NOTIFY scanningWifiChanged)
    Q_PROPERTY(bool wifiBusy READ wifiBusy NOTIFY wifiBusyChanged)
    Q_PROPERTY(QVariantList shortcuts READ shortcuts NOTIFY shortcutsChanged)
    Q_PROPERTY(bool shortcutsLoading READ shortcutsLoading NOTIFY shortcutsLoadingChanged)
    Q_PROPERTY(QString shortcutsError READ shortcutsError NOTIFY shortcutsChanged)

public:
    explicit Backend(QObject *parent = nullptr);

    QVariantList sections() const { return m_sections; }
    bool loading() const { return m_loading; }
    bool busy() const { return m_busy; }
    QString refreshedAt() const { return m_refreshedAt; }
    QVariantMap vitals() const { return m_vitals; }
    QVariantList wifiNetworks() const { return m_wifiNetworks; }
    bool scanningWifi() const { return m_scanningWifi; }
    bool wifiBusy() const { return m_wifiBusy; }
    QVariantList shortcuts() const { return m_shortcuts; }
    bool shortcutsLoading() const { return m_shortcutsLoading; }
    QString shortcutsError() const { return m_shortcutsError; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void setValue(const QString &id, const QVariant &value);
    Q_INVOKABLE void activate(const QString &id);
    Q_INVOKABLE void scanWifi();
    Q_INVOKABLE void connectWifi(const QString &ssid, const QString &password);
    Q_INVOKABLE void copySystemInfo();
    Q_INVOKABLE void refreshShortcuts();
    Q_INVOKABLE QString reassignShortcut(const QString &id, const QString &keys);
    Q_INVOKABLE QString resetShortcut(const QString &id);
    Q_INVOKABLE QString addShortcut(const QString &keys, const QString &name, const QString &command);
    Q_INVOKABLE void resetAllShortcuts();

signals:
    void sectionsChanged();
    void loadingChanged();
    void busyChanged();
    void toast(const QString &message, bool error);
    void wifiNetworksChanged();
    void scanningWifiChanged();
    void wifiBusyChanged();
    void wifiConnectFinished(bool ok, const QString &message);
    void shortcutsChanged();
    void shortcutsLoadingChanged();
    void shortcutsRequested(bool add);

private:
    struct Task {
        QString program;
        QStringList arguments;
        QString success;
        bool detached = false;
        bool refreshAfter = false;
        QString retryCommand;
    };

    static QVariantMap gather();
    void rebuild();
    bool taskFor(const QString &id, const QVariant &value, Task &task) const;
    bool actionFor(const QString &id, Task &task) const;
    void applyIdleSetting(const QString &id, const QVariant &value);
    static QVariantMap loadShortcutsData();
    QVariantMap shortcutById(const QString &id) const;
    bool applyShortcutMetadata(const QJsonObject &metadata, const QString &success, QString &error);
    void enqueue(const Task &task);
    void runNext();
    void finishActionProcess();
    void finishActions();
    void finishWifiScan();
    void finishWifiConnect();
    void finishUpdateCheck();

    Task terminalTask(const QString &command, const QString &success = {}) const;

    QVariantList m_sections;
    QVariantMap m_state;
    QVariantMap m_vitals;
    QString m_refreshedAt;
    bool m_loading = false;
    bool m_refreshing = false;
    bool m_refreshQueued = false;
    bool m_busy = false;
    bool m_skipRefresh = false;

    QList<Task> m_tasks;
    Task m_activeTask;
    QString m_pendingSuccess;
    QString m_pendingError;
    QStringList m_terminalRetries;
    QProcess m_actionProcess;
    QTimer m_actionTimeout;
    bool m_processPending = false;
    bool m_actionTimedOut = false;

    QProcess m_updateProcess;
    QTimer m_updateTimeout;
    bool m_updateRunning = false;
    bool m_updateTimedOut = false;
    QString m_updateAvailable;
    bool m_updateUnknown = false;
    qint64 m_updateCheckedMs = 0;

    QVariantList m_wifiNetworks;
    bool m_scanningWifi = false;
    bool m_wifiBusy = false;
    bool m_wifiScanTimedOut = false;
    bool m_wifiConnectTimedOut = false;
    QString m_wifiConnectingSsid;
    QProcess m_wifiScanProcess;
    QProcess m_wifiConnectProcess;
    QTimer m_wifiScanTimeout;
    QTimer m_wifiConnectTimeout;

    QVariantList m_shortcuts;
    bool m_shortcutsLoading = false;
    QString m_shortcutsError;
    QFutureWatcher<QVariantMap> *m_shortcutWatcher = nullptr;
    bool m_shortcutRefreshQueued = false;
};
