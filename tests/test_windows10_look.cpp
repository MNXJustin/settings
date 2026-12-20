// SPDX-License-Identifier: GPL-3.0-or-later
// The Windows 10 look of Settings: Theme follows rayeshellrc
// [Appearance] Look (the switch the shell and every Raye app read), and
// in that look the corners are square, the launch screen tiles are flat,
// the pane marks its chosen row with a square bar, and About has its own
// small "About Raye Linux" box with Raye's words only.
#include <KLocalizedContext>
#include <KLocalizedString>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

namespace {

QList<QQuickItem *> itemsUnder(QQuickItem *root)
{
    QList<QQuickItem *> items;
    if (!root)
        return items;
    const auto children = root->childItems();
    for (QQuickItem *child : children) {
        items << child;
        items << itemsUnder(child);
    }
    return items;
}

QQuickItem *named(QQuickItem *root, const QString &name)
{
    const auto items = itemsUnder(root);
    for (QQuickItem *item : items) {
        if (item->objectName() == name)
            return item;
    }
    return nullptr;
}

QColor color(QObject *object, const char *name)
{
    return object->property(name).value<QColor>();
}

QColor borderColor(QObject *rectangle)
{
    return rectangle->property("border").value<QObject *>()->property("color").value<QColor>();
}

} // namespace

class TestWindows10Look : public QObject
{
    Q_OBJECT

    QQmlEngine *m_engine = nullptr;
    QObject *m_theme = nullptr;
    std::unique_ptr<QQuickView> m_view;

    QQuickItem *show(const QByteArray &qml)
    {
        m_view = std::make_unique<QQuickView>(m_engine, nullptr);
        m_view->resize(900, 700);
        auto *component = new QQmlComponent(m_engine, m_view.get());
        component->setData("import QtQuick\nimport org.raye.settings\n" + qml,
                           QUrl::fromLocalFile(QStringLiteral(SOURCE_DIR "/tests/look.qml")));
        auto *root = qobject_cast<QQuickItem *>(component->create());
        if (!root) {
            qWarning() << component->errors();
            return nullptr;
        }
        m_view->setContent(QUrl(), component, root);
        m_view->show();
        if (!QTest::qWaitForWindowExposed(m_view.get()))
            return nullptr;
        settle();
        return root;
    }

    void settle()
    {
        for (int i = 0; i < 5; ++i) {
            QCoreApplication::processEvents();
            QTest::qWait(10);
        }
    }

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setApplicationDomain("raye-settings");
        m_engine = new QQmlEngine(this);
        m_engine->rootContext()->setContextObject(new KLocalizedContext(m_engine));
        m_theme = m_engine->singletonInstance<QObject *>("org.raye.settings", "Theme");
        QVERIFY(m_theme);
        m_theme->setProperty("motionFactor", 0);
    }

    void cleanup()
    {
        m_view.reset();
        m_theme->setProperty("forceLook", QString());
    }

    // main() wrote Look=10 (an alias the shell reads too) in rayeshellrc
    void followsRayeshellrc()
    {
        QCOMPARE(m_theme->property("look").toString(), QStringLiteral("windows10"));
        QVERIFY(m_theme->property("windows10").toBool());
        QCOMPARE(m_theme->property("radiusControl").toReal(), 0.0);
        QCOMPARE(m_theme->property("radiusOverlay").toReal(), 0.0);
        QCOMPARE(m_theme->property("radiusSmall").toReal(), 0.0);
    }

    void windows11KeepsTheRoundCorners()
    {
        m_theme->setProperty("forceLook", QStringLiteral("windows11"));
        QVERIFY(!m_theme->property("windows10").toBool());
        QCOMPARE(m_theme->property("radiusControl").toReal(), 6.0);
        QCOMPARE(m_theme->property("radiusOverlay").toReal(), 8.0);
        m_theme->setProperty("forceLook", QStringLiteral("aqua"));
        QCOMPARE(m_theme->property("look").toString(), QStringLiteral("windows11"));
    }

    void tilesAreFlatInWindows10()
    {
        QQuickItem *root = show("Item { width: 400; height: 220\n"
                                " Tile { objectName: \"rest\"; x: 80; y: 10; hoverEnabled: false; title: \"System\"; width: 300; height: 80 }\n"
                                " Tile { objectName: \"hover\"; x: 80; y: 110; title: \"Apps\"; previewState: \"hover\"; width: 300; height: 80 } }");
        QVERIFY(root);
        QQuickItem *rest = named(named(root, QStringLiteral("rest")), QStringLiteral("tileFill"));
        QQuickItem *hover = named(named(root, QStringLiteral("hover")), QStringLiteral("tileFill"));
        QVERIFY(rest && hover);
        // nothing drawn at rest, an outline under the pointer, square
        QCOMPARE(color(rest, "color").alpha(), 0);
        QCOMPARE(borderColor(rest).alpha(), 0);
        QVERIFY(borderColor(hover).alpha() > 0);
        QCOMPARE(rest->property("radius").toReal(), 0.0);
        QVERIFY(named(root, QStringLiteral("hover"))->property("flat").toBool());

        // the Windows 11 tile is a card again
        m_theme->setProperty("forceLook", QStringLiteral("windows11"));
        settle();
        QVERIFY(color(rest, "color").alpha() > 0);
        QCOMPARE(rest->property("radius").toReal(), 8.0);
    }

    void pillIsASquareBarInWindows10()
    {
        QQuickItem *root = show("Item { width: 100; height: 100; AccentPill {} }");
        QVERIFY(root);
        QQuickItem *fill = named(root, QStringLiteral("pillFill"));
        QVERIFY(fill);
        QCOMPARE(fill->property("radius").toReal(), 0.0);
        m_theme->setProperty("forceLook", QStringLiteral("windows11"));
        settle();
        QVERIFY(fill->property("radius").toReal() > 0);
    }

    // every row of a page is flat in the Windows 10 look, as those pages were
    void cardsAreFlatInWindows10()
    {
        QQuickItem *root = show("Item { width: 600; height: 200\n"
                                " Card { objectName: \"card\"; x: 80; y: 20; width: 480; hoverEnabled: false; title: \"Background\" } }");
        QVERIFY(root);
        QQuickItem *fill = named(named(root, QStringLiteral("card")), QStringLiteral("cardFill"));
        QVERIFY(fill);
        QCOMPARE(color(fill, "color").alpha(), 0);
        QCOMPARE(fill->property("border").value<QObject *>()->property("width").toReal(), 0.0);
        m_theme->setProperty("forceLook", QStringLiteral("windows11"));
        settle();
        QVERIFY(color(fill, "color").alpha() > 0);
        QCOMPARE(fill->property("border").value<QObject *>()->property("width").toReal(), 1.0);
    }

    // the volume mixer of the Windows 10 look: a column with a vertical slider
    void mixerColumnStandsUp()
    {
        QQuickItem *root = show("Item { width: 300; height: 400\n"
                                " MixerColumn { objectName: \"col\"; title: \"Music\"; volume: 40 } }");
        QVERIFY(root);
        QQuickItem *slider = named(root, QStringLiteral("mixerSlider"));
        QVERIFY(slider);
        QCOMPARE(slider->property("orientation").toInt(), int(Qt::Vertical));
        QCOMPARE(slider->property("value").toReal(), 40.0);
        QVERIFY(slider->height() > slider->width());
    }

    void aboutRayeBox()
    {
        QQuickItem *root = show("Item { width: 900; height: 700\n"
                                " AboutRayeDialog { objectName: \"box\"; device: ({ version: \"2.5\", edition: \"Raye Linux\", kernelRelease: \"7.3.0-raye\" }) } }");
        QVERIFY(root);
        QObject *box = root->findChild<QObject *>(QStringLiteral("box"));
        QVERIFY(box);
        QMetaObject::invokeMethod(box, "open");
        QTRY_VERIFY(box->property("opened").toBool());
        auto *body = box->property("contentItem").value<QQuickItem *>();
        QVERIFY(body);
        QQuickItem *name = named(body, QStringLiteral("aboutRayeName"));
        QVERIFY(name);
        QCOMPARE(name->property("text").toString(), QStringLiteral("Raye Linux"));
        QCOMPARE(named(body, QStringLiteral("aboutRayeLine0"))->property("text").toString(), QStringLiteral("Version 2.5"));
        QCOMPARE(named(body, QStringLiteral("aboutRayeLine2"))->property("text").toString(), QStringLiteral("Kernel 7.3.0-raye"));
        // clean-room: Raye's own words only
        const auto items = itemsUnder(body);
        for (QQuickItem *item : items) {
            const QString text = item->property("text").toString();
            QVERIFY2(!text.contains(QLatin1String("Windows")) && !text.contains(QLatin1String("Microsoft")),
                     qPrintable(text));
        }
        QCOMPARE(box->property("closeText").toString(), QStringLiteral("OK"));
        // the Raye logo, not an app's icon
        QQuickItem *logo = named(body, QStringLiteral("aboutRayeLogo"));
        QVERIFY(logo);
        QCOMPARE(logo->property("source").toString(), QStringLiteral("raye-eye"));
    }
};

int main(int argc, char **argv)
{
    // a home of its own, with the choice the first-run window or Settings
    // would have written
    QTemporaryDir config;
    if (!config.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(config.path()));
    QFile shellrc(QDir(config.path()).filePath(QStringLiteral("rayeshellrc")));
    if (!shellrc.open(QIODevice::WriteOnly) || shellrc.write("[Appearance]\nLook=10\n") < 0)
        return 1;
    shellrc.close();
    QGuiApplication app(argc, argv);
    TestWindows10Look test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_windows10_look.moc"
