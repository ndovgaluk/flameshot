// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>

class QLocalServer;
class QLocalSocket;

// A local socket (on Windows the named pipe \\.\pipe\flameshot-capture) on which
// the running Flameshot takes an area capture for another app, without the
// start-up of a `flameshot gui -p {file}` process (TDK-863).
//
// Protocol, one request per connection: the client writes the absolute path of
// the file to save, UTF-8, optionally followed by options each after a TAB,
// ending with '\n'. The capture UI opens; the server answers one byte, '1' when
// the capture was saved to that path (Flameshot may change its extension), '0'
// when it was cancelled or failed, then closes.
//
// Options: "hidden" keeps the capture UI out of other apps' screen captures
// (screen share, recording; WDA_EXCLUDEFROMCAPTURE, Windows only).
class CaptureServer : public QObject
{
    Q_OBJECT
public:
    static constexpr const char* NAME = "flameshot-capture";
    static constexpr char OPTION_SEPARATOR = '\t';
    static constexpr const char* OPTION_HIDDEN = "hidden";
    static void start(QObject* parent);

private:
    explicit CaptureServer(QObject* parent);
    void onConnection();
    void onRequest(QLocalSocket* socket);

    QLocalServer* m_server;
};
