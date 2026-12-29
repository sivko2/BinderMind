#pragma once

#include <QCoreApplication>
#include <QStringList>
#include <QWindow>

// Gets pages from a scanner with the scan window of Windows (Windows Image Acquisition, WIA 2)
class Scanner
{
    Q_DECLARE_TR_FUNCTIONS(Scanner)

public:
    /*
     * Lets the user choose a scanner and its settings, and scans one or more pages. Returns when this is done.
     *
     * Parameters:
     * - parent_ptr: Window that waits for it.
     * - folder: Folder for the pictures.
     * - name: Name of the pictures without ending; Windows adds numbers when there are several.
     * - error: Receives the reason for the user when it failed.
     *
     * Returns: Pictures; empty when it failed or the user gave up.
     */
    static QStringList scan(QWindow *parent_ptr, const QString &folder, const QString &name, QString &error);
};
