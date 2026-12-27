#pragma once

#include <QList>
#include <QString>

// Part of a document with the place where it was found
struct TextPart
{
    // Place for the user, for example "page 3"; empty when the document has no pages
    QString place;
    // Text
    QString text;
};

// Cuts texts into overlapping pieces that are small enough to be handed to a language model
class TextChunker
{
public:
    // Longest piece, in characters
    static constexpr int PIECE_SIZE = 1200;
    // Characters at the end of a piece that are repeated in the next one
    static constexpr int OVERLAP = 200;

    /*
     * Cuts the parts of a document into pieces. A piece ends after a paragraph, a sentence or a word when possible.
     *
     * Parameters:
     * - parts: Parts of the document.
     *
     * Returns: Pieces with the place of their part. Empty pieces are left out.
     */
    static QList<TextPart> split(const QList<TextPart> &parts);

private:
    /*
     * Looks for a good end of a piece.
     *
     * Parameters:
     * - text: Text.
     * - start: Start of the piece.
     *
     * Returns: Position after the last character of the piece.
     */
    static qsizetype findEnd(const QString &text, qsizetype start);

    /*
     * Removes repeated blanks and empty lines.
     *
     * Parameters:
     * - text: Text.
     *
     * Returns: Cleaned text.
     */
    static QString clean(const QString &text);
};
