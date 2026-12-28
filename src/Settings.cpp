#include "Settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

// Registry location of the settings
#ifdef BINDERMIND_TEST
static const char *const SETTINGS_PATH = "HKEY_CURRENT_USER\\Software\\BinderMindTest\\BinderMind";
#else
static const char *const SETTINGS_PATH = "HKEY_CURRENT_USER\\Software\\BinderMind\\BinderMind";
#endif

// Programs Windows starts after the user logs in
#ifdef BINDERMIND_TEST
static const char *const RUN_PATH = "HKEY_CURRENT_USER\\Software\\BinderMindTest\\Run";
#else
static const char *const RUN_PATH = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
#endif

// Where the Task Manager and Windows Settings note which of these programs the user turned off
#ifdef BINDERMIND_TEST
static const char *const APPROVED_PATH = "HKEY_CURRENT_USER\\Software\\BinderMindTest\\StartupApproved";
#else
static const char *const APPROVED_PATH = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
#endif

// Name of BinderMind's value in both keys (installer/BinderMind.iss removes them)
static const char *const RUN_NAME = "BinderMind";
// Smallest window side that is remembered (smaller values are ignored)
static const int WINDOW_MIN_SIDE = 200;
// Largest window side that is remembered (larger values are ignored)
static const int WINDOW_MAX_SIDE = 16384;
/*
 * Checks a window size read from the registry or reported by a window.
 *
 * Parameters:
 * - size: Size to check.
 *
 * Returns: The size when it is plausible, otherwise an invalid size.
 */
static QSize plausibleWindowSize(const QSize &size)
{
    if (size.width() < WINDOW_MIN_SIDE || size.height() < WINDOW_MIN_SIDE
        || size.width() > WINDOW_MAX_SIDE || size.height() > WINDOW_MAX_SIDE)
    {
        return QSize();
    }

    return size;
}

Settings::Settings(QObject *parent_ptr)
    : QObject(parent_ptr)
    , m_store(QString::fromLatin1(SETTINGS_PATH), QSettings::NativeFormat)
{
    m_darkMode = m_store.value(QStringLiteral("DarkMode"), false).toBool();
    m_cpuOnly = m_store.value(QStringLiteral("CpuOnly"), false).toBool();
    m_model = m_store.value(QStringLiteral("Model")).toString();
    m_mainWindowSize = plausibleWindowSize(QSize(m_store.value(QStringLiteral("MainWindowWidth"), 0).toInt(),
                                                 m_store.value(QStringLiteral("MainWindowHeight"), 0).toInt()));
    m_mainWindowMaximized = m_store.value(QStringLiteral("MainWindowMaximized"), false).toBool();
}

template <typename T>
bool Settings::store(T &field, const T &value, const char *key_ptr)
{
    if (field == value)
    {
        return false;
    }

    field = value;
    m_store.setValue(QString::fromLatin1(key_ptr), value);

    return true;
}

bool Settings::startAtLogin() const
{
    const QSettings run(QString::fromLatin1(RUN_PATH), QSettings::NativeFormat);

    if (run.value(QString::fromLatin1(RUN_NAME)).toString().isEmpty())
    {
        return false;
    }

    // An odd first byte means that the user turned the program off in Windows
    const QSettings approved(QString::fromLatin1(APPROVED_PATH), QSettings::NativeFormat);
    const QByteArray state = approved.value(QString::fromLatin1(RUN_NAME)).toByteArray();

    return state.isEmpty() || (state.at(0) & 1) == 0;
}

void Settings::setStartAtLogin(bool value)
{
    if (value == startAtLogin())
    {
        return;
    }

    QSettings run(QString::fromLatin1(RUN_PATH), QSettings::NativeFormat);

    if (value)
    {
        // Quoted, because the path contains a space
        run.setValue(QString::fromLatin1(RUN_NAME), QStringLiteral("\"%1\" %2")
            .arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()), QString::fromLatin1(TRAY_SWITCH)));
    }
    else
    {
        run.remove(QString::fromLatin1(RUN_NAME));
    }

    run.sync();
    // Windows would go on ignoring an entry that was turned off there
    QSettings approved(QString::fromLatin1(APPROVED_PATH), QSettings::NativeFormat);
    approved.remove(QString::fromLatin1(RUN_NAME));
    approved.sync();
    emit startAtLoginChanged();
}

void Settings::repairStartAtLogin()
{
    const QSettings run(QString::fromLatin1(RUN_PATH), QSettings::NativeFormat);
    const QString program = run.value(QString::fromLatin1(RUN_NAME)).toString().section(QLatin1Char('"'), 1, 1);

    if (startAtLogin() && !QFileInfo::exists(program))
    {
        setStartAtLogin(false);
        setStartAtLogin(true);
    }
}

bool Settings::darkMode() const
{
    return m_darkMode;
}

void Settings::setDarkMode(bool value)
{
    if (store(m_darkMode, value, "DarkMode"))
    {
        emit changed();
    }
}

bool Settings::cpuOnly() const
{
    return m_cpuOnly;
}

void Settings::setCpuOnly(bool value)
{
    if (store(m_cpuOnly, value, "CpuOnly"))
    {
        emit cpuOnlyChanged();
    }
}

QString Settings::model() const
{
    return m_model;
}

void Settings::setModel(const QString &value)
{
    if (store(m_model, value, "Model"))
    {
        emit changed();
    }
}

QSize Settings::mainWindowSize() const
{
    return m_mainWindowSize;
}

void Settings::setMainWindowSize(const QSize &value)
{
    const QSize size = plausibleWindowSize(value);

    if (!size.isValid() || size == m_mainWindowSize)
    {
        return;
    }

    m_mainWindowSize = size;
    m_store.setValue(QStringLiteral("MainWindowWidth"), size.width());
    m_store.setValue(QStringLiteral("MainWindowHeight"), size.height());
    emit changed();
}

bool Settings::mainWindowMaximized() const
{
    return m_mainWindowMaximized;
}

void Settings::setMainWindowMaximized(bool value)
{
    if (store(m_mainWindowMaximized, value, "MainWindowMaximized"))
    {
        emit changed();
    }
}
