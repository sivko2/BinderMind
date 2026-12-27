#include "TextExtractor.h"

#include <QFile>
#include <QFileInfo>
#include <QPdfDocument>
#include <QPdfSelection>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QTextDocument>
#include <QXmlStreamReader>

#include <private/qzipreader_p.h>

// Largest file that is read, in bytes
static const qint64 MAX_FILE = 200LL * 1024 * 1024;
// Largest main text of a zipped document after unpacking, in bytes
static const qint64 MAX_ENTRY = 100LL * 1024 * 1024;

QStringList TextExtractor::suffixes()
{
    return { QStringLiteral("txt"), QStringLiteral("md"), QStringLiteral("markdown"), QStringLiteral("log"), QStringLiteral("csv"),
             QStringLiteral("json"), QStringLiteral("xml"), QStringLiteral("yaml"), QStringLiteral("yml"), QStringLiteral("ini"),
             QStringLiteral("htm"), QStringLiteral("html"), QStringLiteral("pdf"), QStringLiteral("docx"), QStringLiteral("odt") };
}

bool TextExtractor::canRead(const QString &path)
{
    return suffixes().contains(QFileInfo(path).suffix().toLower());
}

QList<TextPart> TextExtractor::read(const QString &path, QString &error)
{
    error.clear();
    const QFileInfo file(path);
    const QString suffix = file.suffix().toLower();

    if (!file.isFile())
    {
        error = tr("The file was not found.");

        return {};
    }

    if (!canRead(path))
    {
        error = tr("Files of this kind cannot be read.");

        return {};
    }

    if (file.size() > MAX_FILE)
    {
        error = tr("The file is larger than 200 MB.");

        return {};
    }

    QList<TextPart> parts;

    if (suffix == QLatin1String("pdf"))
    {
        parts = readPdf(path, error);
    }
    else if (suffix == QLatin1String("docx"))
    {
        parts = readZipped(path, QStringLiteral("word/document.xml"), error);
    }
    else if (suffix == QLatin1String("odt"))
    {
        parts = readZipped(path, QStringLiteral("content.xml"), error);
    }
    else
    {
        QFile source(path);

        if (!source.open(QIODevice::ReadOnly))
        {
            error = tr("The file cannot be opened: %1").arg(source.errorString());

            return {};
        }

        const QString text = decode(source.readAll());

        // Programs and pictures with a wrong ending
        if (text.contains(QChar(QChar::Null)))
        {
            error = tr("The file does not contain text.");

            return {};
        }

        parts.append({ QString(), suffix.startsWith(QLatin1String("htm")) ? fromHtml(text) : text });
    }

    if (!error.isEmpty())
    {
        return {};
    }

    for (const TextPart &part : std::as_const(parts))
    {
        if (!part.text.trimmed().isEmpty())
        {
            return parts;
        }
    }

    error = suffix == QLatin1String("pdf") ? tr("The file has no text; it may be scanned.") : tr("The file is empty.");

    return {};
}

QString TextExtractor::decode(const QByteArray &data)
{
    const std::optional<QStringConverter::Encoding> marked = QStringConverter::encodingForData(data);
    QStringDecoder decoder(marked.value_or(QStringConverter::Utf8));
    const QString text = decoder.decode(data);

    if (!decoder.hasError() || marked.has_value())
    {
        return text;
    }

    return QString::fromLocal8Bit(data);
}

QString TextExtractor::fromHtml(const QString &html)
{
    static const QRegularExpression hidden(QStringLiteral("<(script|style|head|noscript|template)\\b.*?</\\1\\s*>|<!--.*?-->"),
                                           QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    // Pictures and style sheets would be looked for on the disk or the network
    static const QRegularExpression external(QStringLiteral("<(img|link|object|embed|iframe)\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    QString body = html;
    body.remove(hidden);
    body.remove(external);
    QTextDocument document;
    document.setHtml(body);

    return document.toPlainText();
}

QList<TextPart> TextExtractor::readPdf(const QString &path, QString &error)
{
    QPdfDocument document;
    const QPdfDocument::Error result = document.load(path);

    if (result == QPdfDocument::Error::IncorrectPassword)
    {
        error = tr("The file is protected with a password.");

        return {};
    }

    if (result != QPdfDocument::Error::None)
    {
        error = tr("The PDF file is damaged or cannot be opened.");

        return {};
    }

    QList<TextPart> pages;

    for (int i = 0; i < document.pageCount(); ++i)
    {
        pages.append({ tr("page %1").arg(i + 1), document.getAllText(i).text() });
    }

    return pages;
}

QList<TextPart> TextExtractor::readZipped(const QString &path, const QString &entry, QString &error)
{
    QZipReader zip(path);
    QByteArray xml;

    if (zip.isReadable())
    {
        const QList<QZipReader::FileInfo> files = zip.fileInfoList();

        for (const QZipReader::FileInfo &file : files)
        {
            if (file.filePath != entry)
            {
                continue;
            }

            if (file.size > MAX_ENTRY)
            {
                error = tr("The text of the file is too long.");

                return {};
            }

            xml = zip.fileData(entry);

            break;
        }
    }

    bool ok = false;
    const QString text = fromXml(xml, ok);

    if (!ok)
    {
        error = tr("The document is damaged or protected with a password.");

        return {};
    }

    return { { QString(), text } };
}

QString TextExtractor::fromXml(const QByteArray &xml, bool &ok)
{
    QXmlStreamReader reader(xml);
    QString result;
    // Number of open elements that hold text; blanks between elements do not count
    int depth = 0;

    while (!reader.atEnd())
    {
        reader.readNext();
        // Word: w:p, w:t, w:tab, w:br; OpenDocument: text:p, text:h, text:s, text:tab, text:line-break
        const QStringView name = reader.name();
        const bool word = reader.prefix() == QLatin1String("w");
        const bool open = reader.prefix() == QLatin1String("text");
        const bool holdsText = (word && name == QLatin1String("t")) || (open && (name == QLatin1String("p") || name == QLatin1String("h")));

        if (reader.isStartElement())
        {
            if (holdsText)
            {
                ++depth;
            }
            else if ((word || open) && name == QLatin1String("tab"))
            {
                // Tab stops in the format of a Word paragraph have the same name, but they do no harm
                result += QLatin1Char('\t');
            }
            else if ((word && name == QLatin1String("br")) || (open && name == QLatin1String("line-break")))
            {
                result += QLatin1Char('\n');
            }
            else if (open && name == QLatin1String("s"))
            {
                result += QLatin1Char(' ');
            }
        }
        else if (reader.isEndElement())
        {
            if (holdsText)
            {
                --depth;
            }

            if ((word || open) && (name == QLatin1String("p") || name == QLatin1String("h")))
            {
                result += QLatin1Char('\n');
            }
        }
        else if (reader.isCharacters() && depth > 0)
        {
            result += reader.text();
        }
    }

    ok = !xml.isEmpty() && !reader.hasError();

    return result;
}
