#pragma once

#include "ModelCatalog.h"

#include <QObject>
#include <QString>

// Processor, memory and graphics card of this computer. They decide which models are offered.
class HardwareInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString summary READ summary CONSTANT)

public:
    /*
     * Looks at the computer.
     *
     * Parameters:
     * - parent_ptr: Owning QObject.
     */
    explicit HardwareInfo(QObject *parent_ptr = nullptr);

    /*
     * Returns: Processor, memory and graphics card for the user.
     */
    QString summary() const;

    /*
     * Returns: Sizes that decide about the models.
     */
    const Hardware &hardware() const;

private:
    // Name of the processor
    QString m_processor;
    // Name of the graphics card with the most memory of its own, empty when there is none
    QString m_graphics;
    // Sizes
    Hardware m_hardware;
};
