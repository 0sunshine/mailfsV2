#pragma once
#include <QObject>
#include <QProcess>
#include <QString>

class ServerManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString log READ log NOTIFY logChanged)

public:
    explicit ServerManager(QObject* parent = nullptr);
    ~ServerManager();

    bool running() const { return m_running; }
    QString log() const { return m_log; }

    Q_INVOKABLE void start(const QString& serverExePath);
    Q_INVOKABLE void stop();

signals:
    void runningChanged();
    void logChanged();

private slots:
    void onStarted();
    void onFinished(int exitCode, QProcess::ExitStatus status);
    void onReadyRead();
    void onErrorOccurred(QProcess::ProcessError error);

private:
    void appendLog(const QString& line);

    QProcess* m_proc = nullptr;
    bool      m_running = false;
    QString   m_log;
};
