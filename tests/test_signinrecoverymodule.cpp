// SPDX-License-Identifier: GPL-3.0-or-later
// The sign-in and lock screens load org.raye.signin.recovery by import
// path only (raye-theme's RecoveryBackend.qml). The module must therefore
// be a plugin Qt can load from its folder: a static archive there would
// leave the screens without "I forgot my PIN / password" and say nothing.
#include <QDir>
#include <QFileInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>

class TestSignInRecoveryModule : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void theModuleFolderHoldsALoadablePlugin()
    {
        const QDir dir(QStringLiteral(BUILD_DIR "/qml/org/raye/signin/recovery"));
        QVERIFY2(dir.exists(QStringLiteral("qmldir")), "no qmldir");
        QVERIFY2(dir.entryList({QStringLiteral("*.a")}, QDir::Files).isEmpty(), "a static archive cannot be loaded by import");
        QVERIFY2(!dir.entryList({QStringLiteral("*.so")}, QDir::Files).isEmpty(), "no shared plugin next to the qmldir");
    }

    void theScreensCanImportIt()
    {
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(BUILD_DIR "/qml"));
        QQmlComponent component(&engine);
        component.setData("import org.raye.signin.recovery\nSignInRecovery { user: \"\" }", QUrl());
        QScopedPointer<QObject> made(component.create());
        QVERIFY2(made, qPrintable(component.errorString()));
        QCOMPARE(made->property("available").toBool(), false);
    }
};

QTEST_MAIN(TestSignInRecoveryModule)
#include "test_signinrecoverymodule.moc"
