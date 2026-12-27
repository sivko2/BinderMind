#pragma once

#include <QString>

// Prepares the answers of a language model for the screen. A document could make the model write
// a picture address that tells a stranger what was asked, so pictures and HTML never get through.
class AnswerText
{
public:
    /*
     * Turns an answer into rich text.
     *
     * Parameters:
     * - markdown: Answer of the model.
     *
     * Returns: HTML without pictures and links.
     */
    static QString toHtml(const QString &markdown);
};
