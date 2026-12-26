// SPDX-License-Identifier: GPL-3.0-or-later
#include "ShutdownDialog.h"
#include "AppIcons.h"
#include "HostInfo.h"

#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#include <windows.h>
#include <string>
#endif

ShutdownDialog::ShutdownDialog(quint32 ip, const QString &hostName, QWidget *parent)
    : QDialog(parent), m_ip(ip), m_hostName(hostName)
{
    setWindowTitle(tr("Remote Shutdown / Restart"));
    setWindowIcon(AppIcons::dialogWindowIcon(QStringLiteral("system-shutdown"), AppIcons::shutdown()));
    resize(420, 260);

    auto *mainLayout = new QVBoxLayout(this);
    auto *form = new QFormLayout();

    const QString ipStr = ipToString(ip);
    const QString targetText = (hostName.isEmpty() || hostName == ipStr)
        ? QStringLiteral("<b>%1</b>").arg(ipStr.toHtmlEscaped())
        : QStringLiteral("<b>%1</b> (%2)").arg(hostName.toHtmlEscaped(), ipStr.toHtmlEscaped());
    auto *targetValueLabel = new QLabel(targetText, this);
    targetValueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    form->addRow(tr("Target Host:"), targetValueLabel);

    m_actionCombo = new QComboBox(this);
    m_actionCombo->addItem(tr("Shutdown"), QStringLiteral("shutdown"));
    m_actionCombo->addItem(tr("Restart"), QStringLiteral("restart"));
    m_actionCombo->addItem(tr("Abort previous shutdown"), QStringLiteral("abort"));
    m_actionCombo->setAccessibleName(tr("Action:"));
    auto *actionLabel = new QLabel(tr("Action:"), this);
    actionLabel->setBuddy(m_actionCombo);
    form->addRow(actionLabel, m_actionCombo);

    m_timeoutSpin = new QSpinBox(this);
    m_timeoutSpin->setRange(0, 3600);
    m_timeoutSpin->setValue(30);
    m_timeoutSpin->setSuffix(tr(" seconds"));
    m_timeoutSpin->setAccessibleName(tr("Delay:"));
    auto *delayLabel = new QLabel(tr("Delay:"), this);
    delayLabel->setBuddy(m_timeoutSpin);
    form->addRow(delayLabel, m_timeoutSpin);

    m_forceCheck = new QCheckBox(tr("Force running applications to close"), this);
    m_forceCheck->setChecked(false);
    form->addRow(QString(), m_forceCheck);

    m_messageEdit = new QLineEdit(this);
    m_messageEdit->setMaxLength(512);
    m_messageEdit->setPlaceholderText(tr("System maintenance scheduled"));
    m_messageEdit->setAccessibleName(tr("Message:"));
    auto *msgLabel = new QLabel(tr("Message:"), this);
    msgLabel->setBuddy(m_messageEdit);
    form->addRow(msgLabel, m_messageEdit);

    mainLayout->addLayout(form);

    m_btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    if (auto *okBtn = m_btnBox->button(QDialogButtonBox::Ok))
        okBtn->setText(tr("Execute"));
    if (auto *cancelBtn = m_btnBox->button(QDialogButtonBox::Cancel))
        cancelBtn->setText(tr("Cancel"));
    mainLayout->addWidget(m_btnBox);

    connect(m_btnBox, &QDialogButtonBox::accepted, this, &ShutdownDialog::onExecuteClicked);
    connect(m_btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto updateFieldStates = [this]() {
        const bool isAbort = (m_actionCombo->currentData().toString() == QLatin1String("abort"));
        m_timeoutSpin->setEnabled(!isAbort);
        m_forceCheck->setEnabled(!isAbort);
        m_messageEdit->setEnabled(!isAbort);
    };
    connect(m_actionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateFieldStates);
    updateFieldStates();
}

void ShutdownDialog::onExecuteClicked()
{
    if (m_executing)
        return;

    const QString action = m_actionCombo->currentData().toString();
    const QString actionLabel = m_actionCombo->currentText();
    const QString target = ipToString(m_ip);

    if (action == QLatin1String("shutdown") || action == QLatin1String("restart")) {
        const QString hostDisplay = (m_hostName.isEmpty() || m_hostName == target)
            ? target
            : QStringLiteral("%1 (%2)").arg(m_hostName, target);
        const QMessageBox::StandardButton confirm = QMessageBox::question(
            this,
            tr("Confirm Remote Action"),
            tr("Execute \"%1\" on %2?").arg(actionLabel, hostDisplay),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (confirm != QMessageBox::Yes)
            return;
    }

#ifdef Q_OS_WIN
    QStringList args;
    args << QStringLiteral("/m") << QStringLiteral("\\\\%1").arg(target);

    if (action == QLatin1String("abort")) {
        args << QStringLiteral("/a");
    } else {
        if (action == QLatin1String("shutdown"))
            args << QStringLiteral("/s");
        else
            args << QStringLiteral("/r");

        args << QStringLiteral("/t") << QString::number(m_timeoutSpin->value());
        if (m_forceCheck->isChecked())
            args << QStringLiteral("/f");

        const QString msg = sanitizeNetworkText(m_messageEdit->text(), 512);
        if (!msg.isEmpty())
            args << QStringLiteral("/c") << msg;
    }

    QString shutdownExe = QStringLiteral("shutdown.exe");
    wchar_t sysDir[MAX_PATH] = {0};
    if (GetSystemDirectoryW(sysDir, MAX_PATH) > 0) {
        const QString candidate = QString::fromWCharArray(sysDir) + QStringLiteral("\\shutdown.exe");
        if (QFileInfo::exists(candidate))
            shutdownExe = candidate;
    }

    auto *proc = new QProcess(this);
    auto *timeoutTimer = new QTimer(proc);
    timeoutTimer->setSingleShot(true);
    auto *timedOut = new bool(false);

    m_executing = true;
    if (auto *okBtn = m_btnBox->button(QDialogButtonBox::Ok))
        okBtn->setEnabled(false);

    auto decodeWindowsOutput = [](const QByteArray &bytes) -> QString {
        if (bytes.isEmpty())
            return QString();
        const int wlen = MultiByteToWideChar(GetOEMCP(), 0, bytes.constData(), bytes.size(), nullptr, 0);
        if (wlen > 0) {
            std::wstring wbuf(static_cast<size_t>(wlen), L'\0');
            MultiByteToWideChar(GetOEMCP(), 0, bytes.constData(), bytes.size(), wbuf.data(), wlen);
            const QString decoded = QString::fromStdWString(wbuf).trimmed();
            if (!decoded.isEmpty())
                return decoded;
        }
        return QString::fromLocal8Bit(bytes).trimmed();
    };

    connect(timeoutTimer, &QTimer::timeout, this, [proc, timedOut]() {
        *timedOut = true;
        if (proc->state() != QProcess::NotRunning)
            proc->kill();
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, timeoutTimer, timedOut](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) {
            timeoutTimer->stop();
            delete timedOut;
            proc->deleteLater();
            m_executing = false;
            if (auto *okBtn = m_btnBox->button(QDialogButtonBox::Ok))
                okBtn->setEnabled(true);
            QMessageBox::warning(this, tr("Error"), tr("Failed to start shutdown.exe."));
        }
    });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, timeoutTimer, timedOut, decodeWindowsOutput](int exitCode, QProcess::ExitStatus exitStatus) {
        timeoutTimer->stop();
        const bool wasTimeout = *timedOut;
        delete timedOut;
        m_executing = false;
        if (auto *okBtn = m_btnBox->button(QDialogButtonBox::Ok))
            okBtn->setEnabled(true);

        if (!wasTimeout && exitStatus == QProcess::NormalExit && exitCode == 0) {
            proc->deleteLater();
            QMessageBox::information(this, tr("Success"), tr("Remote action command sent successfully."));
            accept();
            return;
        }

        QString err = decodeWindowsOutput(proc->readAllStandardError());
        if (err.isEmpty())
            err = decodeWindowsOutput(proc->readAllStandardOutput());
        if (wasTimeout && err.isEmpty())
            err = tr("Command timed out after 5 seconds.");
        proc->deleteLater();
        QMessageBox::warning(this, tr("Error"), tr("Failed to execute shutdown command:\n%1").arg(err));
    });

    timeoutTimer->start(5000);
    proc->start(shutdownExe, args);
#else
    QMessageBox::information(this, tr("Remote Shutdown"),
        tr("On Linux, remote shutdown requires RPC/SSH access.\n\nTarget: %1\nAction: %2").arg(target, actionLabel));
    accept();
#endif
}


