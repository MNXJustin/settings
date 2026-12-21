// SPDX-License-Identifier: GPL-3.0-or-later
// Closing a message keeps the page able to show the next one: the close
// button must not replace what the page bound `open` (or `code`) to. Then
// "Your devices" on a PC with no Raye account, which used to say it had
// been signed out.
#include <KLocalizedContext>
#include <KLocalizedString>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QStandardPaths>
#include <QTest>

#include <functional>
#include <memory>

namespace {

QQuickItem *find(QQuickItem *root, const std::function<bool(QQuickItem *)> &wanted)
{
    if (!root)
        return nullptr;
    if (wanted(root))
        return root;
    const auto children = root->childItems();
    for (QQuickItem *child : children)
        if (QQuickItem *found = find(child, wanted))
            return found;
    return nullptr;
}

QQuickItem *ofType(QQuickItem *root, const char *type)
{
    return find(root, [type](QQuickItem *i) { return QByteArray(i->metaObject()->className()).startsWith(type); });
}

QQuickItem *closeButton(QQuickItem *bar)
{
    return find(bar, [](QQuickItem *i) { return i->metaObject()->indexOfSignal("clicked()") >= 0; });
}

} // namespace

class TestInfoBar : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QQuickView> view(const QUrl &url)
    {
        auto v = std::make_unique<QQuickView>();
        v->engine()->addImportPath(QStringLiteral(SOURCE_DIR "/tests/account"));
        v->engine()->rootContext()->setContextObject(new KLocalizedContext(v->engine()));
        v->setResizeMode(QQuickView::SizeRootObjectToView);
        v->resize(1000, 800);
        if (!url.isEmpty())
            v->setSource(url);
        return v;
    }

    std::unique_ptr<QQuickView> view(const QByteArray &body)
    {
        auto v = view(QUrl());
        auto *component = new QQmlComponent(v->engine(), v.get());
        component->setData("import QtQuick\nimport org.raye.settings\nimport org.raye.account\n" + body, QUrl(QStringLiteral("qrc:/test.qml")));
        QObject *root = component->create();
        if (!root) {
            qWarning("%s", qPrintable(component->errorString()));
            return nullptr;
        }
        v->setContent(QUrl(), component, root);
        v->show();
        return v;
    }

    static void close(QQuickItem *bar)
    {
        QQuickItem *button = closeButton(bar);
        QVERIFY(button);
        QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KLocalizedString::setApplicationDomain("raye-settings");
    }

    // The Desktop environment page: a first installation fails, the message
    // is closed, a second one fails. It has to be seen.
    void aSecondErrorShows()
    {
        auto v = view(QByteArray("Item { property string failure: ''\n"
                                 "InfoBar { width: 600; title: parent.failure; open: parent.failure !== ''; onClosed: parent.failure = '' } }"));
        QVERIFY(v);
        QQuickItem *root = v->rootObject();
        QQuickItem *bar = ofType(root, "InfoBar");
        QVERIFY(bar);
        QVERIFY(!bar->isVisible());
        for (const char *text : {"first", "second", "second"}) {
            root->setProperty("failure", QString::fromLatin1(text));
            QTRY_VERIFY(bar->isVisible() && bar->height() > 40);
            close(bar);
            QTRY_VERIFY(!bar->isVisible());
            QCOMPARE(root->property("failure").toString(), QString());
        }
    }

    // A page with nothing to reset: the message stays closed until what it
    // is about goes away and comes back.
    void closedStaysClosedWhileTheCauseLasts()
    {
        auto v = view(QByteArray("Item { property bool broken: true\nInfoBar { width: 600; title: 'x'; open: parent.broken } }"));
        QVERIFY(v);
        QQuickItem *bar = ofType(v->rootObject(), "InfoBar");
        QVERIFY(bar);
        QTRY_VERIFY(bar->isVisible());
        close(bar);
        QTRY_VERIFY(!bar->isVisible());
        v->rootObject()->setProperty("broken", false);
        QVERIFY(!bar->isVisible());
        v->rootObject()->setProperty("broken", true);
        QTRY_VERIFY(bar->isVisible() && bar->height() > 40);
    }

    // The account pages bind `code`; a different error is a new message
    void aNewAccountErrorShows()
    {
        auto v = view(QUrl());
        auto *component = new QQmlComponent(v->engine(), QUrl(QStringLiteral("qrc:/qt/qml/org/raye/settings/pages/accounts/AccountErrorBar.qml")), v.get());
        std::unique_ptr<QObject> holder;
        QQmlComponent box(v->engine());
        box.setData("import QtQuick\nItem { width: 600; height: 300; property string failure: ''; property Component bar\n"
                    "Loader { objectName: 'l'; width: 600; sourceComponent: parent.bar\n"
                    "onLoaded: item.code = Qt.binding(() => parent.failure) } }", QUrl(QStringLiteral("qrc:/box.qml")));
        QVERIFY2(component->isReady(), qPrintable(component->errorString()));
        holder.reset(box.createWithInitialProperties({{QStringLiteral("bar"), QVariant::fromValue(component)}}));
        QVERIFY2(holder, qPrintable(box.errorString()));
        auto *root = qobject_cast<QQuickItem *>(holder.get());
        root->setParentItem(v->contentItem());
        v->show();
        QQuickItem *bar = ofType(root, "AccountErrorBar");
        QVERIFY(bar);
        root->setProperty("failure", QStringLiteral("offline"));
        QTRY_VERIFY(bar->isVisible());
        close(bar);
        QTRY_VERIFY(!bar->isVisible());
        root->setProperty("failure", QStringLiteral("timeout"));
        QTRY_VERIFY(bar->isVisible() && bar->height() > 40);
        // cancelled says nothing
        root->setProperty("failure", QStringLiteral("cancelled"));
        QTRY_VERIFY(!bar->isVisible());
    }

    void yourDevicesWithoutAnAccount()
    {
        auto v = view(QUrl(QStringLiteral("qrc:/qt/qml/org/raye/settings/pages/accounts/YourDevicesPage.qml")));
        QCOMPARE(v->status(), QQuickView::Ready);
        v->show();
        auto *account = v->engine()->singletonInstance<QObject *>("org.raye.account", "RayeAccount");
        QVERIFY(account);
        QTest::qWait(50);
        // no error: nobody signed this PC out
        QCOMPARE(v->rootObject()->property("failure").toString(), QString());
        QCOMPARE(account->property("deviceCalls").toInt(), 0);
        const auto named = [&](const char *name) {
            return find(v->rootObject(), [name](QQuickItem *i) { return i->objectName() == QLatin1String(name); });
        };
        QQuickItem *signIn = named("signInFirst");
        QVERIFY(signIn && signIn->isVisible());
        QVERIFY(named("noDevices") && !named("noDevices")->isVisible());

        // signed in meanwhile: the list is read, once
        account->setProperty("signedIn", true);
        QTRY_COMPARE(account->property("deviceCalls").toInt(), 1);
        QVERIFY(!signIn->isVisible());
        QVERIFY(named("noDevices")->isVisible());
    }
};

QTEST_MAIN(TestInfoBar)
#include "test_infobar.moc"
