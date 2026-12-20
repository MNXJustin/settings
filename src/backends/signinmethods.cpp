// SPDX-License-Identifier: GPL-3.0-or-later
#include "signinmethods.h"
#include "../signin/signinclient.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>

#include <pwd.h>
#include <unistd.h>

namespace
{
QString loginName()
{
    const passwd *pw = getpwuid(getuid());
    return pw ? QString::fromLocal8Bit(pw->pw_name) : QString();
}
}

SignInMethods::SignInMethods(QObject *parent)
    : SignInMethods(SignInClient::defaultSocket, loginName(), SignInClient::defaultCatalog,
                    SignInClient::personLanguage(), parent)
{
}

SignInMethods::SignInMethods(const QString &socketPath, const QString &user, const QString &catalogPath,
                             const QString &language, QObject *parent)
    : QObject(parent)
    , m_socket(socketPath)
    , m_user(user)
    , m_catalog(readCatalog(catalogPath, language))
{
    refresh();
}

QVariantList SignInMethods::readCatalog(const QString &path, const QString &language)
{
    return SignInClient::readCatalog(path, language);
}

QString SignInMethods::questionText(const QString &id) const
{
    return SignInClient::textOf(m_catalog, id);
}

QString SignInMethods::pinProblem(const QString &pin, const QString &confirm)
{
    if (pin.size() < 4 || pin.size() > 12)
        return QStringLiteral("length");
    for (const QChar c : pin) {
        if (c < QLatin1Char('0') || c > QLatin1Char('9'))
            return QStringLiteral("digits");
    }
    QList<int> steps;
    for (int i = 1; i < pin.size(); ++i)
        steps.append(pin.at(i).unicode() - pin.at(i - 1).unicode());
    for (int step : {0, 1, -1}) {
        if (std::all_of(steps.cbegin(), steps.cend(), [step](int s) { return s == step; }))
            return QStringLiteral("simple");
    }
    if (pin != confirm)
        return QStringLiteral("mismatch");
    return QString();
}

void SignInMethods::send(const QJsonObject &request, const std::function<void(const QJsonObject &)> &then)
{
    m_busy = true;
    Q_EMIT changed();
    QJsonObject full = request;
    full.insert(QStringLiteral("user"), m_user);
    SignInClient::request(this, m_socket, full, timeout, [this, then](const QJsonObject &answer) {
        m_busy = false;
        then(answer);
        Q_EMIT changed();
    });
}

void SignInMethods::refresh()
{
    send({{QStringLiteral("op"), QStringLiteral("status")}}, [this](const QJsonObject &a) {
        m_available = a.value(QLatin1String("ok")).toBool();
        m_hasPin = m_available && a.value(QLatin1String("pin")).toBool();
        m_questions.clear();
        for (const QJsonValue &id : a.value(QLatin1String("questions")).toArray())
            m_questions.append(id.toString());
    });
}

static void afterChange(SignInMethods *self, QString &error, const QJsonObject &a, const QString &op)
{
    if (a.value(QLatin1String("ok")).toBool()) {
        error.clear();
        Q_EMIT self->done(op);
        self->refresh();
        return;
    }
    const QString said = a.value(QLatin1String("error")).toString();
    error = said.isEmpty() ? QStringLiteral("unavailable") : said;
}

void SignInMethods::setPin(const QString &password, const QString &pin)
{
    send({{QStringLiteral("op"), QStringLiteral("set-pin")}, {QStringLiteral("password"), password}, {QStringLiteral("pin"), pin}},
         [this](const QJsonObject &a) { afterChange(this, m_error, a, QStringLiteral("set-pin")); });
}

void SignInMethods::removePin(const QString &password)
{
    send({{QStringLiteral("op"), QStringLiteral("clear-pin")}, {QStringLiteral("password"), password}},
         [this](const QJsonObject &a) { afterChange(this, m_error, a, QStringLiteral("clear-pin")); });
}

void SignInMethods::setQuestions(const QString &password, const QStringList &ids, const QStringList &answers)
{
    send({{QStringLiteral("op"), QStringLiteral("set-questions")},
          {QStringLiteral("password"), password},
          {QStringLiteral("ids"), QJsonArray::fromStringList(ids)},
          {QStringLiteral("answers"), QJsonArray::fromStringList(answers)}},
         [this](const QJsonObject &a) { afterChange(this, m_error, a, QStringLiteral("set-questions")); });
}
