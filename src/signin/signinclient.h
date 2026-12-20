// SPDX-License-Identifier: GPL-3.0-or-later
// One request to raye-signind (/run/raye-signin/socket): a JSON line out,
// a JSON line back. Shared by Settings' sign-in options and the sign-in and
// lock screens' recovery module (org.raye.signin.recovery).
#pragma once

#include <QJsonObject>
#include <QString>
#include <QVariantList>

#include <functional>

class QObject;

namespace SignInClient
{
inline const QString defaultSocket = QStringLiteral("/run/raye-signin/socket");
inline const QString defaultCatalog = QStringLiteral("/usr/libexec/raye-signin/questions.json");

// `then` runs once, in the owner's thread: with the service's answer, or
// {"ok": false, "error": "unavailable"} when it cannot be reached or says
// nothing within `timeoutMs`. Nothing runs if `owner` is gone by then.
void request(QObject *owner, const QString &socketPath, const QJsonObject &request, int timeoutMs,
             const std::function<void(const QJsonObject &)> &then);

// [{id, text}] in English, or French when `language` starts with "fr"
QVariantList readCatalog(const QString &path, const QString &language);
QString textOf(const QVariantList &catalog, const QString &id);
// LANGUAGE, else the locale
QString personLanguage();
}
