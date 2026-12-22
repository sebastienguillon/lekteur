#include "SingleInstance.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <memory>

namespace {
constexpr qint64 kMaxMessageBytes = 1024 * 1024;
} // namespace

SingleInstance::SingleInstance(QString serverName, QObject *parent)
    : QObject(parent),
      serverName_(std::move(serverName)) {}

SingleInstance::~SingleInstance() {
    if (server_) {
        server_->close();
    }
}

QString SingleInstance::defaultServerName() {
    QString user = qEnvironmentVariable("USER");
    if (user.isEmpty()) {
        user = qEnvironmentVariable("USERNAME");
    }
    user.remove(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")));
    if (user.isEmpty()) {
        user = QStringLiteral("default");
    }
    return QStringLiteral("lekteur-ipc-%1").arg(user);
}

bool SingleInstance::isListening() const {
    return server_ && server_->isListening();
}

bool SingleInstance::trySendToRunningInstance(const QStringList &paths, bool append, int timeoutMs) const {
    QLocalSocket socket;
    socket.connectToServer(serverName_, QIODevice::ReadWrite);
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }

    QJsonArray arr;
    for (const QString &p : paths) {
        arr.append(p);
    }
    QJsonObject payload;
    payload.insert(QStringLiteral("paths"), arr);
    payload.insert(QStringLiteral("append"), append);

    QByteArray bytes = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    bytes.append('\n');

    socket.write(bytes);
    if (!socket.waitForBytesWritten(timeoutMs)) {
        return false;
    }
    // Wait briefly for primary instance acknowledgment so we don't drop the socket mid-read.
    socket.waitForReadyRead(timeoutMs);
    socket.disconnectFromServer();
    return true;
}

bool SingleInstance::startListening() {
    if (isListening()) {
        return true;
    }
    if (!server_) {
        server_ = new QLocalServer(this);
        server_->setSocketOptions(QLocalServer::UserAccessOption);
        connect(server_, &QLocalServer::newConnection, this, &SingleInstance::onNewConnection);
    }

    if (server_->listen(serverName_)) {
        return true;
    }

    // Recover from a stale socket file left by an unclean crash.
    QLocalServer::removeServer(serverName_);
    return server_->listen(serverName_);
}

void SingleInstance::onNewConnection() {
    while (server_ && server_->hasPendingConnections()) {
        QLocalSocket *socket = server_->nextPendingConnection();
        if (!socket) {
            continue;
        }

        auto buffer = std::make_shared<QByteArray>();
        auto processed = std::make_shared<bool>(false);

        auto handleBuffer = [this, socket, buffer, processed]() {
            if (*processed) {
                return;
            }
            const int newlineIdx = buffer->indexOf('\n');
            if (newlineIdx < 0 && socket->state() == QLocalSocket::ConnectedState) {
                return;
            }
            *processed = true;

            const QByteArray raw = newlineIdx >= 0 ? buffer->left(newlineIdx) : *buffer;
            const QJsonDocument doc = QJsonDocument::fromJson(raw);
            if (doc.isObject()) {
                const QJsonObject obj = doc.object();
                QStringList paths;
                const QJsonArray arr = obj.value(QStringLiteral("paths")).toArray();
                paths.reserve(arr.size());
                for (const QJsonValue &v : arr) {
                    const QString s = v.toString();
                    if (!s.isEmpty()) {
                        paths.push_back(s);
                    }
                }
                const bool append = obj.value(QStringLiteral("append")).toBool(false);
                emit activationRequested(paths, append);
            }

            if (socket->state() == QLocalSocket::ConnectedState) {
                socket->write("OK\n");
                socket->flush();
                socket->disconnectFromServer();
            }
        };

        connect(socket, &QLocalSocket::readyRead, this, [socket, buffer, handleBuffer]() {
            if (buffer->size() < kMaxMessageBytes) {
                buffer->append(socket->read(kMaxMessageBytes - buffer->size()));
            }
            handleBuffer();
        });
        connect(socket, &QLocalSocket::disconnected, this, [socket, handleBuffer]() {
            handleBuffer();
            socket->deleteLater();
        });
    }
}
