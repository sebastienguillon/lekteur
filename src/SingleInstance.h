#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QLocalServer;

// Ensures a single running Lekteur instance per user session (unless --new-window is passed).
// Secondary invocations forward their file paths over a local socket and exit immediately.
class SingleInstance : public QObject {
    Q_OBJECT

public:
    explicit SingleInstance(QString serverName = defaultServerName(), QObject *parent = nullptr);
    ~SingleInstance() override;

    SingleInstance(const SingleInstance &) = delete;
    SingleInstance &operator=(const SingleInstance &) = delete;

    static QString defaultServerName();

    QString serverName() const { return serverName_; }
    bool isListening() const;

    // Attempts to forward paths/activation to an already-running primary instance.
    // Returns true if a running instance accepted the handoff.
    bool trySendToRunningInstance(const QStringList &paths, bool append = false, int timeoutMs = 250) const;

    // Starts listening as the primary instance (recovering cleanly from stale sockets).
    bool startListening();

signals:
    void activationRequested(const QStringList &paths, bool append);

private slots:
    void onNewConnection();

private:
    QString serverName_;
    QLocalServer *server_ = nullptr;
};
