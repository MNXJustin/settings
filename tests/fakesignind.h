// SPDX-License-Identifier: GPL-3.0-or-later
// A stand-in for raye-signind on a private socket: records each request
// and answers with `answer`, or says nothing when `silent`.
#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>

#include <functional>

class FakeService : public QObject
{
public:
    QLocalServer server;
    QList<QJsonObject> asked;
    std::function<QJsonObject(const QJsonObject &)> answer;
    bool silent = false;

    explicit FakeService(const QString &path)
    {
        server.listen(path);
        connect(&server, &QLocalServer::newConnection, this, [this] {
            QLocalSocket *c = server.nextPendingConnection();
            connect(c, &QLocalSocket::readyRead, c, [this, c] {
                if (!c->canReadLine())
                    return;
                const QJsonObject req = QJsonDocument::fromJson(c->readLine()).object();
                asked.append(req);
                if (!silent)
                    c->write(QJsonDocument(answer(req)).toJson(QJsonDocument::Compact) + '\n');
            });
        });
    }
};
