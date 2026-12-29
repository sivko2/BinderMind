#include "PagePdf.h"

#include "PageText.h"

#include <QFile>
#include <QAbstractTextDocumentLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

// Longest side of a page while pictures are cut out, in points: 300 dpi on A4
static const int CUT_SIDE = 3508;
// Width of the text on an A4 page with margins of 2 cm, in points of 96 dpi
static const double TEXT_WIDTH = 640;
// Largest height of a picture, in points of 96 dpi
static const double PICTURE_HEIGHT = 800;
// Width of an A4 page, in points of 96 dpi
static const double PAPER_WIDTH = 794;
// Resolution of the PDF file, in points per inch
static const int RESOLUTION = 300;
// Size of the text, in points of a printer
static const int TEXT_SIZE = 11;

// Document that never loads anything by itself: scanned text could name files of the user
class ClosedDocument : public QTextDocument
{
protected:
    /*
     * Refuses to load a file.
     *
     * Parameters:
     * - type: Kind of file.
     * - name: Name.
     *
     * Returns: Nothing.
     */
    QVariant loadResource(int type, const QUrl &name) override
    {
        Q_UNUSED(type)
        Q_UNUSED(name)

        return QVariant();
    }
};

/*
 * Puts the pictures of a page into its text, each with its description below.
 *
 * Parameters:
 * - document: Document with the text of the page.
 * - page: Page.
 */
static void insertPictures(QTextDocument &document, const PageContent &page)
{
    // Marks of the text: position, name and description
    struct Place
    {
        // Position in the document
        int position;
        // Name of the picture
        QString name;
        // Description
        QString text;
    };

    QList<Place> places;

    for (QTextBlock block = document.begin(); block.isValid(); block = block.next())
    {
        for (QTextBlock::iterator part = block.begin(); !part.atEnd(); ++part)
        {
            const QTextCharFormat format = part.fragment().charFormat();

            if (format.isImageFormat())
            {
                const QTextImageFormat image = format.toImageFormat();

                // Equal pictures side by side are one part
                for (int i = 0; i < part.fragment().length(); ++i)
                {
                    places.append({ part.fragment().position() + i, image.name(), image.stringProperty(QTextFormat::ImageAltText) });
                }
            }
        }
    }

    QImage whole;
    QTextCharFormat caption;
    caption.setFontItalic(true);
    caption.setFontPointSize(TEXT_SIZE - 2);
    caption.setForeground(QColor(90, 90, 90));

    // From the end, so the positions stay right
    for (auto place = places.crbegin(); place != places.crend(); ++place)
    {
        QTextCursor cursor(&document);
        cursor.setPosition(place->position);
        cursor.setPosition(place->position + 1, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
        QImage picture;

        for (const PagePicture &entry : page.pictures)
        {
            if (place->name != PageText::pictureName(entry.number))
            {
                continue;
            }

            if (whole.isNull())
            {
                whole = PageImage::load(page.source, CUT_SIDE);
            }

            const QRectF area(entry.area.x() * whole.width(), entry.area.y() * whole.height(),
                              entry.area.width() * whole.width(), entry.area.height() * whole.height());
            picture = whole.copy(area.toAlignedRect() & whole.rect());
        }

        if (picture.isNull())
        {
            // An unknown picture leaves its description
            cursor.insertText(QLatin1Char('[') + place->text + QLatin1Char(']'), QTextCharFormat());

            continue;
        }

        // As wide as on paper, but not wider than the text
        const double wide = PAPER_WIDTH * picture.width() / whole.width();
        const double scale = qMin(1.0, qMin(TEXT_WIDTH / wide, PICTURE_HEIGHT * picture.width() / (wide * picture.height())));
        QTextImageFormat format;
        format.setName(place->name);
        format.setWidth(wide * scale);
        format.setHeight(wide * scale * picture.height() / picture.width());
        document.addResource(QTextDocument::ImageResource, QUrl(place->name), picture);
        cursor.insertImage(format);

        if (!place->text.trimmed().isEmpty())
        {
            cursor.insertText(QString(QChar::LineSeparator) + place->text.trimmed(), caption);
        }
    }
}

bool PagePdf::write(const QString &path, const QString &title, const QDate &date, const QList<PageContent> &pages)
{
    QFile file(path);

    if (!file.open(QIODevice::WriteOnly))
    {
        return false;
    }

    QPdfWriter writer(&file);
    writer.setTitle(title);
    writer.setCreator(QStringLiteral("BinderMind"));
    writer.setResolution(RESOLUTION);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF());
    QPainter painter;

    if (!painter.begin(&writer))
    {
        return false;
    }

    bool first = true;

    for (const PageContent &page : pages)
    {
        ClosedDocument document;
        document.setDefaultFont(QFont(QStringLiteral("Segoe UI"), TEXT_SIZE));
        document.setMarkdown(PageText::forPdf(first ? PageText::withoutTitle(page.text, title) : page.text), QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) | QTextDocument::MarkdownNoHTML);
        insertPictures(document, page);

        if (first)
        {
            QTextCursor cursor(&document);
            QTextBlockFormat block;
            block.setBottomMargin(14);
            QTextCharFormat format;
            format.setFontPointSize(TEXT_SIZE + 7);
            format.setFontWeight(QFont::Bold);
            cursor.insertBlock();
            cursor.setPosition(0);
            cursor.setBlockFormat(QTextBlockFormat());
            cursor.insertText(title.simplified(), format);
            cursor.insertBlock(block, QTextCharFormat());
            format = QTextCharFormat();
            format.setFontPointSize(TEXT_SIZE - 2);
            format.setForeground(QColor(90, 90, 90));
            cursor.insertText(tr("Scanned: %1").arg(date.toString(Qt::ISODate)), format);
        }

        // Laid out for the resolution of the file. The document converts its margin itself
        const QSizeF paper(writer.width(), writer.height());
        document.documentLayout()->setPaintDevice(&writer);
        document.setDocumentMargin((PAPER_WIDTH - TEXT_WIDTH) / 2);
        document.setPageSize(paper);

        for (int i = 0; i < document.pageCount(); ++i)
        {
            if (!first)
            {
                writer.newPage();
            }

            first = false;
            painter.save();
            painter.translate(0, -i * paper.height());
            QAbstractTextDocumentLayout::PaintContext context;
            context.palette.setColor(QPalette::Text, Qt::black);
            context.clip = QRectF(0, i * paper.height(), paper.width(), paper.height());
            painter.setClipRect(context.clip);
            document.documentLayout()->draw(&painter, context);
            painter.restore();
        }
    }

    return painter.end() && file.flush() && file.error() == QFile::NoError;
}
