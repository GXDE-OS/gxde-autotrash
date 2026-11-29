// SPDX-FileCopyrightText: 2026 shenmo <shenmo@spark-app.store>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef AUTOTRASHCORE_H
#define AUTOTRASHCORE_H

#include <QObject>
#include <QString>

class QProcess;

// AutoTrashCore owns the state and the files used by the automatic trash
// cleanup service:
//   - ~/.config/GXDE/gxde-autotrash/autotrash_manager.conf
//   - ~/.local/share/GXDE/gxde-k9/timer/autotrash.timer
//   - ~/.config/autostart/autotrash.desktop
// The actual deletion is delegated to the "autotrash" command.
class AutoTrashCore : public QObject
{
    Q_OBJECT

public:
    static constexpr int DefaultCleanupDays = 30;
    static constexpr int MinCleanupDays = 1;
    static constexpr int MaxCleanupDays = 3650;

    explicit AutoTrashCore(QObject *parent = nullptr);
    ~AutoTrashCore() override;

    int cleanupDays() const;
    bool setCleanupDays(int days, QString *errorMessage = nullptr);

    bool isServiceEnabled() const;
    bool setServiceEnabled(bool enabled, QString *errorMessage = nullptr);

    // Rewrites an enabled service with the current file format. Used by the GUI
    // to migrate timers created by older versions of gxde-autotrash.
    void refreshServiceFiles();

    bool isCleaning() const;
    void startCleanup();

    static QString configFilePath();
    static QString timerFilePath();
    static QString autostartFilePath();

    // Synchronous cleanup used by the --cleanup command line mode. Returns the
    // exit code of autotrash (0 on success) and optionally its output.
    static int runCleanup(int days, QString *output = nullptr);

Q_SIGNALS:
    void cleanupFinished(bool success, const QString &message);

private:
    void loadCleanupDays();
    void disableLegacySystemdTimer();
    static QByteArray timerFileContent();
    static QByteArray autostartFileContent();
    bool writeTextFile(const QString &path, const QByteArray &content,
                       QString *errorMessage);

    int m_cleanupDays = DefaultCleanupDays;
    QProcess *m_cleanupProcess = nullptr;
};

#endif // AUTOTRASHCORE_H
