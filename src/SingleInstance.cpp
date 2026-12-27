#include "SingleInstance.h"

#include <QCryptographicHash>
#include <QLocalServer>
#include <QLocalSocket>

#include <windows.h>

// Beginning of the name of the local socket and mutex
#ifdef BINDERMIND_TEST
#define INSTANCE_PREFIX "BinderMindTest-"
#else
#define INSTANCE_PREFIX "BinderMind-"
#endif

// Message sent by a second start
static const char *const ACTIVATE_MESSAGE = "activate";
// Command line switch and message that ask the running instance to exit
static const char *const QUIT_MESSAGE = "--quit";

/*
 * Creates the guard.
 *
 * Parameters:
 * - parent_ptr: Owning QObject.
 */
SingleInstance::SingleInstance(QObject *parent_ptr)
    : QObject(parent_ptr)
    , m_server_ptr(nullptr)
    , m_mutex_ptr(nullptr)
{
}

/*
 * Returns: Name of the local socket and mutex, unique per user.
 */
QString SingleInstance::key()
{
    const QByteArray user = qgetenv("USERDOMAIN") + '\\' + qgetenv("USERNAME");

    return QStringLiteral(INSTANCE_PREFIX) + QString::fromLatin1(QCryptographicHash::hash(user, QCryptographicHash::Sha256).toHex().left(16));
}

/*
 * Becomes the running instance, or wakes up the one already running.
 *
 * Parameters:
 * - quit: True to ask the running instance to exit.
 * - quiet: True to leave a running instance alone.
 *
 * Returns: True when this process is the only instance and may continue.
 */
bool SingleInstance::claim(bool quit, bool quiet)
{
    const QString name = key();
    const std::wstring mutexName = (QStringLiteral("Local\\") + name).toStdWString();
    HANDLE mutex = CreateMutexW(nullptr, TRUE, mutexName.c_str());
    const DWORD error = GetLastError();

    // Access is denied when the running BinderMind has administrator rights and this one has not
    if ((mutex != nullptr && error == ERROR_ALREADY_EXISTS) || (mutex == nullptr && error == ERROR_ACCESS_DENIED))
    {
        if (mutex != nullptr)
        {
            CloseHandle(mutex);
        }

        if (quiet)
        {
            return false;
        }

        QLocalSocket socket;
        socket.connectToServer(name);

        if (socket.waitForConnected(1500))
        {
            socket.write(quit ? QUIT_MESSAGE : ACTIVATE_MESSAGE);
            socket.waitForBytesWritten(1500);
            socket.disconnectFromServer();
        }

        return false;
    }

    m_mutex_ptr = mutex;
    QLocalServer::removeServer(name);
    m_server_ptr = new QLocalServer(this);
    m_server_ptr->setSocketOptions(QLocalServer::UserAccessOption);
    m_server_ptr->listen(name);

    connect(m_server_ptr, &QLocalServer::newConnection, this, [this]()
    {
        QLocalSocket *socket_ptr = m_server_ptr->nextPendingConnection();

        // The whole message is read when the other instance disconnects
        connect(socket_ptr, &QLocalSocket::disconnected, this, [this, socket_ptr]()
        {
            const QByteArray message = socket_ptr->readAll();
            socket_ptr->deleteLater();

            if (message == ACTIVATE_MESSAGE)
            {
                emit activateRequested();
            }
            else if (message == QUIT_MESSAGE)
            {
                emit quitRequested();
            }
        });
    });

    return true;
}
