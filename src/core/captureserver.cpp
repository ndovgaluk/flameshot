// SPDX-License-Identifier: GPL-3.0-or-later

#include "captureserver.h"
#include "capturerequest.h"
#include "flameshot.h"
#include "utils/abstractlogger.h"

#include <QApplication>
#include <QDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
#ifdef Q_OS_WIN
// Older SDK headers lack it (Windows 10 2004+).
constexpr DWORD EXCLUDE_FROM_CAPTURE = 0x11;

// Hides the capture UI from other apps' screen captures. QShowEvent comes
// before the native window is shown, so it is never visible to them.
class HiddenFromCapture : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show) {
            if (auto* widget = qobject_cast<CaptureWidget*>(watched)) {
                SetWindowDisplayAffinity(
                  reinterpret_cast<HWND>(widget->winId()),
                  EXCLUDE_FROM_CAPTURE);
            }
        }
        return false;
    }
};
#endif

constexpr char REQUEST_END = '\n';
constexpr char REPLY_TAKEN = '1';
constexpr char REPLY_NONE = '0';
// A path is short; a client that sends more is not speaking this protocol.
constexpr qint64 MAX_REQUEST = 4096;
}

void CaptureServer::start(QObject* parent)
{
    new CaptureServer(parent);
}

CaptureServer::CaptureServer(QObject* parent)
  : QObject(parent)
  , m_server(new QLocalServer(this))
{
    // Only this user's processes may ask for a capture.
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    // A crashed instance can leave the name behind on Unix; harmless elsewhere.
    QLocalServer::removeServer(QString::fromLatin1(NAME));
    if (!m_server->listen(QString::fromLatin1(NAME))) {
        AbstractLogger::warning()
          << "Capture server: " << m_server->errorString();
        return;
    }
    connect(m_server,
            &QLocalServer::newConnection,
            this,
            &CaptureServer::onConnection);
}

void CaptureServer::onConnection()
{
    while (QLocalSocket* socket = m_server->nextPendingConnection()) {
        connect(socket,
                &QLocalSocket::disconnected,
                socket,
                &QObject::deleteLater);
        connect(socket, &QLocalSocket::readyRead, this, [this, socket]() {
            onRequest(socket);
        });
    }
}

void CaptureServer::onRequest(QLocalSocket* socket)
{
    if (!socket->canReadLine()) {
        if (socket->bytesAvailable() > MAX_REQUEST) {
            socket->disconnectFromServer();
        }
        return;
    }
    // One request per connection: later bytes are ignored.
    disconnect(socket, &QLocalSocket::readyRead, this, nullptr);
    const QList<QByteArray> parts =
      socket->readLine(MAX_REQUEST).trimmed().split(OPTION_SEPARATOR);
    QString path = QString::fromUtf8(parts.first());
    const bool hidden = parts.contains(QByteArray(OPTION_HIDDEN));
    QPointer<QLocalSocket> client(socket);
    auto reply = [client](char answer) {
        if (client) {
            client->write(&answer, 1);
            client->flush();
            client->disconnectFromServer();
        }
    };
    if (path.isEmpty() || !QDir::isAbsolutePath(path)) {
        reply(REPLY_NONE);
        return;
    }

    // Flameshot shows one capture at a time, so the next taken/failed signal
    // answers this request; the context object drops both connections after.
    auto* done = new QObject(this);
    Flameshot* flameshot = Flameshot::instance();
    connect(flameshot, &Flameshot::captureTaken, done, [done, reply]() {
        reply(REPLY_TAKEN);
        done->deleteLater();
    });
    connect(flameshot, &Flameshot::captureFailed, done, [done, reply]() {
        reply(REPLY_NONE);
        done->deleteLater();
    });
    // The client went away (its app closed): nothing to answer.
    connect(socket, &QLocalSocket::disconnected, done, &QObject::deleteLater);
#ifdef Q_OS_WIN
    // Child of `done`: the filter goes when this request is answered.
    if (hidden) {
        qApp->installEventFilter(new HiddenFromCapture(done));
    }
#else
    Q_UNUSED(hidden)
#endif

    CaptureRequest req(CaptureRequest::GRAPHICAL_MODE, 0, path);
    req.addSaveTask(path);
    flameshot->requestCapture(req);
}
