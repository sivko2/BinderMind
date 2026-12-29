#include "PageReader.h"

#include "PageText.h"
#include "Scanner.h"

#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QStandardPaths>

#include <algorithm>

#ifdef BINDERMIND_TEST
static const char *const FOLDER = "/BinderMindTest/scans";
#else
// Below the local application data, which is not copied to a cloud (installer/BinderMind.iss knows it)
static const char *const FOLDER = "/BinderMind/scans";
#endif

// Longest side of the picture the model gets, in points: letters of an A4 page stay readable
static const int MODEL_SIDE = 2400;
// Longest side of a picture in the window without a wanted size, in points
static const int VIEW_SIDE = 1600;
// Memory for looking at a page, in addition to the model and its file, in bytes
static const qint64 PAGE_MEMORY = 500LL * 1000 * 1000;
// Time between two updates of the text, in milliseconds
static const int TEXT_MS = 200;
// Smallest side of a picture on a page, as part of the page
static const double LEAST_PICTURE = 0.01;
// Largest number of pages in the list
static const int MAX_PAGES = 500;

PageReader::PageReader(ModelStore *models_ptr, const Settings *settings_ptr, Asker *asker_ptr, QObject *parent_ptr)
    : QAbstractListModel(parent_ptr)
    , m_models_ptr(models_ptr)
    , m_settings_ptr(settings_ptr)
    , m_asker_ptr(asker_ptr)
    , m_worker_ptr(new QObject)
    , m_processor(false)
    , m_lastId(0)
    , m_lastScan(0)
    , m_scanning(false)
    , m_busy(false)
{
    connect(models_ptr, &ModelStore::releaseRequested, this, &PageReader::release);
    m_worker_ptr->moveToThread(&m_thread);
    m_thread.start();
}

PageReader::~PageReader()
{
    release();
    m_thread.quit();
    m_thread.wait();
    delete m_worker_ptr;
}

int PageReader::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant PageReader::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_pages.size())
    {
        return QVariant();
    }

    const Page &page = m_pages.at(index.row());

    switch (role)
    {
    case NameRole:
        return page.name;

    case PictureRole:
        // The turns make QML load a turned picture again
        return QStringLiteral("image://pages/%1/%2").arg(page.id).arg(page.source.turns);

    case StateRole:
        return static_cast<int>(page.state);

    case MessageRole:
        return page.message;

    case TextRole:
        return page.text;

    case PicturesRole:
    {
        QVariantList list;

        for (const PagePicture &picture : page.pictures)
        {
            // Without its mark in the text a picture does not count
            if (page.text.contains(QLatin1Char('(') + PageText::pictureName(picture.number) + QLatin1Char(')')))
            {
                list.append(QVariantMap { { QStringLiteral("number"), picture.number }, { QStringLiteral("area"), picture.area } });
            }
        }

        return list;
    }

    default:
        return QVariant();
    }
}

QHash<int, QByteArray> PageReader::roleNames() const
{
    return { { NameRole, "name" }, { PictureRole, "picture" }, { StateRole, "pageState" }, { MessageRole, "message" }, { TextRole, "pageText" },
             { PicturesRole, "pictures" } };
}

int PageReader::count() const
{
    return static_cast<int>(m_pages.size());
}

int PageReader::unread() const
{
    return static_cast<int>(std::count_if(m_pages.begin(), m_pages.end(), [](const Page &page)
    {
        return page.state != Done;
    }));
}

int PageReader::written() const
{
    return static_cast<int>(std::count_if(m_pages.begin(), m_pages.end(), [](const Page &page)
    {
        return page.state != Reading && !page.text.trimmed().isEmpty();
    }));
}

bool PageReader::busy() const
{
    return m_busy;
}

QString PageReader::status() const
{
    return m_status;
}

QString PageReader::suggestedTitle() const
{
    for (const Page &page : m_pages)
    {
        if (page.state == Done && !page.text.trimmed().isEmpty())
        {
            return PageText::title(page.text);
        }
    }

    return QString();
}

QStringList PageReader::nameFilters() const
{
    return { tr("Pictures and PDF files (%1)").arg(QStringLiteral("*.") + PageImage::suffixes().join(QStringLiteral(" *."))) };
}

QImage PageReader::picture(int id, int side) const
{
    PageSource source;
    {
        const QMutexLocker lock(&m_mutex);
        const int row = find(id);

        if (row < 0)
        {
            return QImage();
        }

        source = m_pages.at(row).source;
    }

    return PageImage::load(source, side);
}

void PageReader::scan(QWindow *window_ptr)
{
    if (m_scanning)
    {
        return;
    }

    // The scan window handles events, so a second click could come in
    m_scanning = true;
    QString error;
    const QStringList files = Scanner::scan(window_ptr, m_scans.path(), QStringLiteral("scan-%1").arg(++m_lastScan), error);
    m_scanning = false;

    if (!error.isEmpty())
    {
        emit notice(error);
    }

    append(files, true);
}

void PageReader::add(const QList<QUrl> &urls)
{
    QStringList files;

    for (const QUrl &url : urls)
    {
        if (url.isLocalFile())
        {
            files.append(url.toLocalFile());
        }
    }

    append(files, false);
}

void PageReader::append(const QStringList &files, bool scanned)
{
    QList<Page> pages;
    int failed = 0;
    bool full = false;

    for (const QString &file : files)
    {
        const QList<PageSource> sources = PageImage::find(file);
        failed += sources.isEmpty() ? 1 : 0;

        for (const PageSource &source : sources)
        {
            if (count() + pages.size() >= MAX_PAGES)
            {
                full = true;

                break;
            }

            Page page;
            page.id = ++m_lastId;
            page.source = source;
            page.name = scanned ? tr("Scanned page %1").arg(page.id) : QFileInfo(file).fileName();

            if (sources.size() > 1)
            {
                page.name += tr(", page %1").arg(source.page + 1);
            }

            pages.append(page);
        }
    }

    if (failed > 0)
    {
        emit notice(tr("%1 file(s) could not be opened. Pictures (JPEG, PNG, BMP) and PDF files without a password can be read.").arg(failed));
    }
    else if (full)
    {
        emit notice(tr("Only %1 pages fit into the list. Save them first, then add the rest.").arg(MAX_PAGES));
    }

    if (!pages.isEmpty())
    {
        beginInsertRows(QModelIndex(), count(), count() + static_cast<int>(pages.size()) - 1);
        {
            const QMutexLocker lock(&m_mutex);
            m_pages.append(pages);
        }
        endInsertRows();
        emit changed();
    }
}

void PageReader::turn(int row)
{
    if (row < 0 || row >= count() || m_pages.at(row).state == Reading)
    {
        return;
    }

    {
        const QMutexLocker lock(&m_mutex);
        m_pages[row].source.turns = (m_pages.at(row).source.turns + 1) % 4;

        // The pictures turn with the page
        for (PagePicture &picture : m_pages[row].pictures)
        {
            const QRectF area = picture.area;
            picture.area = QRectF(1 - area.bottom(), area.left(), area.height(), area.width());
        }
    }
    touch(row);
}

void PageReader::remove(int row)
{
    if (row < 0 || row >= count() || m_pages.at(row).state == Reading)
    {
        return;
    }

    const QString path = m_pages.at(row).source.path;
    beginRemoveRows(QModelIndex(), row, row);
    {
        const QMutexLocker lock(&m_mutex);
        m_pages.removeAt(row);
    }
    endRemoveRows();

    // Only pictures from the scanner belong to BinderMind
    if (m_scans.isValid() && QFileInfo(path).absolutePath() == QFileInfo(m_scans.path()).absoluteFilePath())
    {
        QFile::remove(path);
    }

    emit changed();
}

void PageReader::setText(int row, const QString &text)
{
    if (row >= 0 && row < count() && m_pages.at(row).state != Reading && m_pages.at(row).text != text)
    {
        m_pages[row].text = text;

        // Typed by hand counts as read
        if (m_pages.at(row).state != Done && !text.trimmed().isEmpty())
        {
            m_pages[row].state = Done;
            m_pages[row].message.clear();
        }

        touch(row);
        emit changed();
    }
}

QString PageReader::addPicture(int row, const QRectF &area)
{
    const QRectF inside = area.normalized() & QRectF(0, 0, 1, 1);

    if (row < 0 || row >= count() || m_pages.at(row).state == Reading || inside.width() < LEAST_PICTURE || inside.height() < LEAST_PICTURE)
    {
        return QString();
    }

    Page &page = m_pages[row];
    const int number = page.pictures.isEmpty() ? 1 : page.pictures.constLast().number + 1;
    page.pictures.append({ number, inside });

    return PageText::mark(number, tr("Picture"));
}

void PageReader::read()
{
    if (m_busy)
    {
        return;
    }

    if (m_asker_ptr->busy())
    {
        emit notice(tr("A question is being answered. Read the pages when the answer is complete."));

        return;
    }

    // Failed pages get another chance
    for (int i = 0; i < count(); ++i)
    {
        if (m_pages.at(i).state == Failed)
        {
            m_pages[i].state = Waiting;
            touch(i);
        }
    }

    // Two models would not fit into the memory
    m_asker_ptr->release();
    m_asker_ptr->setBlocked(true);
    m_busy = true;
    next();
}

void PageReader::readAgain(int row)
{
    if (row < 0 || row >= count() || m_busy)
    {
        return;
    }

    // Keeps the text when nothing can be read now
    if (m_asker_ptr->busy())
    {
        read();

        return;
    }

    m_pages[row].state = Waiting;
    m_pages[row].text.clear();
    m_pages[row].pictures.clear();
    m_pages[row].message.clear();
    touch(row);
    emit textChanged(row);
    read();
}

void PageReader::stop()
{
    if (m_stop_ptr)
    {
        *m_stop_ptr = true;
    }
}

bool PageReader::save(const QString &title)
{
    QList<PageContent> pages;

    for (const Page &page : std::as_const(m_pages))
    {
        if (!page.text.trimmed().isEmpty())
        {
            pages.append({ page.source, page.text, page.pictures });
        }
    }

    if (m_busy || pages.isEmpty() || title.trimmed().isEmpty())
    {
        return false;
    }

    // An earlier file with the same name is kept
    const QString start = folder() + QLatin1Char('/') + PageText::fileName(title);
    QString path = start + QStringLiteral(".pdf");

    for (int i = 2; QFileInfo::exists(path); ++i)
    {
        path = QStringLiteral("%1 (%2).pdf").arg(start).arg(i);
    }

    QDir().mkpath(folder());
    // Cutting out the pictures of many pages takes a while
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = PagePdf::write(path, title, QDate::currentDate(), pages);
    QGuiApplication::restoreOverrideCursor();

    if (!ok)
    {
        QFile::remove(path);
        emit notice(tr("The file cannot be written: %1").arg(QDir::toNativeSeparators(path)));

        return false;
    }

    while (!m_pages.isEmpty())
    {
        remove(count() - 1);
    }

    emit saved(QUrl::fromLocalFile(path));
    emit notice(tr("Saved as \u201C%1\u201D and added to the training.").arg(QFileInfo(path).fileName()));

    return true;
}

void PageReader::openFolder() const
{
    QDir().mkpath(folder());
    QDesktopServices::openUrl(QUrl::fromLocalFile(folder()));
}

QString PageReader::folder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1String(FOLDER);
}

void PageReader::release()
{
    stop();
    QMetaObject::invokeMethod(m_worker_ptr, [this]()
    {
        m_model.unload();
        m_processor = false;
    }, Qt::BlockingQueuedConnection);
}

void PageReader::next()
{
    const auto page = std::find_if(m_pages.begin(), m_pages.end(), [](const Page &entry)
    {
        return entry.state == Waiting;
    });

    if (page == m_pages.end())
    {
        end(true);

        return;
    }

    if (!m_models_ptr->supported() || !m_models_ptr->installed() || !m_models_ptr->visionInstalled())
    {
        emit notice(tr("The chosen language model cannot read pages, or is not downloaded."));
        end(false);

        return;
    }

    page->state = Reading;
    page->message.clear();
    page->text.clear();
    page->pictures.clear();
    const int row = static_cast<int>(page - m_pages.begin());
    touch(row);
    emit textChanged(row);

    Job job;
    job.id = page->id;
    job.source = page->source;
    job.model = m_models_ptr->info();
    job.path = m_models_ptr->path();
    job.vision = m_models_ptr->visionPath();
    job.cpuOnly = m_settings_ptr->cpuOnly();
    job.stop_ptr = std::make_shared<std::atomic_bool>(false);
    m_stop_ptr = job.stop_ptr;
    setStatus(tr("Looking at page %1 of %2...").arg(row + 1).arg(count()));
    QMetaObject::invokeMethod(m_worker_ptr, [this, job]()
    {
        work(job);
    });
}

void PageReader::end(bool complete)
{
    m_busy = false;
    m_stop_ptr.reset();
    // The memory is free for questions again
    release();
    m_asker_ptr->setBlocked(false);
    setStatus(QString());

    if (complete)
    {
        emit finished();
    }
}

void PageReader::work(const Job &job)
{
    Outcome outcome = NoPicture;
    QString text;
    QList<QRectF> areas;
    const QImage picture = PageImage::load(job.source, MODEL_SIDE);

    if (!picture.isNull())
    {
        outcome = look(job, picture, job.cpuOnly || m_processor, text, areas);

        // The memory of the graphics card may only run out while the model works
        if (outcome == NoModel && !m_processor)
        {
            text.clear();
            outcome = look(job, picture, true, text, areas);
        }
    }

    QMetaObject::invokeMethod(this, [this, id = job.id, outcome, text, areas]()
    {
        finish(id, outcome, text, areas);
    });
}

PageReader::Outcome PageReader::look(const Job &job, const QImage &picture, bool processor, QString &text, QList<QRectF> &areas)
{
    LocalModel::Result result = LocalModel::Failed;
    qsizetype loop = -1;

    // The driver of a graphics card reports its errors as exceptions
    try
    {
        if (load(job, processor))
        {
            QElapsedTimer shown;
            shown.start();
            result = m_model.look(PageText::instructions(), picture, PageText::request(), [this, &job, &text, &loop, &shown](const QString &more)
            {
                text += more;

                if (shown.elapsed() < TEXT_MS)
                {
                    return;
                }

                shown.restart();
                loop = PageText::findLoop(text);
                QMetaObject::invokeMethod(this, [this, id = job.id, text]()
                {
                    show(id, text);
                });
            }, [&job, &loop]()
            {
                return job.stop_ptr->load() || loop >= 0;
            });
        }
    }
    catch (const std::exception &)
    {
        result = LocalModel::Failed;
    }

    if (*job.stop_ptr)
    {
        return GivenUp;
    }

    if (result == LocalModel::Failed || result == LocalModel::TooLong)
    {
        m_model.unload();

        return NoModel;
    }

    loop = PageText::findLoop(text);
    text = PageText::clean(loop >= 0 ? text.left(loop) : text);

    if (loop >= 0)
    {
        return Repeated;
    }

    areas = findPictures(job, picture, text);

    if (*job.stop_ptr)
    {
        return GivenUp;
    }

    text = PageText::placeMarks(text, areas);

    return result == LocalModel::Cut ? TooMuch : Read;
}

QList<QRectF> PageReader::findPictures(const Job &job, const QImage &picture, const QString &text)
{
    const QStringList descriptions = PageText::pictures(text);

    if (descriptions.isEmpty())
    {
        return {};
    }

    QMetaObject::invokeMethod(this, [this]()
    {
        setStatus(tr("Looking for the pictures of the page..."));
    });
    const bool rowsFirst = job.model.format == LocalModel::Gemma || job.model.format == LocalModel::GemmaLarge;
    QString answer;

    // The text is worth keeping when this fails
    try
    {
        m_model.lookAgain(PageText::findRequest(descriptions, rowsFirst), [&answer](const QString &more)
        {
            answer += more;
        }, [&job]()
        {
            return job.stop_ptr->load();
        });
    }
    catch (const std::exception &)
    {
        m_model.unload();
    }

    QList<QRectF> result = PageText::areas(answer, static_cast<int>(descriptions.size()));

    for (QRectF &area : result)
    {
        area = PageImage::fit(picture, area);
    }

    return result;
}

bool PageReader::load(const Job &job, bool processor)
{
    if (m_model.path() == job.path && m_processor == processor)
    {
        return true;
    }

    QMetaObject::invokeMethod(this, [this, name = job.model.name]()
    {
        setStatus(tr("Loading %1...").arg(name));
    });
    const auto stop = [&job]()
    {
        return job.stop_ptr->load();
    };
    m_model.unload();
    m_processor = processor;
    const int threads = Asker::coreCount();
    const QString gpu = processor ? QString() : LocalModel::findGpu(job.model.memory + job.model.visionSize + PAGE_MEMORY);

    if (!gpu.isEmpty() && m_model.load(job.path, job.model.format, threads, gpu, stop, job.vision))
    {
        return true;
    }

    m_processor = true;

    return !stop() && m_model.load(job.path, job.model.format, threads, QString(), stop, job.vision);
}

void PageReader::show(int id, const QString &text)
{
    const int row = find(id);

    if (row >= 0 && m_pages.at(row).state == Reading)
    {
        m_pages[row].text = text;
        setStatus(tr("Writing the text of page %1 of %2...").arg(row + 1).arg(count()));
        emit textChanged(row);
    }
}

void PageReader::finish(int id, Outcome outcome, const QString &text, const QList<QRectF> &areas)
{
    const int row = find(id);

    if (row < 0)
    {
        end(false);

        return;
    }

    Page &page = m_pages[row];
    page.state = Done;
    page.text = text;

    for (qsizetype i = 0; i < areas.size(); ++i)
    {
        if (!areas.at(i).isEmpty())
        {
            page.pictures.append({ static_cast<int>(i) + 1, areas.at(i) });
        }
    }

    switch (outcome)
    {
    case Read:
        page.message = text.isEmpty() ? tr("The page is empty") : QString();
        break;

    case TooMuch:
        page.message = tr("The page has a lot of text; its end is missing");
        break;

    case Repeated:
        page.message = tr("The end was hard to read; compare it with the page");
        break;

    case NoPicture:
        page.state = Failed;
        page.message = tr("The picture cannot be opened");
        break;

    case NoModel:
        page.state = Failed;
        page.text.clear();
        page.message = tr("The model could not be used");
        break;

    case GivenUp:
        page.state = Waiting;
        page.text.clear();
        break;
    }

    touch(row);
    emit textChanged(row);

    if (outcome == NoModel)
    {
        emit notice(tr("The model could not be used. Close other programs to free memory, or choose a smaller model in the settings."));
    }

    // Without a model the other pages would fail, too
    if (outcome == NoModel || outcome == GivenUp)
    {
        end(false);
    }
    else
    {
        next();
    }
}

int PageReader::find(int id) const
{
    for (int i = 0; i < m_pages.size(); ++i)
    {
        if (m_pages.at(i).id == id)
        {
            return i;
        }
    }

    return -1;
}

void PageReader::touch(int row)
{
    emit dataChanged(index(row), index(row));
}

void PageReader::setStatus(const QString &text)
{
    m_status = text;
    emit changed();
}

PagePictures::PagePictures(const PageReader *reader_ptr)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_reader_ptr(reader_ptr)
{
}

QImage PagePictures::requestImage(const QString &id, QSize *size_ptr, const QSize &wanted)
{
    const int side = qMax(wanted.width(), wanted.height());
    const QImage picture = m_reader_ptr->picture(id.section(QLatin1Char('/'), 0, 0).toInt(), side > 0 ? side : VIEW_SIDE);

    if (size_ptr != nullptr)
    {
        *size_ptr = picture.size();
    }

    return picture;
}
