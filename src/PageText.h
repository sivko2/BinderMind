#pragma once

#include <QList>
#include <QRectF>
#include <QString>
#include <QStringList>

// Text of pages: what the language model is asked for, and what becomes of its answers
class PageText
{
public:
    /*
     * Returns: What the model has to know about its task.
     */
    static QString instructions();

    /*
     * Returns: What the model has to write about a page.
     */
    static QString request();

    /*
     * Finds out whether the model writes the same again and again, which small models do on difficult pages.
     *
     * Parameters:
     * - text: Text so far.
     *
     * Returns: Length of the text without the repetitions, -1 when there are none.
     */
    static qsizetype findLoop(const QString &text);

    /*
     * Cleans the answer of the model.
     *
     * Parameters:
     * - answer: Answer.
     *
     * Returns: Markdown text; empty for an empty page.
     */
    static QString clean(const QString &answer);

    /*
     * Finds a title for the document.
     *
     * Parameters:
     * - text: Text of the first page.
     *
     * Returns: First heading, or the beginning of the first line with words.
     */
    static QString title(const QString &text);

    /*
     * Finds the pictures the model noted in the text.
     *
     * Parameters:
     * - text: Cleaned answer.
     *
     * Returns: Their descriptions, from the first to the last.
     */
    static QStringList pictures(const QString &text);

    /*
     * Writes the request to find the noted pictures.
     *
     * Parameters:
     * - descriptions: Descriptions from "pictures".
     * - rowsFirst: True for models that name the vertical position first (Gemma).
     *
     * Returns: Request.
     */
    static QString findRequest(const QStringList &descriptions, bool rowsFirst);

    /*
     * Reads the answer to this request.
     *
     * Parameters:
     * - answer: Answer.
     * - count: Number of pictures.
     *
     * Returns: Place of every picture on the page, from 0 to 1; empty where it is unknown.
     */
    static QList<QRectF> areas(const QString &answer, int count);

    /*
     * Puts marks for the pictures that were found into the text.
     *
     * Parameters:
     * - text: Cleaned answer.
     * - areas: Places from "areas". The mark of a picture gets its position in this list plus 1 as number.
     *
     * Returns: Text. Pictures that were not found stay as descriptions.
     */
    static QString placeMarks(const QString &text, const QList<QRectF> &areas);

    /*
     * Writes the mark of a picture.
     *
     * Parameters:
     * - number: Number of the picture inside the page.
     * - description: Description.
     *
     * Returns: Markdown picture.
     */
    static QString mark(int number, const QString &description);

    /*
     * Returns: Name of a picture inside its mark.
     *
     * Parameters:
     * - number: Number of the picture inside the page.
     */
    static QString pictureName(int number);

    /*
     * Removes the first line of a text when it only repeats the title.
     *
     * Parameters:
     * - text: Markdown text.
     * - title: Title.
     *
     * Returns: Markdown text.
     */
    static QString withoutTitle(const QString &text, const QString &title);

    /*
     * Prepares a text for the PDF file: lines stay lines, and pictures get a paragraph of their own.
     *
     * Parameters:
     * - text: Markdown text.
     *
     * Returns: Markdown text.
     */
    static QString forPdf(const QString &text);

    /*
     * Turns a title into the name of a file.
     *
     * Parameters:
     * - title: Title.
     *
     * Returns: Name that Windows accepts, without ending.
     */
    static QString fileName(const QString &title);
};
