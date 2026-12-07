#include "AppController.h"
#include "SchemeHandler.h"

#include "app/LibraryModel.h"
#include "app/ReaderSession.h"
#include "reader/ContentRegistry.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWebEngineProfile>
#include <QQuickWindow>
#include <QTimer>
#include <QtWebEngineQuick>

using namespace yomu;

namespace {

bool hasQmlModule(const QQmlEngine &engine, const QString &relativePath)
{
    for (const QString &path : engine.importPathList()) {
        if (QFile::exists(path + QLatin1Char('/') + relativePath + QStringLiteral("/qmldir")))
            return true;
    }
    return false;
}

void chooseStyle(const QQmlEngine &engine)
{
    if (qEnvironmentVariableIsSet("QT_QUICK_CONTROLS_STYLE"))
        return;
    const bool kde = qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(QLatin1String("KDE"), Qt::CaseInsensitive);
    // Native Breeze controls on Plasma when the KDE style is installed; Fusion elsewhere
    // (it follows our palette, so light/dark themes look right on GNOME too).
    if (kde && hasQmlModule(engine, QStringLiteral("org/kde/desktop")))
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    else
        QQuickStyle::setStyle(QStringLiteral("Fusion"));
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("yomu"));
    QCoreApplication::setApplicationName(QStringLiteral("yomu"));
    QCoreApplication::setApplicationVersion(QStringLiteral(YOMU_VERSION));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Yomu"));
    QGuiApplication::setDesktopFileName(QStringLiteral(YOMU_APP_ID));

    // Order matters: scheme registration and WebEngine init precede the app object.
    SchemeHandler::registerScheme();
    QtWebEngineQuick::initialize();

    QGuiApplication app(argc, argv);
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral(YOMU_APP_ID), QIcon(QStringLiteral(":/icons/app.svg"))));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Yomu — EPUB reader"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption dataDirOption(QStringLiteral("data-dir"), QStringLiteral("Use <dir> for the library."), QStringLiteral("dir"));
    parser.addOption(dataDirOption);
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("EPUB files to import."), QStringLiteral("[files...]"));
    parser.process(app);

    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    chooseStyle(engine);

    AppController controller;
    if (!controller.initialize(&engine, parser.value(dataDirOption)))
        return 1;

    auto *scheme = new SchemeHandler(&app);
    QQuickWebEngineProfile::defaultProfile()->installUrlSchemeHandler(ContentRegistry::scheme().toLatin1(), scheme);

    qmlRegisterSingletonInstance("Yomu.Core", 1, 0, "App", &controller);
    qmlRegisterType<ReaderSession>("Yomu.Core", 1, 0, "ReaderSession");
    qmlRegisterType<LibraryProxyModel>("Yomu.Core", 1, 0, "LibraryProxyModel");
    qmlRegisterUncreatableType<LibraryModel>("Yomu.Core", 1, 0, "LibraryModel", QStringLiteral("Use App.library.model"));
    qmlRegisterUncreatableType<LibraryService>("Yomu.Core", 1, 0, "LibraryService", QStringLiteral("Use App.library"));
    qmlRegisterUncreatableType<AppSettings>("Yomu.Core", 1, 0, "AppSettings", QStringLiteral("Use App.settings"));
    qmlRegisterUncreatableType<SyncService>("Yomu.Core", 1, 0, "SyncService", QStringLiteral("Use App.sync"));
    qmlRegisterUncreatableType<GoogleAuth>("Yomu.Core", 1, 0, "GoogleAuth", QStringLiteral("Use App.auth"));

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated, &app, [](QObject *obj, const QUrl &) {
        if (!obj)
            QCoreApplication::exit(1);
    }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Yomu/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    // Files passed on the command line (e.g. "Open with Yomu").
    const QStringList files = parser.positionalArguments();
    if (!files.isEmpty()) {
        QList<QUrl> urls;
        for (const QString &f : files)
            urls.append(QUrl::fromUserInput(f, QDir::currentPath(), QUrl::AssumeLocalFile));
        controller.library()->importUrls(urls);
    }

    // Debug helper: render the first window to an image and quit (used for screenshots in CI).
    const QString shot = qEnvironmentVariable("YOMU_SCREENSHOT");
    if (!shot.isEmpty()) {
        const int delay = qEnvironmentVariableIntValue("YOMU_SCREENSHOT_DELAY");
        QTimer::singleShot(delay > 0 ? delay : 2500, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0)))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller, [&controller] { controller.shutdown(); });
    return app.exec();
}
