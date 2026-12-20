// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS (origem: Textus)
#include "singleinstance.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>

#include <unistd.h>

namespace {
constexpr int kMaxMessage = 1024 * 1024;
}

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent)
{
}

SingleInstance::~SingleInstance()
{
    if (m_server)
        m_server->close();
}

QString SingleInstance::socketPath()
{
    QString dir = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (dir.isEmpty() || !QDir(dir).exists())
        dir = QDir::tempPath();
    return dir + QStringLiteral("/ppdf-%1.socket").arg(::getuid());
}

bool SingleInstance::sendToRunning(const QStringList &files, int page)
{
    QLocalSocket socket;
    socket.connectToServer(socketPath());
    if (!socket.waitForConnected(1000))
        return false;
    QJsonObject msg;
    msg.insert(QStringLiteral("files"), QJsonArray::fromStringList(files));
    msg.insert(QStringLiteral("page"), page);
    socket.write(QJsonDocument(msg).toJson(QJsonDocument::Compact) + '\n');
    if (!socket.waitForBytesWritten(2000))
        return false;
    // Confirmação de recebimento
    QByteArray reply;
    while (!reply.contains('\n')) {
        if (!socket.waitForReadyRead(5000))
            return false;
        reply += socket.readAll();
    }
    return reply.startsWith("ok");
}

bool SingleInstance::listen()
{
    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    const QString path = socketPath();
    if (!m_server->listen(path)) {
        // Arquivo de soquete que sobrou de uma falha: ninguém respondeu, então pode apagar
        QLocalServer::removeServer(path);
        if (!m_server->listen(path))
            return false;
    }
    connect(m_server, &QLocalServer::newConnection, this, &SingleInstance::onConnection);
    return true;
}

void SingleInstance::onConnection()
{
    while (QLocalSocket *socket = m_server->nextPendingConnection()) {
        auto buffer = std::make_shared<QByteArray>();
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QLocalSocket::readyRead, this, [this, socket, buffer] {
            *buffer += socket->readAll();
            if (buffer->size() > kMaxMessage) {
                socket->abort();
                return;
            }
            const int nl = buffer->indexOf('\n');
            if (nl < 0)
                return;
            const QJsonObject msg = QJsonDocument::fromJson(buffer->left(nl)).object();
            buffer->clear();
            QStringList files;
            const QJsonArray arr = msg.value(QStringLiteral("files")).toArray();
            for (const QJsonValue &v : arr)
                if (v.isString() && QDir::isAbsolutePath(v.toString()))
                    files << v.toString();
            const int page = msg.value(QStringLiteral("page")).toInt(-1);
            socket->write("ok\n");
            socket->flush();
            socket->disconnectFromServer();
            emit filesRequested(files, page);
        });
    }
}
