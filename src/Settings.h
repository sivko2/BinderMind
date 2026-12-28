#pragma once

#include <QObject>
#include <QSettings>
#include <QSize>
#include <QString>

// Command line switch of a start by Windows at login: BinderMind stays in the tray
inline constexpr const char *TRAY_SWITCH = "--tray";

// User settings stored in the registry under HKCU\Software\BinderMind\BinderMind.
// Every change is written immediately and announced through a signal.
class Settings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool startAtLogin READ startAtLogin WRITE setStartAtLogin NOTIFY startAtLoginChanged)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY changed)
    Q_PROPERTY(bool cpuOnly READ cpuOnly WRITE setCpuOnly NOTIFY cpuOnlyChanged)
    Q_PROPERTY(QSize mainWindowSize READ mainWindowSize WRITE setMainWindowSize NOTIFY changed)
    Q_PROPERTY(bool mainWindowMaximized READ mainWindowMaximized WRITE setMainWindowMaximized NOTIFY changed)

public:
    /*
     * Reads the settings.
     *
     * Parameters:
     * - parent_ptr: Owning QObject.
     */
    explicit Settings(QObject *parent_ptr = nullptr);

    /*
     * Returns: True when Windows starts BinderMind after login.
     */
    bool startAtLogin() const;

    /*
     * Adds BinderMind to the programs Windows starts after login, or removes it.
     *
     * Parameters:
     * - value: True to start at login.
     */
    void setStartAtLogin(bool value);

    /*
     * Corrects the entry for the start at login when the program was moved.
     */
    void repairStartAtLogin();

    /*
     * Returns: True in dark mode.
     */
    bool darkMode() const;

    /*
     * Turns the dark mode on or off.
     *
     * Parameters:
     * - value: True for dark mode.
     */
    void setDarkMode(bool value);

    /*
     * Returns: True when the language models must not use the graphics card.
     */
    bool cpuOnly() const;

    /*
     * Lets the language models run on the processor only, or also on the graphics card.
     *
     * Parameters:
     * - value: True for the processor only.
     */
    void setCpuOnly(bool value);

    /*
     * Returns: Chosen language model (ModelInfo::id), empty until the user chooses one.
     */
    QString model() const;

    /*
     * Stores the chosen language model.
     *
     * Parameters:
     * - value: ModelInfo::id.
     */
    void setModel(const QString &value);

    /*
     * Returns: Last size of the main window, invalid at the first start.
     */
    QSize mainWindowSize() const;

    /*
     * Stores the size of the main window.
     *
     * Parameters:
     * - value: Size.
     */
    void setMainWindowSize(const QSize &value);

    /*
     * Returns: True when the main window was maximized.
     */
    bool mainWindowMaximized() const;

    /*
     * Stores whether the main window is maximized.
     *
     * Parameters:
     * - value: True when it is.
     */
    void setMainWindowMaximized(bool value);

signals:
    // A value changed
    void changed();
    // The start at login changed
    void startAtLoginChanged();
    // The use of the graphics card by the language models changed
    void cpuOnlyChanged();

private:
    /*
     * Changes and stores a value.
     *
     * Parameters:
     * - field: Value in memory.
     * - value: New value.
     * - key_ptr: Name in the registry.
     *
     * Returns: True when the value changed.
     */
    template <typename T>
    bool store(T &field, const T &value, const char *key_ptr);

    // Registry
    QSettings m_store;
    // Dark mode
    bool m_darkMode;
    // The language models run on the processor only
    bool m_cpuOnly;
    // Chosen language model
    QString m_model;
    // Last size of the main window
    QSize m_mainWindowSize;
    // The main window was maximized
    bool m_mainWindowMaximized;
};
