#include "AnswerStats.h"

#include <QCoreApplication>
#include <QLocale>
#include <QStringList>

// Milliseconds of a minute
static const qint64 MINUTE_MS = 60 * 1000;

void AnswerStats::count(int request, int response, qint64 time)
{
    if (response > 0)
    {
        if (responseTokens == 0)
        {
            firstToken = time;
        }

        lastToken = time;
    }

    requestTokens = request;
    responseTokens = response;
}

double AnswerStats::speed() const
{
    // The time before the first token belongs to loading and reading, not to writing
    if (responseTokens < 2 || lastToken <= firstToken)
    {
        return 0;
    }

    return (responseTokens - 1) * 1000.0 / (lastToken - firstToken);
}

QString AnswerStats::text() const
{
    const QLocale locale;
    QStringList parts;

    if (requestTokens > 0)
    {
        parts.append(QCoreApplication::translate("AnswerStats", "Request: %1 tokens").arg(locale.toString(requestTokens)));
        parts.append(QCoreApplication::translate("AnswerStats", "Response: %1 tokens").arg(locale.toString(responseTokens)));
    }

    if (elapsed < MINUTE_MS)
    {
        parts.append(QCoreApplication::translate("AnswerStats", "Time: %1 s").arg(locale.toString(elapsed / 1000.0, 'f', 1)));
    }
    else
    {
        parts.append(QCoreApplication::translate("AnswerStats", "Time: %1 min %2 s").arg(elapsed / MINUTE_MS).arg(elapsed % MINUTE_MS / 1000));
    }

    if (speed() > 0)
    {
        parts.append(QCoreApplication::translate("AnswerStats", "%1 tokens/s").arg(locale.toString(speed(), 'f', 1)));
    }

    return parts.join(QStringLiteral(" \u00b7 "));
}
