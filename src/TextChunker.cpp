#include "TextChunker.h"

#include <QRegularExpression>

QList<TextPart> TextChunker::split(const QList<TextPart> &parts)
{
    QList<TextPart> result;

    for (const TextPart &part : parts)
    {
        const QString text = clean(part.text);
        qsizetype start = 0;

        while (start < text.size())
        {
            const qsizetype end = findEnd(text, start);
            const QString piece = text.mid(start, end - start).trimmed();

            if (!piece.isEmpty())
            {
                result.append({ part.place, piece });
            }

            if (end >= text.size())
            {
                break;
            }

            // The next piece starts with a whole word
            qsizetype next = end - OVERLAP;

            while (next < end && !text.at(next).isSpace())
            {
                ++next;
            }

            start = qMax(next, start + 1);

            // A character of two units stays whole
            if (start < text.size() && text.at(start).isLowSurrogate())
            {
                ++start;
            }
        }
    }

    return result;
}

qsizetype TextChunker::findEnd(const QString &text, qsizetype start)
{
    const qsizetype limit = start + PIECE_SIZE;

    if (limit >= text.size())
    {
        return text.size();
    }

    // A piece is at least half full
    const qsizetype least = start + PIECE_SIZE / 2;
    const qsizetype paragraph = text.lastIndexOf(QLatin1String("\n\n"), limit - 2);

    if (paragraph >= least)
    {
        return paragraph + 2;
    }

    qsizetype word = -1;

    for (qsizetype i = limit - 1; i >= least; --i)
    {
        if (!text.at(i).isSpace())
        {
            continue;
        }

        const QChar before = text.at(i - 1);

        if (text.at(i) == QLatin1Char('\n') || before == QLatin1Char('.') || before == QLatin1Char('!') || before == QLatin1Char('?'))
        {
            return i + 1;
        }

        if (word < 0)
        {
            word = i + 1;
        }
    }

    if (word >= 0)
    {
        return word;
    }

    return text.at(limit).isLowSurrogate() ? limit - 1 : limit;
}

QString TextChunker::clean(const QString &text)
{
    static const QRegularExpression controls(QStringLiteral("[\\x{0}-\\x{8}\\x{b}\\x{c}\\x{e}-\\x{1f}\\x{ad}\\x{fffe}\\x{ffff}]"));
    static const QRegularExpression blanks(QStringLiteral("[ \\t\\x{a0}]+"));
    static const QRegularExpression lineEnds(QStringLiteral(" ?\\n ?"));
    static const QRegularExpression emptyLines(QStringLiteral("\\n{3,}"));
    QString result = text;
    result.replace(QLatin1String("\r\n"), QLatin1String("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    result.remove(controls);
    result.replace(blanks, QStringLiteral(" "));
    result.replace(lineEnds, QStringLiteral("\n"));
    result.replace(emptyLines, QStringLiteral("\n\n"));

    return result.trimmed();
}
