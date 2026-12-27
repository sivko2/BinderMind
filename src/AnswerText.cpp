#include "AnswerText.h"

#include <QFont>
#include <QRegularExpression>
#include <QTextDocument>

// Size of the text on the screen, in points
static const double FONT_POINTS = 10.5;

QString AnswerText::toHtml(const QString &markdown)
{
    static const QRegularExpression pictures(QStringLiteral("<img\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression links(QStringLiteral("</?a\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    // Pictures become plain links before anything could load them
    QString source = markdown;
    source.replace(QLatin1String("!["), QLatin1String("["));

    QFont font(QStringLiteral("Segoe UI"));
    font.setPointSizeF(FONT_POINTS);
    QTextDocument document;
    document.setDefaultFont(font);
    document.setMarkdown(source, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) | QTextDocument::MarkdownNoHTML);
    QString html = document.toHtml();
    html.remove(pictures);
    html.remove(links);

    return html;
}
