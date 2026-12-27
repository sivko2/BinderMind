#pragma once

#include "TextChunker.h"

#include <QCoreApplication>
#include <QStringList>

// Reads the text of documents. Everything happens on this computer; nothing a document
// refers to (pictures, style sheets, scripts) is loaded.
class TextExtractor
{
    Q_DECLARE_TR_FUNCTIONS(TextExtractor)

public:
    /*
     * Returns: Endings of the files that can be read, in lower case and without a dot.
     */
    static QStringList suffixes();

    /*
     * Checks the ending of a file.
     *
     * Parameters:
     * - path: File.
     *
     * Returns: True when files of this kind can be read.
     */
    static bool canRead(const QString &path);

    /*
     * Reads the text of a file.
     *
     * Parameters:
     * - path: File.
     * - error: Receives the reason for the user when there is no text.
     *
     * Returns: Parts of the document, empty on failure.
     */
    static QList<TextPart> read(const QString &path, QString &error);

    /*
     * Turns the bytes of a text file into text: with a byte order mark, UTF-8 or the code page of Windows.
     *
     * Parameters:
     * - data: Content of the file.
     *
     * Returns: Text.
     */
    static QString decode(const QByteArray &data);

    /*
     * Takes the visible text out of HTML.
     *
     * Parameters:
     * - html: HTML document.
     *
     * Returns: Text.
     */
    static QString fromHtml(const QString &html);

private:
    /*
     * Reads a PDF file, one part per page.
     *
     * Parameters:
     * - path: File.
     * - error: Receives the reason for the user when the file cannot be read.
     *
     * Returns: Pages.
     */
    static QList<TextPart> readPdf(const QString &path, QString &error);

    /*
     * Reads a Word (.docx) or OpenDocument (.odt) file.
     *
     * Parameters:
     * - path: File.
     * - entry: Name of the main text inside the file.
     * - error: Receives the reason for the user when the file cannot be read.
     *
     * Returns: One part with the text.
     */
    static QList<TextPart> readZipped(const QString &path, const QString &entry, QString &error);

    /*
     * Takes the text out of the XML of a Word or OpenDocument file.
     *
     * Parameters:
     * - xml: Main text of the file.
     * - ok: Receives false when the XML is damaged.
     *
     * Returns: Text, one line per paragraph.
     */
    static QString fromXml(const QByteArray &xml, bool &ok);
};
