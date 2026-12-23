#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QLockFile>
#include <QMessageBox>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>

#include <KAboutData>
#include <KLocalizedString>
#if defined(JOTPAD_HAS_KLOCALIZATION)
#include <KLocalizedQmlContext>
#else
#include <KLocalizedContext>
#endif

#include "notemodel.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Must happen before any i18n() call, otherwise the strings passed to the
    // KAboutData constructor below are translated without a domain and are
    // silently emitted untranslated.
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("jotpad"));

    KAboutData aboutData(
        QStringLiteral("jotpad"),
        i18n("JotPad"),
        QStringLiteral(JOTPAD_VERSION_STRING),
        i18n("A tabbed temporary notes application"),
        KAboutLicense::GPL_V3,
        i18n("© 2026")
    );
    KAboutData::setApplicationData(aboutData);
    // Associates running windows (Wayland app-id / X11 WM_CLASS) with
    // jotpad.desktop so GNOME and KDE show the correct icon in
    // task managers/docks instead of a generic one.
    app.setDesktopFileName(QStringLiteral("jotpad"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("jotpad")));

    const bool devMode = qEnvironmentVariable("JOTPAD_DEV") == QStringLiteral("1");
    const QString configName = devMode ? QStringLiteral("jotpadrc-dev") : QStringLiteral("jotpadrc");
    const QString configPath = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (configPath.isEmpty() || !QDir().mkpath(configPath)) {
        QMessageBox::critical(nullptr, i18n("JotPad"), i18n("JotPad could not access its configuration directory:\n%1", configPath));
        return 1;
    }

    // Keep development and production instances independent. Do not use KConfig's
    // own <configName>.lock file, which is only held while writing changes.
    QLockFile instanceLock(configPath + QLatin1Char('/') + configName + QStringLiteral(".instance.lock"));
    // Instances can run for days, so only process checks should determine staleness.
    instanceLock.setStaleLockTime(0);
    if (!instanceLock.tryLock()) {
        if (instanceLock.error() == QLockFile::LockFailedError) {
            QMessageBox::information(nullptr, i18n("JotPad"), i18n("JotPad is already running."));
            return 0;
        }
        QMessageBox::critical(nullptr, i18n("JotPad"), i18n("JotPad could not access its configuration directory:\n%1", configPath));
        return 1;
    }

    NoteModel noteModel(configName);
    noteModel.loadFromConfig();

    // If no notes were saved, start with one empty note
    if (noteModel.count() == 0) {
        noteModel.addNote();
    }

    QQmlApplicationEngine engine;
    // Make i18n() available in QML
#if defined(JOTPAD_HAS_KLOCALIZATION)
    KLocalization::setupLocalizedContext(&engine);
#else
    engine.rootContext()->setContextObject(new KLocalizedContext(&engine));
#endif
    engine.rootContext()->setContextProperty(QStringLiteral("noteModel"), &noteModel);

    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/JotPad/Main.qml")));

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &noteModel, [&noteModel]() {
        noteModel.saveToConfig();
    });

    return app.exec();
}
