#include "TransferManager.h"
#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QUuid>
#include <QVariantMap>

TransferManager::TransferManager(QObject* parent) : QObject(parent) {}

QNetworkRequest TransferManager::makeRequest(const QUrl& url) const {
    QNetworkRequest req(url);
    if (!m_user.isEmpty())
        req.setRawHeader("Authorization",
            "Basic " + (m_user + ":" + m_pass).toUtf8().toBase64());
    return req;
}

int TransferManager::taskIndex(const QString& id) const {
    for (int i = 0; i < m_tasks.size(); i++)
        if (m_tasks[i].id == id) return i;
    return -1;
}

QVariantList TransferManager::tasks() const {
    QVariantList result;
    for (const auto& t : m_tasks)
        result.append(QVariantMap{
            {"id", t.id}, {"fileName", t.fileName}, {"localPath", t.localPath},
            {"bytesTotal", t.bytesTotal}, {"bytesTransferred", t.bytesTransferred},
            {"status", t.status}, {"errorString", t.errorString}
        });
    return result;
}

QString TransferManager::startDownload(const QString& folder, const QString& localPath,
                                        const QString& fileName, const QString& savePath) {
    Task task;
    task.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    task.fileName = fileName;
    task.localPath = localPath;
    task.folder = folder;
    task.savePath = savePath;
    task.status = Running;

    QString url = m_baseUrl + "/download?folder=" + folder + "&path=" + localPath;
    auto* reply = m_nam.get(makeRequest(QUrl(url)));
    auto* file = new QFile(savePath, reply);
    if (!file->open(QIODevice::WriteOnly)) {
        reply->abort();
        reply->deleteLater();
        task.status = Failed;
        task.errorString = "Cannot write to: " + savePath;
        m_tasks.append(task);
        emit tasksChanged();
        return task.id;
    }

    task.reply = reply;
    m_tasks.append(task);
    emit tasksChanged();
    const QString id = task.id;

    connect(reply, &QNetworkReply::downloadProgress, this,
            [this, id](qint64 recv, qint64 total) {
        int i = taskIndex(id);
        if (i < 0) return;
        m_tasks[i].bytesTransferred = recv;
        m_tasks[i].bytesTotal = total;
        emit tasksChanged();
    });
    connect(reply, &QNetworkReply::readyRead, this, [reply, file]() {
        file->write(reply->readAll());
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, id]() {
        file->close();
        int i = taskIndex(id);
        if (i >= 0) {
            m_tasks[i].status = (reply->error() == QNetworkReply::NoError) ? Done : Failed;
            if (m_tasks[i].status == Failed)
                m_tasks[i].errorString = reply->errorString();
            m_tasks[i].reply = nullptr;
        }
        reply->deleteLater();
        emit tasksChanged();
    });

    return id;
}

void TransferManager::startUpload(const QString& folder, const QString& localFilePath) {
    Task task;
    task.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    task.fileName = QFileInfo(localFilePath).fileName();
    task.localPath = folder + "/" + task.fileName;
    task.folder = folder;
    task.status = Running;

    auto* multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    auto* file = new QFile(localFilePath, multi);
    if (!file->open(QIODevice::ReadOnly)) {
        delete multi;
        task.status = Failed;
        task.errorString = "Cannot open: " + localFilePath;
        m_tasks.append(task);
        emit tasksChanged();
        return;
    }
    task.bytesTotal = file->size();

    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
        QString("form-data; name=\"file\"; filename=\"%1\"").arg(task.fileName));
    part.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    part.setBodyDevice(file);
    multi->append(part);

    QString url = m_baseUrl + "/upload?folder=" + folder;
    auto* reply = m_nam.post(makeRequest(QUrl(url)), multi);
    multi->setParent(reply);
    task.reply = reply;
    m_tasks.append(task);
    emit tasksChanged();
    const QString id = task.id;

    connect(reply, &QNetworkReply::uploadProgress, this,
            [this, id](qint64 sent, qint64 total) {
        int i = taskIndex(id);
        if (i < 0) return;
        m_tasks[i].bytesTransferred = sent;
        m_tasks[i].bytesTotal = total;
        emit tasksChanged();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, id]() {
        int i = taskIndex(id);
        if (i >= 0) {
            m_tasks[i].status = (reply->error() == QNetworkReply::NoError) ? Done : Failed;
            if (m_tasks[i].status == Failed)
                m_tasks[i].errorString = reply->errorString();
            m_tasks[i].reply = nullptr;
        }
        reply->deleteLater();
        emit tasksChanged();
    });
}

void TransferManager::cancelTask(const QString& id) {
    int i = taskIndex(id);
    if (i >= 0 && m_tasks[i].reply)
        m_tasks[i].reply->abort();
}

void TransferManager::clearCompleted() {
    m_tasks.erase(
        std::remove_if(m_tasks.begin(), m_tasks.end(),
            [](const Task& t) { return t.status == Done || t.status == Failed; }),
        m_tasks.end());
    emit tasksChanged();
}
