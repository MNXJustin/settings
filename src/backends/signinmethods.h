// SPDX-License-Identifier: GPL-3.0-or-later
// Accounts > Sign-in options: a PIN for the sign-in and lock screens, and
// the security questions that give a new PIN or password when one is
// forgotten.
//
// Both live with raye-signind, a root service behind
// /run/raye-signin/socket (data/signin): one JSON line in, one out. It
// knows who asks from the socket itself, so this page can only ever touch
// the signed-in person's own PIN and questions, and it always asks for the
// current password first. PINs and answers are hashed there; nothing is
// kept here.
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>

class SignInMethods : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // the service answered (false on a PC without it: the cards hide)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool hasPin READ hasPin NOTIFY changed)
    // ids of the chosen questions, empty when none
    Q_PROPERTY(QStringList questions READ questions NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    // "", "password", "length", "digits", "simple", "questions", "answers", "unavailable"
    Q_PROPERTY(QString error READ error NOTIFY changed)
    // [{id, text}] in the person's language (English or French)
    Q_PROPERTY(QVariantList catalog READ catalog CONSTANT)

public:
    // the service may take a while: argon2id, then chpasswd
    int timeout = 20000;

    explicit SignInMethods(QObject *parent = nullptr);
    // for the tests: another socket, user, catalog and language
    SignInMethods(const QString &socketPath, const QString &user, const QString &catalogPath,
                  const QString &language, QObject *parent = nullptr);

    bool available() const { return m_available; }
    bool hasPin() const { return m_hasPin; }
    QStringList questions() const { return m_questions; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    QVariantList catalog() const { return m_catalog; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setPin(const QString &password, const QString &pin);
    Q_INVOKABLE void removePin(const QString &password);
    Q_INVOKABLE void setQuestions(const QString &password, const QStringList &ids, const QStringList &answers);
    Q_INVOKABLE QString questionText(const QString &id) const;

    // the service's PIN rules, checked before asking it: "" when fine,
    // else "length", "digits", "simple" or "mismatch"
    Q_INVOKABLE static QString pinProblem(const QString &pin, const QString &confirm);
    static QVariantList readCatalog(const QString &path, const QString &language);

Q_SIGNALS:
    void changed();
    // a change went through: "set-pin", "clear-pin" or "set-questions"
    void done(const QString &op);

private:
    void send(const QJsonObject &request, const std::function<void(const QJsonObject &)> &then);

    QString m_socket;
    QString m_user;
    QVariantList m_catalog;
    bool m_available = false;
    bool m_hasPin = false;
    QStringList m_questions;
    bool m_busy = false;
    QString m_error;
};
