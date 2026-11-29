// SPDX-FileCopyrightText: 2026 shenmo <shenmo@spark-app.store>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef AUTOTRASHWINDOW_H
#define AUTOTRASHWINDOW_H

#include <DMainWindow>

DWIDGET_BEGIN_NAMESPACE
class DLabel;
class DLineEdit;
class DSuggestButton;
class DSwitchButton;
DWIDGET_END_NAMESPACE

class QCloseEvent;
class QEvent;
class QLabel;
class QTimer;

class AutoTrashCore;

class AutoTrashWindow : public Dtk::Widget::DMainWindow
{
    Q_OBJECT

public:
    explicit AutoTrashWindow(QWidget *parent = nullptr);

    // Shows, applies the intended size and centers the window. The size is
    // applied to the native QWindow because the dxcb platform plugin otherwise
    // shrinks DMainWindow to its internal default size on X11 sessions.
    void showCentered();

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private Q_SLOTS:
    void onServiceToggled(bool enabled);
    void onCleanupDaysChanged();
    void onCleanNowClicked();
    void onCleanupFinished(bool success, const QString &message);

private:
    void setupUi();
    void loadFromCore();
    void updateServiceUi();
    void updateSecondaryColors();
    void showStatus(const QString &message, bool warning = false);

    AutoTrashCore *m_core = nullptr;
    Dtk::Widget::DSwitchButton *m_serviceSwitch = nullptr;
    QLabel *m_descriptionLabel = nullptr;
    QLabel *m_serviceHint = nullptr;
    QLabel *m_daysHint = nullptr;
    Dtk::Widget::DLineEdit *m_daysEdit = nullptr;
    QLabel *m_statusLabel = nullptr;
    bool m_statusWarning = false;
    Dtk::Widget::DSuggestButton *m_cleanButton = nullptr;
    QTimer *m_statusResetTimer = nullptr;
};

#endif // AUTOTRASHWINDOW_H
