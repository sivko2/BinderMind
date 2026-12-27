#include "Trainer.h"

#include "TextExtractor.h"

#include <QDirIterator>
#include <QFileInfo>

// Time between two updates of the list, in milliseconds
static const int REFRESH_MS = 300;

Trainer::Trainer(QObject *parent_ptr)
    : QAbstractListModel(parent_ptr)
    , m_worker_ptr(new QObject)
    , m_stop(false)
    , m_training(false)
{
    if (!m_knowledge.open(KnowledgeBase::defaultPath()))
    {
        m_error = m_knowledge.lastError();
    }

    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(REFRESH_MS);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Trainer::refresh);
    m_worker_ptr->moveToThread(&m_thread);
    m_thread.start(QThread::LowPriority);
    QMetaObject::invokeMethod(m_worker_ptr, [this]()
    {
        m_background_ptr = std::make_unique<KnowledgeBase>();
        m_background_ptr->open(KnowledgeBase::defaultPath());
    });
    refresh();
    start();
}

Trainer::~Trainer()
{
    m_stop = true;
    // The connection has to be closed by its own thread
    QMetaObject::invokeMethod(m_worker_ptr, [this]()
    {
        m_background_ptr.reset();
    }, Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
    delete m_worker_ptr;
}

int Trainer::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant Trainer::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_items.size())
    {
        return QVariant();
    }

    const KnowledgeItem &item = m_items.at(index.row());

    switch (role)
    {
    case IdRole:
        return item.id;

    case NoteRole:
        return item.kind == KnowledgeItem::Note;

    case TitleRole:
        return item.title;

    case PathRole:
        return QDir::toNativeSeparators(item.path);

    case StateRole:
        return static_cast<int>(item.state);

    case MessageRole:
        return item.message;

    case PiecesRole:
        return item.pieces;

    default:
        return QVariant();
    }
}

QHash<int, QByteArray> Trainer::roleNames() const
{
    return { { IdRole, "itemId" }, { NoteRole, "isNote" }, { TitleRole, "title" }, { PathRole, "path" },
             { StateRole, "trainingState" }, { MessageRole, "message" }, { PiecesRole, "pieces" } };
}

int Trainer::count() const
{
    return static_cast<int>(m_items.size());
}

int Trainer::trained() const
{
    return static_cast<int>(std::count_if(m_items.begin(), m_items.end(), [](const KnowledgeItem &item)
    {
        return item.state == KnowledgeItem::Trained;
    }));
}

int Trainer::failures() const
{
    return static_cast<int>(std::count_if(m_items.begin(), m_items.end(), [](const KnowledgeItem &item)
    {
        return item.state == KnowledgeItem::Failed;
    }));
}

bool Trainer::training() const
{
    return m_training;
}

QString Trainer::status() const
{
    if (m_training)
    {
        return tr("Training: %1 of %2 done").arg(trained() + failures()).arg(count());
    }

    if (m_items.isEmpty())
    {
        return tr("Nothing trained yet");
    }

    if (failures() > 0)
    {
        return tr("%1 trained, %2 could not be read").arg(trained()).arg(failures());
    }

    return count() == 1 ? tr("1 document or note trained") : tr("%1 documents and notes trained").arg(trained());
}

QString Trainer::error() const
{
    return m_error;
}

QStringList Trainer::nameFilters() const
{
    return { tr("Documents (%1)").arg(QStringLiteral("*.") + TextExtractor::suffixes().join(QStringLiteral(" *."))) };
}

void Trainer::add(const QList<QUrl> &urls)
{
    QStringList paths;

    for (const QUrl &url : urls)
    {
        if (url.isLocalFile())
        {
            paths.append(url.toLocalFile());
        }
    }

    // Looking through a folder can take a while
    QMetaObject::invokeMethod(m_worker_ptr, [this, paths]()
    {
        int added = 0;
        int skipped = 0;
        bool ok = true;

        for (const QString &path : paths)
        {
            if (!QFileInfo(path).isDir())
            {
                const bool readable = TextExtractor::canRead(path);
                ok = ok && (!readable || m_background_ptr->addFile(path));
                added += readable ? 1 : 0;
                skipped += readable ? 0 : 1;

                continue;
            }

            // Hidden folders and links are left out
            QDirIterator files(path, QDir::Files, QDirIterator::Subdirectories);

            while (ok && !m_stop && files.hasNext())
            {
                const QString file = files.next();

                if (TextExtractor::canRead(file))
                {
                    ok = m_background_ptr->addFile(file);
                    ++added;
                }
            }
        }

        const QString error = ok ? QString() : m_background_ptr->lastError();
        QMetaObject::invokeMethod(this, [this, added, skipped, error]()
        {
            m_error = error;

            if (skipped > 0)
            {
                emit notice(tr("%1 file(s) of a kind that cannot be read were left out.").arg(skipped));
            }
            else if (added == 0)
            {
                emit notice(tr("No documents were found that can be read."));
            }

            refresh();
            start();
        });
    });
}

void Trainer::saveNote(qint64 id, const QString &title, const QString &body)
{
    applied(m_knowledge.saveNote(id, title.trimmed(), body));
}

QVariantMap Trainer::note(qint64 id)
{
    const KnowledgeItem item = m_knowledge.item(id);

    return { { QStringLiteral("title"), item.title }, { QStringLiteral("body"), item.body } };
}

void Trainer::remove(qint64 id)
{
    applied(m_knowledge.remove(id));
}

void Trainer::trainAgain()
{
    if (m_knowledge.markChanged() == 0)
    {
        emit notice(tr("Everything is up to date."));
    }

    applied(true);
}

void Trainer::refresh()
{
    const QList<KnowledgeItem> items = m_knowledge.items();
    const bool same = items.size() == m_items.size() && std::equal(items.begin(), items.end(), m_items.begin(),
                                                                   [](const KnowledgeItem &left, const KnowledgeItem &right)
    {
        return left.id == right.id;
    });

    // The list stays where the user scrolled to
    if (same)
    {
        m_items = items;

        if (!m_items.isEmpty())
        {
            emit dataChanged(index(0), index(count() - 1));
        }
    }
    else
    {
        beginResetModel();
        m_items = items;
        endResetModel();
    }

    emit changed();
}

void Trainer::start()
{
    const bool waiting = std::any_of(m_items.begin(), m_items.end(), [](const KnowledgeItem &item)
    {
        return item.state == KnowledgeItem::Waiting;
    });

    if (m_training || !waiting)
    {
        return;
    }

    m_training = true;
    emit changed();
    QMetaObject::invokeMethod(m_worker_ptr, [this]()
    {
        step();
    });
}

void Trainer::step()
{
    if (m_stop || !m_background_ptr)
    {
        return;
    }

    KnowledgeItem item = m_background_ptr->nextWaiting();
    bool ok = true;

    if (item.id != 0)
    {
        QString error;
        QList<TextPart> parts;

        if (item.kind == KnowledgeItem::Note)
        {
            parts.append({ QString(), item.body });
        }
        else
        {
            // Taken before reading: a change during the training is noticed later
            const QFileInfo file(item.path);
            item.size = file.size();
            item.modified = file.lastModified().toMSecsSinceEpoch();
            parts = TextExtractor::read(item.path, error);
        }

        if (error.isEmpty())
        {
            ok = m_background_ptr->finish(item, TextChunker::split(parts));
        }
        else
        {
            ok = m_background_ptr->fail(item, item.pieces > 0 ? tr("%1 What was trained before is kept.").arg(error) : error);
        }
    }

    const QString error = ok ? QString() : m_background_ptr->lastError();
    const bool done = item.id == 0 || !ok;
    QMetaObject::invokeMethod(this, [this, done, error]()
    {
        if (!error.isEmpty())
        {
            m_error = error;
        }

        if (!done)
        {
            if (!m_refreshTimer.isActive())
            {
                m_refreshTimer.start();
            }

            return;
        }

        m_refreshTimer.stop();
        m_training = false;
        refresh();

        if (error.isEmpty())
        {
            // Something may have been added in the meantime
            start();

            if (!m_training)
            {
                emit finished();
            }
        }
    });

    if (!done)
    {
        // Other work of the thread gets its turn between two documents
        QMetaObject::invokeMethod(m_worker_ptr, [this]()
        {
            step();
        }, Qt::QueuedConnection);
    }
}

void Trainer::applied(bool ok)
{
    m_error = ok ? QString() : m_knowledge.lastError();
    refresh();
    start();
}
