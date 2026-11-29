// SPDX-FileCopyrightText: 2026 shenmo <shenmo@spark-app.store>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "autotrashwindow.h"

#include "autotrashcore.h"

#include <dbackgroundgroup.h>
#include <DLabel>
#include <DLineEdit>
#include <DSuggestButton>
#include <DTitlebar>
#include <DWidgetUtil>
#include <DWidget>
#include <dswitchbutton.h>

#include <QCloseEvent>
#include <QColor>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QIntValidator>
#include <QPalette>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStringList>
#include <QTimer>
#include <QWindow>
#include <QVBoxLayout>
#include <QVariantMap>

DWIDGET_USE_NAMESPACE

namespace {

QIcon applicationIcon()
{
    return QIcon::fromTheme(QStringLiteral("gxde-autotrash"),
                            QIcon(QStringLiteral(":/icons/gxde-autotrash.png")));
}

QColor secondaryTextColor(const QPalette &palette)
{
    // DTK2's PlaceholderText is too dark on dark themes, so pick the secondary
    // colour explicitly for both variants.
    if (palette.color(QPalette::Window).lightness() < 128)
        return QColor(QStringLiteral("#9e9e9e"));
    return QColor(QStringLiteral("#474747"));
}

void sendCleanupNotification()
{
    QDBusInterface interface(QStringLiteral("org.freedesktop.Notifications"),
                             QStringLiteral("/org/freedesktop/Notifications"),
                             QStringLiteral("org.freedesktop.Notifications"),
                             QDBusConnection::sessionBus());
    if (!interface.isValid())
        return;

    interface.call(QDBus::NoBlock, QStringLiteral("Notify"),
                   QStringLiteral("gxde-autotrash"), 0u,
                   QStringLiteral("gxde-autotrash"), AutoTrashWindow::tr("Autotrash"),
                   AutoTrashWindow::tr("Trash cleanup complete."), QStringList(),
                   QVariantMap(), 5000);
}

} // namespace

AutoTrashWindow::AutoTrashWindow(QWidget *parent)
    : DMainWindow(parent)
    , m_core(new AutoTrashCore(this))
{
    setWindowIcon(applicationIcon());
    setWindowTitle(tr("Autotrash Manager"));
    setWindowFlags(windowFlags() & ~Qt::WindowMaximizeButtonHint);
    resize(520, 340);
    setMinimumSize(460, 320);

    if (titlebar()) {
        titlebar()->setTitle(tr("Autotrash Manager"));
        titlebar()->setIcon(applicationIcon());
        titlebar()->setMenuVisible(false);
        titlebar()->setDisableFlags(Qt::WindowMaximizeButtonHint);
    }

    setupUi();
    updateSecondaryColors();
    m_core->refreshServiceFiles();
    loadFromCore();

    m_statusResetTimer = new QTimer(this);
    m_statusResetTimer->setSingleShot(true);
    connect(m_statusResetTimer, &QTimer::timeout, this, [this] {
        showStatus(tr("Settings are saved automatically."));
    });

    connect(m_core, &AutoTrashCore::cleanupFinished, this,
            &AutoTrashWindow::onCleanupFinished);
}

void AutoTrashWindow::showCentered()
{
    const QSize preferredSize = size();
    show();

    // dtk2widget/dxcb may shrink the native window to its internal default
    // (about 160x160) when the DMainWindow is shown, ignoring QWidget::resize()
    // and the minimum size. Resizing the QWindow after show() is what reaches
    // the platform plugin, and keeps the dxcb integration working.
    if (windowHandle() && windowHandle()->size() != preferredSize)
        windowHandle()->resize(preferredSize);

    Dtk::Widget::moveToCenter(this);
}

void AutoTrashWindow::setupUi()
{
    auto *central = new DWidget(this);
    setCentralWidget(central);

    auto *mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(24, 8, 24, 20);
    mainLayout->setSpacing(16);

    m_descriptionLabel = new QLabel(
        tr("This tool deletes files that have been in the trash for longer than the "
           "selected number of days, so you do not have to empty the trash by hand."),
        central);
    m_descriptionLabel->setWordWrap(true);
    mainLayout->addWidget(m_descriptionLabel);

    QFont sectionFont = font();
    sectionFont.setBold(true);

    // Automatic cleanup switch.
    m_serviceSwitch = new DSwitchButton(central);

    auto *serviceTitle = new DLabel(tr("Automatic cleanup"), central);
    serviceTitle->setFont(sectionFont);

    m_serviceHint = new QLabel(central);
    m_serviceHint->setWordWrap(true);

    auto *serviceTextLayout = new QVBoxLayout;
    serviceTextLayout->setContentsMargins(0, 0, 0, 0);
    serviceTextLayout->setSpacing(4);
    serviceTextLayout->addWidget(serviceTitle);
    serviceTextLayout->addWidget(m_serviceHint);

    auto *serviceRow = new DWidget(central);
    auto *serviceRowLayout = new QHBoxLayout(serviceRow);
    serviceRowLayout->setContentsMargins(0, 0, 0, 0);
    serviceRowLayout->setSpacing(16);
    serviceRowLayout->addLayout(serviceTextLayout, 1);
    serviceRowLayout->addWidget(m_serviceSwitch, 0, Qt::AlignVCenter);

    // Retention period. DSpinBox in this DTK2 port paints its value with the
    // placeholder colour, so use a DLineEdit with an integer validator instead.
    m_daysEdit = new DLineEdit(central);
    m_daysEdit->setValidator(new QIntValidator(AutoTrashCore::MinCleanupDays,
                                               AutoTrashCore::MaxCleanupDays,
                                               m_daysEdit));
    m_daysEdit->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_daysEdit->setFixedWidth(100);

    auto *daysTitle = new DLabel(tr("Keep trash for"), central);
    daysTitle->setFont(sectionFont);

    m_daysHint = new QLabel(tr("Files older than this are deleted automatically."),
                            central);
    m_daysHint->setWordWrap(true);

    auto *daysTextLayout = new QVBoxLayout;
    daysTextLayout->setContentsMargins(0, 0, 0, 0);
    daysTextLayout->setSpacing(4);
    daysTextLayout->addWidget(daysTitle);
    daysTextLayout->addWidget(m_daysHint);

    auto *daysUnit = new DLabel(tr("days"), central);

    auto *daysRow = new DWidget(central);
    auto *daysRowLayout = new QHBoxLayout(daysRow);
    daysRowLayout->setContentsMargins(0, 0, 0, 0);
    daysRowLayout->setSpacing(8);
    daysRowLayout->addLayout(daysTextLayout, 1);
    daysRowLayout->addWidget(m_daysEdit, 0, Qt::AlignVCenter);
    daysRowLayout->addWidget(daysUnit, 0, Qt::AlignVCenter);

    auto *groupLayout = new QVBoxLayout;
    groupLayout->setContentsMargins(0, 0, 0, 0);
    groupLayout->setSpacing(0);
    groupLayout->addWidget(serviceRow);
    groupLayout->addWidget(daysRow);

    auto *group = new DBackgroundGroup(groupLayout, central);
    group->setItemMargins(QMargins(16, 12, 16, 12));
    group->setItemSpacing(1);
    mainLayout->addWidget(group);

    mainLayout->addStretch(1);

    // Bottom action bar.
    m_statusLabel = new QLabel(tr("Settings are saved automatically."), central);
    m_statusLabel->setWordWrap(true);

    m_cleanButton = new DSuggestButton(tr("Clean Trash Now"), central);
    m_cleanButton->setMinimumSize(140, 36);

    auto *closeButton = new QPushButton(tr("Close"), central);
    closeButton->setMinimumSize(100, 36);

    auto *bottomLayout = new QHBoxLayout;
    bottomLayout->setSpacing(12);
    bottomLayout->addStretch(1);
    bottomLayout->addWidget(m_cleanButton, 0, Qt::AlignBottom);
    bottomLayout->addWidget(closeButton, 0, Qt::AlignBottom);

    mainLayout->addWidget(m_statusLabel);
    mainLayout->addLayout(bottomLayout);

    connect(m_serviceSwitch, &DSwitchButton::checkedChanged, this,
            &AutoTrashWindow::onServiceToggled);
    connect(m_daysEdit, &QLineEdit::editingFinished, this,
            &AutoTrashWindow::onCleanupDaysChanged);
    connect(m_daysEdit, &QLineEdit::textChanged, this,
            [this] { m_daysEdit->setAlert(false); });
    connect(m_cleanButton, &QPushButton::clicked, this,
            &AutoTrashWindow::onCleanNowClicked);
    connect(closeButton, &QPushButton::clicked, this, &AutoTrashWindow::close);
}

void AutoTrashWindow::loadFromCore()
{
    m_daysEdit->setText(QString::number(m_core->cleanupDays()));
    updateServiceUi();
}

void AutoTrashWindow::updateServiceUi()
{
    const bool enabled = m_core->isServiceEnabled();
    {
        const QSignalBlocker blocker(m_serviceSwitch);
        m_serviceSwitch->setChecked(enabled);
    }

    m_serviceHint->setText(enabled
                               ? tr("Runs at login and every 6 hours.")
                               : tr("Trash is only cleaned when you ask for it."));
}

void AutoTrashWindow::onServiceToggled(bool enabled)
{
    QString errorMessage;
    if (!m_core->setServiceEnabled(enabled, &errorMessage)) {
        const QSignalBlocker blocker(m_serviceSwitch);
        m_serviceSwitch->setChecked(!enabled);
        showStatus(errorMessage, true);
        return;
    }

    updateServiceUi();
    showStatus(enabled ? tr("Automatic cleanup enabled.")
                       : tr("Automatic cleanup disabled."));
}

void AutoTrashWindow::onCleanupDaysChanged()
{
    bool ok = false;
    const int days = m_daysEdit->text().trimmed().toInt(&ok);
    if (!ok) {
        m_daysEdit->setAlert(true);
        showStatus(tr("Please enter a valid number of days."), true);
        return;
    }

    if (days == m_core->cleanupDays()) {
        m_daysEdit->setAlert(false);
        m_daysEdit->setText(QString::number(days));
        return;
    }

    QString errorMessage;
    if (!m_core->setCleanupDays(days, &errorMessage)) {
        m_daysEdit->setAlert(true);
        showStatus(errorMessage, true);
        return;
    }

    m_daysEdit->setAlert(false);
    showStatus(tr("Cleanup days saved."));
}

void AutoTrashWindow::onCleanNowClicked()
{
    if (m_core->isCleaning())
        return;

    m_cleanButton->setEnabled(false);
    m_cleanButton->setText(tr("Cleaning..."));
    showStatus(tr("Cleaning trash..."));
    m_core->startCleanup();
}

void AutoTrashWindow::onCleanupFinished(bool success, const QString &message)
{
    m_cleanButton->setEnabled(true);
    m_cleanButton->setText(tr("Clean Trash Now"));

    if (success) {
        showStatus(tr("Trash cleanup complete."));
        sendCleanupNotification();
        return;
    }

    if (message.isEmpty()) {
        showStatus(tr("Trash cleanup failed."), true);
        return;
    }

    // Keep the status line on a single line and expose the full output as a
    // tooltip; autotrash can print a multi-line explanation.
    QString detail = message.section(QLatin1Char('\n'), 0, 0);
    if (detail.size() > 48)
        detail = detail.left(47) + QChar(0x2026);
    showStatus(tr("Trash cleanup failed: %1").arg(detail), true);
    m_statusLabel->setToolTip(message);
}

void AutoTrashWindow::closeEvent(QCloseEvent *event)
{
    // Persist a value that was typed but never committed with Enter.
    if (m_daysEdit->hasAcceptableInput())
        onCleanupDaysChanged();

    DMainWindow::closeEvent(event);
}

void AutoTrashWindow::updateSecondaryColors()
{
    const QColor color = secondaryTextColor(palette());

    const QList<QLabel *> secondaryLabels = {m_descriptionLabel, m_serviceHint,
                                             m_daysHint};
    for (QLabel *label : secondaryLabels) {
        if (!label)
            continue;
        QPalette labelPalette = label->palette();
        labelPalette.setColor(QPalette::WindowText, color);
        label->setPalette(labelPalette);
        label->setForegroundRole(QPalette::WindowText);
    }

    if (m_statusLabel && !m_statusWarning) {
        QPalette statusPalette = m_statusLabel->palette();
        statusPalette.setColor(QPalette::WindowText, color);
        m_statusLabel->setPalette(statusPalette);
        m_statusLabel->setForegroundRole(QPalette::WindowText);
    }
}

void AutoTrashWindow::changeEvent(QEvent *event)
{
    DMainWindow::changeEvent(event);

    if (event->type() == QEvent::PaletteChange
        || event->type() == QEvent::ApplicationPaletteChange
        || event->type() == QEvent::ThemeChange) {
        updateSecondaryColors();
    }
}

void AutoTrashWindow::showStatus(const QString &message, bool warning)
{
    if (!m_statusLabel)
        return;

    m_statusWarning = warning;

    QPalette statusPalette = m_statusLabel->palette();
    if (warning) {
        // The DTK2 palette stub has no warning role, so pick a readable red for
        // the current (light or dark) theme.
        const bool dark = palette().color(QPalette::Window).lightness() < 128;
        statusPalette.setColor(QPalette::WindowText,
                               dark ? QColor(QStringLiteral("#ff6b6b"))
                                    : QColor(QStringLiteral("#c62828")));
    } else {
        statusPalette.setColor(QPalette::WindowText, secondaryTextColor(palette()));
        m_statusLabel->setToolTip(QString());
    }
    m_statusLabel->setPalette(statusPalette);
    m_statusLabel->setText(message);
    m_statusLabel->update();

    if (!m_statusResetTimer)
        return;

    if (warning) {
        m_statusResetTimer->stop();
    } else {
        m_statusResetTimer->start(5000);
    }
}
