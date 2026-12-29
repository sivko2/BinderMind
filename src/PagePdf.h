#pragma once

#include "PageImage.h"

#include <QCoreApplication>
#include <QDate>
#include <QList>
#include <QRectF>
#include <QString>

// Picture that is cut out of a page
struct PagePicture
{
    // Number inside the page, as in the mark of its text (PageText::mark)
    int number = 0;
    // Place on the turned page, from 0 to 1
    QRectF area;
};

// Page of a document
struct PageContent
{
    // Page the pictures are cut out of
    PageSource source;
    // Markdown text with marks for the pictures
    QString text;
    // Pictures; those without a mark in the text are left out
    QList<PagePicture> pictures;
};

// Writes the text and the pictures of scanned pages to a PDF file. The text is real text, so it can be searched,
// copied and trained.
class PagePdf
{
    Q_DECLARE_TR_FUNCTIONS(PagePdf)

public:
    /*
     * Writes a document. Every scanned page starts on a new page.
     *
     * Parameters:
     * - path: PDF file.
     * - title: Title.
     * - date: Day of the scan.
     * - pages: Pages.
     *
     * Returns: False when the file cannot be written.
     */
    static bool write(const QString &path, const QString &title, const QDate &date, const QList<PageContent> &pages);
};
