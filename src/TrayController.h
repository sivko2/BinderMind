#pragma once

#include <QObject>
#include <QString>

class QMenu;
class QSystemTrayIcon;
class QTimer;

// System tray icon of BinderMind. After the intro, BinderMind lives in the tray; the
// tray menu opens the main window, the training, the questions and the dialogs.
class TrayController : public QObject
{
    Q_OBJECT

public:
    /*
     * Creates the tray icon and its menu.
     *
     * Parameters:
     * - parent_ptr: Owning QObject.
     */
    explicit TrayController(QObject *parent_ptr = nullptr);

    /*
     * Removes the tray icon.
     */
    ~TrayController() override;

    /*
     * Shows the tray icon.
     */
    Q_INVOKABLE void show();

    /*
     * Shows a notification near the system tray for two seconds.
     *
     * Parameters:
     * - title: Title.
     * - text: Message.
     */
    Q_INVOKABLE void notify(const QString &title, const QString &text);

    /*
     * Shows in the tooltip what BinderMind is doing.
     *
     * Parameters:
     * - text: Text, empty when nothing is done.
     */
    Q_INVOKABLE void setStatus(const QString &text);

signals:
    // The main window should be shown
    void openRequested();
    // The training window should be shown
    void trainRequested();
    // The window for questions should be shown
    void askRequested();
    // The settings window should be shown
    void settingsRequested();
    // The help window should be shown
    void helpRequested();
    // The about dialog should be shown
    void aboutRequested();
    // The exit dialog should be shown
    void exitRequested();

private:
    /*
     * Fills the menu of the icon.
     */
    void buildMenu();

    // Tray icon
    QSystemTrayIcon *m_icon_ptr;
    // Context menu
    QMenu *m_menu_ptr;
    // Takes the notification back when its time is over
    QTimer *m_notification_timer_ptr;
};
