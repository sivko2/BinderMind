#pragma once

#include <QList>
#include <QObject>
#include <QTimer>

// Temperatures of the processor and the graphics card, read without administrator rights.
// They are only read while somebody looks at them.
class Temperatures : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(int cpu READ cpu NOTIFY changed)
    Q_PROPERTY(int gpu READ gpu NOTIFY changed)
    Q_PROPERTY(bool cpuIsZone READ cpuIsZone NOTIFY changed)

public:
    // Value of a temperature that is not known
    static const int UNKNOWN = -1;

    // Temperature of one graphics card
    struct Adapter
    {
        // True for graphics inside the processor
        bool integrated = false;
        // Degrees Celsius, 0 when the driver does not tell
        double degrees = 0;
    };

    // What is shown
    struct Values
    {
        // Processor in degrees Celsius, or UNKNOWN
        int cpu = UNKNOWN;
        // Graphics card in degrees Celsius, or UNKNOWN
        int gpu = UNKNOWN;
        // True when the one of the processor comes from a sensor of the computer near it
        bool cpuIsZone = false;
    };

    /*
     * Creates the object. Nothing is read until it is active.
     *
     * Parameters:
     * - parent_ptr: Owning QObject.
     */
    explicit Temperatures(QObject *parent_ptr = nullptr);
    ~Temperatures() override;

    /*
     * Chooses what is shown. Windows has no temperature of the processor itself. Graphics inside the
     * processor are on the same chip, so theirs is taken; otherwise the hottest sensor of the computer.
     *
     * Parameters:
     * - adapters: Graphics cards.
     * - zones: Sensors of the computer, in degrees Celsius.
     *
     * Returns: Temperatures.
     */
    static Values choose(const QList<Adapter> &adapters, const QList<double> &zones);

    /*
     * Returns: True while the temperatures are read.
     */
    bool active() const;

    /*
     * Starts or stops reading.
     *
     * Parameters:
     * - active: True to read.
     */
    void setActive(bool active);

    /*
     * Returns: Temperature of the processor in degrees Celsius, or UNKNOWN.
     */
    int cpu() const;

    /*
     * Returns: Temperature of the graphics card in degrees Celsius, or UNKNOWN.
     */
    int gpu() const;

    /*
     * Returns: True when the temperature of the processor comes from a sensor of the computer near it.
     */
    bool cpuIsZone() const;

signals:
    // Reading was started or stopped
    void activeChanged();
    // A temperature changed
    void changed();

private:
    /*
     * Reads the temperatures.
     */
    void refresh();

    /*
     * Returns: Graphics cards. Those without a driver of their own are left out.
     */
    static QList<Adapter> readAdapters();

    /*
     * Returns: Sensors of the computer in degrees Celsius; many computers have none.
     */
    QList<double> readZones() const;

    // Time between two readings
    QTimer m_timer;
    // Last temperatures
    Values m_values;
    // Query and counter of Windows for the sensors of the computer, null when there are none
    void *m_query_ptr = nullptr;
    void *m_counter_ptr = nullptr;
};
