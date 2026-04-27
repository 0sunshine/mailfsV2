#include "ServerManager.h"
#include <QFileInfo>

ServerManager::ServerManager(QObject* parent) : QObject(parent) {}

ServerManager::~ServerManager() { stop(); }

void ServerManager::start(const QString& serverExePath) {
    if (m_proc && m_proc->state() != QProcess::NotRunning) return;

    if (!m_proc) {
        m_proc = new QProcess(this);
        connect(m_proc, &QProcess::started,  this, &ServerManager::onStarted);
        connect(m_proc, &QProcess::readyReadStandardOutput, this, &ServerManager::onReadyRead);
        connect(m_proc, &QProcess::readyReadStandardError,  this, &ServerManager::onReadyRead);
        connect(m_proc, &QProcess::errorOccurred, this, &ServerManager::onErrorOccurred);
        connect(m_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, &ServerManager::onFinished);
    }

    m_proc->setProcessChannelMode(QProcess::MergedChannels);
    m_proc->start(serverExePath, {"serve"});
}

void ServerManager::stop() {
    if (m_proc) {
        m_proc->terminate();
        if (!m_proc->waitForFinished(2000))
            m_proc->kill();
    }
}

void ServerManager::onStarted() {
    m_running = true;
    emit runningChanged();
    appendLog("mailfs serve 已启动");
}

void ServerManager::onFinished(int exitCode, QProcess::ExitStatus) {
    m_running = false;
    emit runningChanged();
    appendLog(QString("mailfs serve 已退出 (code %1)").arg(exitCode));
}

void ServerManager::onReadyRead() {
    if (!m_proc) return;
    QString out = QString::fromLocal8Bit(m_proc->readAll()).trimmed();
    if (!out.isEmpty()) appendLog(out);
}

void ServerManager::onErrorOccurred(QProcess::ProcessError error) {
    m_running = false;
    emit runningChanged();
    QString msg;
    switch (error) {
        case QProcess::FailedToStart: msg = "找不到 mailfs 可执行文件，请将其放在 mailfs-ui 同目录下"; break;
        case QProcess::Crashed:       msg = "mailfs serve 意外崩溃"; break;
        default:                      msg = QString("进程错误 %1").arg(error); break;
    }
    appendLog(msg);
}

void ServerManager::appendLog(const QString& line) {
    if (!m_log.isEmpty()) m_log += "\n";
    m_log += line;
    if (m_log.size() > 4000) m_log = m_log.right(4000);
    emit logChanged();
}
