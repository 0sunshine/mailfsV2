#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QVariantList>
#include <QList>

class TransferManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY tasksChanged)

public:
    enum Status { Pending = 0, Running = 1, Done = 2, Failed = 3 };

    explicit TransferManager(QObject* parent = nullptr);

    Q_INVOKABLE QString startDownload(const QString& folder, const QString& localPath,
                                       const QString& fileName, const QString& savePath);
    Q_INVOKABLE void startUpload(const QString& folder, const QString& localFilePath);
    Q_INVOKABLE void cancelTask(const QString& taskId);
    Q_INVOKABLE void clearCompleted();

    Q_INVOKABLE void setBaseUrl(const QString& url)  { m_baseUrl = url; }
    Q_INVOKABLE void setAuth(const QString& user, const QString& pass) { m_user = user; m_pass = pass; }

    QVariantList tasks() const;

signals:
    void tasksChanged();

private:
    struct Task {
        QString id, fileName, localPath, folder, savePath, errorString;
        qint64 bytesTotal{0}, bytesTransferred{0};
        int status{Pending};
        QNetworkReply* reply{nullptr};
    };

    QNetworkAccessManager m_nam;
    QList<Task> m_tasks;
    QString m_baseUrl{"http://localhost:8080"};
    QString m_user, m_pass;

    QNetworkRequest makeRequest(const QUrl& url) const;
    int taskIndex(const QString& id) const;
};
