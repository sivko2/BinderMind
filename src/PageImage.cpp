#include "PageImage.h"

#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QPdfDocument>
#include <QTransform>

#include <functional>

// Longest side of the picture in which ink is looked for, in points
static const int INK_SIDE = 1000;
// Difference to the paper from which on a point is ink, from 0 to 255
static const int INK = 50;
// Farthest a side of a frame is moved, as part of the page
static const double FAR = 0.08;
// Margin around a drawing, as part of the page
static const double MARGIN = 0.008;
// Ending of PDF files
static const char *const PDF = "pdf";

QStringList PageImage::suffixes()
{
    return { QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), QStringLiteral("bmp"), QLatin1String(PDF) };
}

QList<PageSource> PageImage::find(const QString &path)
{
    QList<PageSource> result;

    if (QFileInfo(path).suffix().toLower() != QLatin1String(PDF))
    {
        QImageReader reader(path);
        reader.setDecideFormatFromContent(true);

        if (reader.canRead())
        {
            result.append({ path });
        }

        return result;
    }

    QPdfDocument document;

    if (document.load(path) != QPdfDocument::Error::None)
    {
        return result;
    }

    for (int i = 0; i < document.pageCount(); ++i)
    {
        result.append({ path, i });
    }

    return result;
}

QImage PageImage::load(const PageSource &source, int side)
{
    QImage picture;

    if (source.page >= 0)
    {
        QPdfDocument document;

        if (document.load(source.path) != QPdfDocument::Error::None || source.page >= document.pageCount())
        {
            return QImage();
        }

        const QSizeF size = document.pagePointSize(source.page);
        picture = document.render(source.page, size.scaled(side, side, Qt::KeepAspectRatio).toSize().expandedTo(QSize(1, 1)));
    }
    else
    {
        QImageReader reader(source.path);
        reader.setDecideFormatFromContent(true);
        // Cameras only note how they were held
        reader.setAutoTransform(true);
        picture = reader.read();
    }

    if (picture.isNull())
    {
        return QImage();
    }

    if (qMax(picture.width(), picture.height()) > side)
    {
        picture = picture.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    // Transparent parts are paper
    QImage result(picture.size(), QImage::Format_RGB32);
    result.fill(Qt::white);
    QPainter painter(&result);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    picture.setDevicePixelRatio(1);
    painter.drawImage(0, 0, picture);
    painter.end();

    return source.turns % 4 == 0 ? result : result.transformed(QTransform().rotate(90.0 * (source.turns % 4)));
}

QRectF PageImage::fit(const QImage &page, const QRectF &area)
{
    if (page.isNull() || area.isEmpty())
    {
        return area;
    }

    const QImage small = page.scaled(INK_SIDE, INK_SIDE, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale8);
    const int width = small.width();
    const int height = small.height();
    qint64 counts[256] = {};

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            ++counts[small.constScanLine(y)[x]];
        }
    }

    // Most of a page is paper
    int paper = 0;
    qint64 below = counts[0];

    while (below < static_cast<qint64>(width) * height / 2)
    {
        below += counts[++paper];
    }

    // First and last column and row of the frame
    int left = qBound(0, qRound(area.left() * width), width - 1);
    int right = qBound(left, qRound(area.right() * width) - 1, width - 1);
    int top = qBound(0, qRound(area.top() * height), height - 1);
    int bottom = qBound(top, qRound(area.bottom() * height) - 1, height - 1);
    const auto inked = [&small, paper](int fromX, int toX, int fromY, int toY)
    {
        for (int y = fromY; y <= toY; ++y)
        {
            for (int x = fromX; x <= toX; ++x)
            {
                if (small.constScanLine(y)[x] < paper - INK)
                {
                    return true;
                }
            }
        }

        return false;
    };
    // Moves a side outwards as long as there is ink on it. Ink without an end is no drawing: a shadow, or a photo
    const auto follow = [](int start, int step, int limit, int farthest, const std::function<bool(int)> &hasInk)
    {
        int at = start;

        while (hasInk(at))
        {
            if (at == limit)
            {
                return at;
            }

            if (qAbs(at - start) >= farthest)
            {
                return start;
            }

            at += step;
        }

        return at;
    };
    const int farX = qRound(FAR * width);
    const int farY = qRound(FAR * height);

    // Once more, because a wider frame can cut other lines
    for (int i = 0; i < 2; ++i)
    {
        left = follow(left, -1, 0, i == 0 ? farX : farX / 4, [&](int x) { return inked(x, x, top, bottom); });
        right = follow(right, 1, width - 1, i == 0 ? farX : farX / 4, [&](int x) { return inked(x, x, top, bottom); });
        top = follow(top, -1, 0, i == 0 ? farY : farY / 4, [&](int y) { return inked(left, right, y, y); });
        bottom = follow(bottom, 1, height - 1, i == 0 ? farY : farY / 4, [&](int y) { return inked(left, right, y, y); });
    }

    const QRectF result(QPointF(static_cast<double>(left) / width - MARGIN, static_cast<double>(top) / height - MARGIN),
                        QPointF(static_cast<double>(right + 1) / width + MARGIN, static_cast<double>(bottom + 1) / height + MARGIN));

    return result & QRectF(0, 0, 1, 1);
}
