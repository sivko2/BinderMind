#pragma once

#include <QObject>

class QLocalServer;

// Makes sure only one BinderMind runs per user. A second start asks the running
// instance to show its main window and then exits.
class SingleInstance : public QObject
{
    Q_OBJECT

public:
    /*
     * Creates the guard.
     *
     * Parameters:
     * - parent_ptr: Owning QObject.
     */
    explicit SingleInstance(QObject *parent_ptr = nullptr);

    /*
     * Becomes the running instance, or wakes up the one already running.
     *
     * Parameters:
     * - quit: True to ask the running instance to exit.
     * - quiet: True to leave a running instance alone.
     *
     * Returns: True when this process is the only instance and may continue.
     */
    bool claim(bool quit, bool quiet);

signals:
    // Another start asked this instance to show itself
    void activateRequested();
    // Another start (installer, uninstaller) asked this instance to exit cleanly
    void quitRequested();

private:
    /*
     * Returns: Name of the local socket and mutex, unique per user.
     */
    static QString key();

    // Local socket server of the running instance
    QLocalServer *m_server_ptr;
    // Named mutex held while this instance runs
    void *m_mutex_ptr;
};
