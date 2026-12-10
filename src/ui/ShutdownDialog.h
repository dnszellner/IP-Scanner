// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QSpinBox>

class ShutdownDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ShutdownDialog(quint32 ip, const QString &hostName, QWidget *parent = nullptr);

private slots:
    void onExecuteClicked();

private:
    quint32 m_ip;
    QString m_hostName;

    QComboBox *m_actionCombo = nullptr;
    QSpinBox *m_timeoutSpin = nullptr;
    QLineEdit *m_messageEdit = nullptr;
    QCheckBox *m_forceCheck = nullptr;
    QDialogButtonBox *m_btnBox = nullptr;
    bool m_executing = false;
};
