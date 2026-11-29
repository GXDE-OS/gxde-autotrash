// SPDX-FileCopyrightText: 2026 shenmo <shenmo@spark-app.store>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "autotrashcore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>

namespace {

QString configHome()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (path.isEmpty())
        path = QDir::homePath() + QStringLiteral("/.config");
    return path;
}

QString dataHome()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (path.isEmpty())
        path = QDir::homePath() + QStringLiteral("/.local/share");
    return path;
}

const QString kInstalledExecutable = QStringLiteral("/usr/bin/gxde-autotrash");

} // namespace

AutoTrashCore::AutoTrashCore(QObject *parent)
    : QObject(parent)
{
    loadCleanupDays();
}

AutoTrashCore::~AutoTrashCore()
{
    if (m_cleanupProcess) {
        m_cleanupProcess->kill();
        m_cleanupProcess->waitForFinished(3000);
    }
}

QString AutoTrashCore::configFilePath()
{
    return configHome() + QStringLiteral("/GXDE/gxde-autotrash/autotrash_manager.conf");
}

QString AutoTrashCore::timerFilePath()
{
    return dataHome() + QStringLiteral("/GXDE/gxde-k9/timer/autotrash.timer");
}

QString AutoTrashCore::autostartFilePath()
{
    return configHome() + QStringLiteral("/autostart/autotrash.desktop");
}

int AutoTrashCore::cleanupDays() const
{
    return m_cleanupDays;
}

void AutoTrashCore::loadCleanupDays()
{
    m_cleanupDays = DefaultCleanupDays;

    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    const QString content = QString::fromUtf8(file.readAll());
    static const QRegularExpression pattern(
        QStringLiteral("^\\s*CLEANUP_DAYS\\s*=\\s*(\\d+)\\s*$"),
        QRegularExpression::MultilineOption);
    const QRegularExpressionMatch match = pattern.match(content);
    if (!match.hasMatch())
        return;

    bool ok = false;
    const int days = match.captured(1).toInt(&ok);
    if (ok && days >= MinCleanupDays)
        m_cleanupDays = qMin(days, MaxCleanupDays);
}

bool AutoTrashCore::setCleanupDays(int days, QString *errorMessage)
{
    if (days < MinCleanupDays || days > MaxCleanupDays) {
        if (errorMessage) {
            *errorMessage = tr("The number of days must be between %1 and %2.")
                                .arg(MinCleanupDays)
                                .arg(MaxCleanupDays);
        }
        return false;
    }

    const QByteArray content = QStringLiteral("CLEANUP_DAYS=%1\n").arg(days).toUtf8();
    if (!writeTextFile(configFilePath(), content, errorMessage))
        return false;

    m_cleanupDays = days;
    return true;
}

bool AutoTrashCore::isServiceEnabled() const
{
    return QFileInfo::exists(timerFilePath());
}

bool AutoTrashCore::setServiceEnabled(bool enabled, QString *errorMessage)
{
    if (!enabled) {
        disableLegacySystemdTimer();

        bool success = true;
        const QStringList paths = {timerFilePath(), autostartFilePath()};
        for (const QString &path : paths) {
            if (!QFileInfo::exists(path))
                continue;
            if (QFile::remove(path))
                continue;
            success = false;
            if (errorMessage)
                *errorMessage = tr("Unable to remove \"%1\".").arg(path);
        }
        return success;
    }

    if (!writeTextFile(timerFilePath(), timerFileContent(), errorMessage))
        return false;

    if (!writeTextFile(autostartFilePath(), autostartFileContent(), errorMessage)) {
        QFile::remove(timerFilePath());
        return false;
    }

    return true;
}

void AutoTrashCore::refreshServiceFiles()
{
    // Upgrade path: older versions wrote a timer that ran every minute inside
    // the selected hours and/or pointed straight at autotrash with a hardcoded
    // retention period. Only rewrite those known legacy variants and leave a
    // custom schedule alone.
    if (!isServiceEnabled())
        return;

    bool rewriteTimer = false;
    QFile timer(timerFilePath());
    if (timer.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString content = QString::fromUtf8(timer.readAll()).trimmed();
        rewriteTimer = content.contains(QStringLiteral("| autotrash -d"))
                       || content.contains(QStringLiteral("* */6"));
    }

    // Failures are ignored here: the user sees an error when toggling the
    // switch, and a broken existing service should not block the window.
    QString ignored;
    if (rewriteTimer)
        writeTextFile(timerFilePath(), timerFileContent(), &ignored);

    if (!QFileInfo::exists(autostartFilePath()))
        writeTextFile(autostartFilePath(), autostartFileContent(), &ignored);
}

QByteArray AutoTrashCore::timerFileContent()
{
    return QStringLiteral("0 */6 * * * | %1 --cleanup\n")
        .arg(kInstalledExecutable)
        .toUtf8();
}

QByteArray AutoTrashCore::autostartFileContent()
{
    return QStringLiteral("[Desktop Entry]\n"
                          "Version=1.0\n"
                          "Name=trash-autoclean\n"
                          "Name[zh_CN]=自动清理回收站\n"
                          "Comment=\n"
                          "Type=Application\n"
                          "Exec=%1 --cleanup\n"
                          "Icon=user-trash-full\n"
                          "Categories=Utility\n")
        .arg(kInstalledExecutable)
        .toUtf8();
}

void AutoTrashCore::disableLegacySystemdTimer()
{
    // Versions before the gxde-k9 migration used a systemd user timer. Stop it
    // if a leftover unit is still enabled; failures are expected and ignored.
    QProcess process;
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(QStringLiteral("systemctl"),
                  {QStringLiteral("--user"), QStringLiteral("disable"), QStringLiteral("--now"),
                   QStringLiteral("autotrash.timer")});
    process.waitForFinished(2000);
}

bool AutoTrashCore::isCleaning() const
{
    return m_cleanupProcess != nullptr;
}

void AutoTrashCore::startCleanup()
{
    if (m_cleanupProcess)
        return;

    const QString program = QStandardPaths::findExecutable(QStringLiteral("autotrash"));
    if (program.isEmpty()) {
        Q_EMIT cleanupFinished(false,
                               tr("The autotrash command was not found. Please install the "
                                  "autotrash package."));
        return;
    }

    auto *process = new QProcess(this);
    m_cleanupProcess = process;
    process->setProcessChannelMode(QProcess::MergedChannels);

    connect(process, &QProcess::finished, this,
            [this, process](int exitCode, QProcess::ExitStatus exitStatus) {
                const QString output = QString::fromLocal8Bit(process->readAll()).trimmed();
                m_cleanupProcess = nullptr;
                process->deleteLater();

                if (exitStatus == QProcess::NormalExit && exitCode == 0) {
                    Q_EMIT cleanupFinished(true, output);
                    return;
                }

                const QString message =
                    output.isEmpty() ? tr("autotrash exited with code %1.").arg(exitCode)
                                     : output;
                Q_EMIT cleanupFinished(false, message);
            });

    connect(process, &QProcess::errorOccurred, this,
            [this, process](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart)
                    return;

                const QString message = process->errorString();
                m_cleanupProcess = nullptr;
                process->deleteLater();
                Q_EMIT cleanupFinished(
                    false, tr("Failed to start autotrash: %1").arg(message));
            });

    process->start(program,
                   {QStringLiteral("-d"), QString::number(m_cleanupDays)});
}

int AutoTrashCore::runCleanup(int days, QString *output)
{
    const QString program = QStandardPaths::findExecutable(QStringLiteral("autotrash"));
    if (program.isEmpty()) {
        if (output) {
            *output = tr("The autotrash command was not found. Please install the "
                         "autotrash package.");
        }
        return 127;
    }

    const int boundedDays = qBound(MinCleanupDays, days, MaxCleanupDays);

    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(program, {QStringLiteral("-d"), QString::number(boundedDays)});

    if (!process.waitForStarted(10000)) {
        if (output)
            *output = tr("Failed to start autotrash: %1").arg(process.errorString());
        return 126;
    }

    if (!process.waitForFinished(-1)) {
        process.kill();
        process.waitForFinished(3000);
        if (output)
            *output = tr("The trash cleanup timed out.");
        return 124;
    }

    const QString text = QString::fromLocal8Bit(process.readAll()).trimmed();
    if (output)
        *output = text;

    if (process.exitStatus() != QProcess::NormalExit)
        return 128 + process.exitCode();

    return process.exitCode();
}

bool AutoTrashCore::writeTextFile(const QString &path, const QByteArray &content,
                                  QString *errorMessage)
{
    const QFileInfo info(path);
    if (!QDir().mkpath(info.absolutePath())) {
        if (errorMessage) {
            *errorMessage = tr("Unable to create the directory \"%1\".")
                                .arg(info.absolutePath());
        }
        return false;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage =
                tr("Unable to write \"%1\": %2").arg(path, file.errorString());
        }
        return false;
    }

    if (file.write(content) != content.size()) {
        if (errorMessage) {
            *errorMessage =
                tr("Unable to write \"%1\": %2").arg(path, file.errorString());
        }
        file.cancelWriting();
        return false;
    }

    if (!file.commit()) {
        if (errorMessage) {
            *errorMessage =
                tr("Unable to write \"%1\": %2").arg(path, file.errorString());
        }
        return false;
    }

    return true;
}
