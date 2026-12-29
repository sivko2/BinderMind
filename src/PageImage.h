#pragma once

#include <QImage>
#include <QList>
#include <QRectF>
#include <QString>
#include <QStringList>

// Where the picture of a page comes from
struct PageSource
{
    // Picture or PDF file
    QString path;
    // Page of a PDF file, starting with 0; -1 for a picture
    int page = -1;
    // Turns to the right, in quarters
    int turns = 0;
};

// Pictures of pages: scanned pages, photos and the pages of PDF files
class PageImage
{
public:
    /*
     * Returns: Endings of the files that can hold pages, in lower case and without a dot.
     */
    static QStringList suffixes();

    /*
     * Finds the pages of a file.
     *
     * Parameters:
     * - path: Picture or PDF file.
     *
     * Returns: Pages; empty when the file cannot be read.
     */
    static QList<PageSource> find(const QString &path);

    /*
     * Reads the picture of a page.
     *
     * Parameters:
     * - source: Page.
     * - side: Longest side of the result, in points. Smaller pictures keep their size.
     *
     * Returns: Picture without transparency; empty when it cannot be read.
     */
    static QImage load(const PageSource &source, int side);

    /*
     * Fits the frame around a drawing to its ink: lines that are cut by the frame are followed to their end.
     *
     * Parameters:
     * - page: Picture of the page.
     * - area: Frame, from 0 to 1.
     *
     * Returns: Frame with a small margin.
     */
    static QRectF fit(const QImage &page, const QRectF &area);
};
