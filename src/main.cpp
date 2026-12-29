#include "AppInfo.h"
#include "Asker.h"
#include "HardwareInfo.h"
#include "HelpDocument.h"
#include "ModelStore.h"
#include "NoNetwork.h"
#include "PageReader.h"
#include "Settings.h"
#include "SingleInstance.h"
#include "Temperatures.h"
#include "Trainer.h"
#include "TrayController.h"

#ifdef BINDERMIND_TEST
#include "TestDriver.h"
#endif

#include <QApplication>
#include <QIcon>
#include <QNetworkProxyFactory>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

// QML module that holds the C++ objects
static const char *const CORE_URI = "BinderMind.Core";
// Command line switch that closes a running BinderMind
static const char *const QUIT_SWITCH = "--quit";

/*
 * Starts BinderMind: single instance check, knowledge and models, then the QML user interface
 * (intro, tray, main window and dialogs).
 *
 * Parameters:
 * - argc: Number of command line arguments.
 * - argv_ptr_ptr: Command line arguments.
 *
 * Returns: Process exit code.
 */
int main(int argc, char **argv_ptr_ptr)
{
    QApplication app(argc, argv_ptr_ptr);
    QApplication::setApplicationName(QStringLiteral("BinderMind"));
    QApplication::setOrganizationName(QStringLiteral("BinderMind"));
    QApplication::setQuitOnLastWindowClosed(false);
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/qt/qml/BinderMind/resources/icons/BinderMind.svg")));

    const QStringList arguments = QApplication::arguments();
    // Started by Windows at login: the main window stays closed
    const bool trayOnly = arguments.contains(QLatin1String(TRAY_SWITCH));
    const bool quit = arguments.contains(QLatin1String(QUIT_SWITCH));
    SingleInstance instance;

    // "--quit" only closes a running BinderMind; with none running there is nothing to do
    if (!instance.claim(quit, trayOnly) || quit)
    {
        return 0;
    }

    QQuickStyle::setStyle(QStringLiteral("Material"));
    QNetworkProxyFactory::setUseSystemConfiguration(true);

    AppInfo info;
    Settings settings;
    settings.repairStartAtLogin();
    HardwareInfo hardware;
    Temperatures temperatures;
    ModelStore models(&settings, hardware.hardware());
    Trainer trainer;
    Asker asker(&models, &settings);
    PageReader pages(&models, &settings, &asker);
    QObject::connect(&pages, &PageReader::saved, &trainer, [&trainer](const QUrl &file)
    {
        trainer.add({ file });
    });
    TrayController tray;
    HelpDocument help;

    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "AppInfo", &info);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "Settings", &settings);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "Computer", &hardware);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "Temperatures", &temperatures);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "LocalModels", &models);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "Trainer", &trainer);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "Asker", &asker);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "Pages", &pages);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "Tray", &tray);
    qmlRegisterSingletonInstance(CORE_URI, 1, 0, "Help", &help);

    QObject::connect(&instance, &SingleInstance::activateRequested, &tray, &TrayController::openRequested);
    QObject::connect(&instance, &SingleInstance::quitRequested, &app, &QCoreApplication::quit, Qt::QueuedConnection);

    NoNetworkFactory noNetwork;
    // Destroyed before the objects it shows
    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&noNetwork);
    // The engine deletes it
    engine.addImageProvider(QStringLiteral("pages"), new PagePictures(&pages));
    engine.setInitialProperties({ { QStringLiteral("trayOnly"), trayOnly } });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, []()
    {
        QCoreApplication::exit(-1);
    }, Qt::QueuedConnection);
    engine.loadFromModule("BinderMind", "Main");

#ifdef BINDERMIND_TEST
    TestDriver driver(&engine, &models, &trainer, &asker, &pages);
#endif

    return QApplication::exec();
}
