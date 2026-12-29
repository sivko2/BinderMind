#include "Asker.h"

#include "AnswerText.h"
#include "TextExtractor.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QFileInfo>
#include <QGuiApplication>
#include <QUrl>

#include <windows.h>

#include <vector>

// Number of pieces of the knowledge a model gets
static const int PASSAGES = 6;
// Longest question, in characters
static const int MAX_QUESTION = 4000;
// Time between two updates of the answer, in milliseconds
static const int TEXT_MS = 100;
// Time between two updates of the tokens and the time, in milliseconds
static const int STATS_MS = 100;
// Time after which an unused model is freed, in milliseconds
static const int IDLE_MS = 5 * 60 * 1000;

int Asker::coreCount()
{
    DWORD size = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &size);
    std::vector<char> buffer(size);
    int count = 0;

    if (size > 0 && GetLogicalProcessorInformationEx(RelationProcessorCore,
                                                     reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(buffer.data()), &size))
    {
        for (DWORD at = 0; at < size; ++count)
        {
            at += reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(buffer.data() + at)->Size;
        }
    }

    return qMax(1, count);
}

Asker::Asker(ModelStore *models_ptr, const Settings *settings_ptr, QObject *parent_ptr)
    : QAbstractListModel(parent_ptr)
    , m_models_ptr(models_ptr)
    , m_settings_ptr(settings_ptr)
    , m_worker_ptr(new QObject)
    , m_cpuOnly(false)
    , m_serial(0)
    , m_busy(false)
    , m_blocked(false)
{
    m_textTimer.setSingleShot(true);
    m_textTimer.setInterval(TEXT_MS);
    connect(&m_textTimer, &QTimer::timeout, this, [this]()
    {
        touch({ AnswerRole });
    });
    m_statsTimer.setInterval(STATS_MS);
    connect(&m_statsTimer, &QTimer::timeout, this, [this]()
    {
        m_entries.last().stats.elapsed = m_clock.elapsed();
        touch({ StatsRole });
    });
    m_idleTimer.setSingleShot(true);
    m_idleTimer.setInterval(IDLE_MS);
    connect(&m_idleTimer, &QTimer::timeout, this, &Asker::release);
    connect(models_ptr, &ModelStore::releaseRequested, this, &Asker::release);
    connect(settings_ptr, &Settings::cpuOnlyChanged, this, [this]()
    {
        // A running answer is finished first; the next question loads the model again
        if (!m_busy)
        {
            release();
        }
    });
    m_worker_ptr->moveToThread(&m_thread);
    m_thread.start();
}

Asker::~Asker()
{
    release();
    m_thread.quit();
    m_thread.wait();
    delete m_worker_ptr;
}

int Asker::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant Asker::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_entries.size())
    {
        return QVariant();
    }

    const Entry &entry = m_entries.at(index.row());

    switch (role)
    {
    case QuestionRole:
        return entry.exchange.question;

    case AnswerRole:
        return entry.exchange.answer.isEmpty() ? QString() : AnswerText::toHtml(entry.exchange.answer);

    case SourcesRole:
    {
        QVariantList list;

        for (const Passage &passage : entry.sources)
        {
            list.append(QVariantMap { { QStringLiteral("title"), passage.title }, { QStringLiteral("place"), passage.place },
                                      { QStringLiteral("text"), passage.text }, { QStringLiteral("path"), passage.path } });
        }

        return list;
    }

    case MessageRole:
        return entry.message;

    case StatsRole:
        return entry.stats.text();

    default:
        return QVariant();
    }
}

QHash<int, QByteArray> Asker::roleNames() const
{
    return { { QuestionRole, "question" }, { AnswerRole, "answer" }, { SourcesRole, "sources" }, { MessageRole, "message" },
             { StatsRole, "stats" } };
}

int Asker::count() const
{
    return static_cast<int>(m_entries.size());
}

bool Asker::busy() const
{
    return m_busy;
}

bool Asker::blocked() const
{
    return m_blocked;
}

void Asker::setBlocked(bool blocked)
{
    m_blocked = blocked;
    emit changed();
}

QString Asker::status() const
{
    return m_status;
}

bool Asker::ask(const QString &question)
{
    const QString text = question.trimmed().left(MAX_QUESTION);

    if (m_busy || m_blocked || text.isEmpty() || !m_models_ptr->installed() || !m_models_ptr->supported())
    {
        return false;
    }

    Job job;
    job.question = text;
    job.model = m_models_ptr->info();
    job.path = m_models_ptr->path();
    job.cpuOnly = m_settings_ptr->cpuOnly();
    job.stop_ptr = std::make_shared<std::atomic_bool>(false);
    job.serial = ++m_serial;
    m_clock.start();
    job.clock = m_clock;

    for (const Entry &entry : std::as_const(m_entries))
    {
        if (entry.usable)
        {
            job.history.append(entry.exchange);
        }
    }

    Entry entry;
    entry.exchange.question = text;
    beginInsertRows(QModelIndex(), count(), count());
    m_entries.append(entry);
    endInsertRows();
    m_stop_ptr = job.stop_ptr;
    m_busy = true;
    m_statsTimer.start();
    m_idleTimer.stop();
    setStatus(tr("Looking for knowledge..."));
    QMetaObject::invokeMethod(m_worker_ptr, [this, job]()
    {
        work(job);
    });

    return true;
}

void Asker::stop()
{
    if (m_stop_ptr)
    {
        *m_stop_ptr = true;
    }
}

void Asker::clear()
{
    stop();
    // Results of the running question are ignored
    ++m_serial;
    m_textTimer.stop();
    m_statsTimer.stop();
    beginResetModel();
    m_entries.clear();
    endResetModel();
    m_busy = false;
    m_idleTimer.start();
    setStatus(QString());
}

void Asker::copy(int row) const
{
    if (row >= 0 && row < m_entries.size())
    {
        QGuiApplication::clipboard()->setText(m_entries.at(row).exchange.answer);
    }
}

bool Asker::openSource(const QString &path) const
{
    // Only documents, never programs
    return TextExtractor::canRead(path) && QFileInfo(path).isFile() && QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void Asker::release()
{
    stop();
    QMetaObject::invokeMethod(m_worker_ptr, [this]()
    {
        m_model.unload();
        m_knowledge_ptr.reset();
    }, Qt::BlockingQueuedConnection);
}

void Asker::work(const Job &job)
{
    LocalModel::Result result = LocalModel::Failed;

    // The driver of a graphics card reports its errors as exceptions
    try
    {
        if (!m_knowledge_ptr)
        {
            m_knowledge_ptr = std::make_unique<KnowledgeBase>();
            m_knowledge_ptr->open(KnowledgeBase::defaultPath());
        }

        const QList<Passage> passages = m_knowledge_ptr->search(AskPrompt::searchText(job.question, job.history), PASSAGES);
        post(job.serial, [this, passages]()
        {
            m_entries.last().sources = passages;
            touch({ SourcesRole });
        });

        if (load(job))
        {
            post(job.serial, [this]()
            {
                setStatus(tr("Thinking..."));
            });
            QList<QPair<QString, QString>> history;

            for (const Exchange &exchange : job.history)
            {
                history.append({ exchange.question, exchange.answer });
            }

            result = m_model.answer(AskPrompt::instructions(), history, AskPrompt::question(job.question, passages),
                                    [this, &job](const QString &text)
            {
                post(job.serial, [this, text]()
                {
                    if (m_entries.constLast().exchange.answer.isEmpty())
                    {
                        setStatus(tr("Writing..."));
                    }

                    m_entries.last().exchange.answer += text;

                    if (!m_textTimer.isActive())
                    {
                        m_textTimer.start();
                    }
                });
            }, [this, &job](int request, int response)
            {
                post(job.serial, [this, request, response, time = job.clock.elapsed()]()
                {
                    m_entries.last().stats.count(request, response, time);
                });
            }, [&job]()
            {
                return job.stop_ptr->load();
            });
        }
        else if (*job.stop_ptr)
        {
            result = LocalModel::Stopped;
        }
    }
    catch (const std::exception &)
    {
        result = LocalModel::Failed;
    }

    const qint64 elapsed = job.clock.elapsed();

    // A failed model is loaded again next time
    if (result == LocalModel::Failed)
    {
        m_model.unload();
    }

    post(job.serial, [this, result, elapsed]()
    {
        finish(result, elapsed);
    });
}

bool Asker::load(const Job &job)
{
    if (m_model.path() == job.path && m_cpuOnly == job.cpuOnly)
    {
        return true;
    }

    post(job.serial, [this, name = job.model.name]()
    {
        setStatus(tr("Loading %1...").arg(name));
    });
    const auto stop = [&job]()
    {
        return job.stop_ptr->load();
    };
    // Its memory is needed for the new one
    m_model.unload();
    m_cpuOnly = job.cpuOnly;
    const int threads = coreCount();
    const QString gpu = job.cpuOnly ? QString() : LocalModel::findGpu(job.model.memory);

    if (!gpu.isEmpty() && m_model.load(job.path, job.model.format, threads, gpu, stop))
    {
        return true;
    }

    return !stop() && m_model.load(job.path, job.model.format, threads, QString(), stop);
}

void Asker::post(int serial, const std::function<void()> &function)
{
    QMetaObject::invokeMethod(this, [this, serial, function]()
    {
        if (serial == m_serial && m_busy)
        {
            function();
        }
    }, Qt::QueuedConnection);
}

void Asker::setStatus(const QString &text)
{
    m_status = text;
    emit changed();
}

void Asker::finish(LocalModel::Result result, qint64 elapsed)
{
    Entry &entry = m_entries.last();
    entry.stats.elapsed = elapsed;
    entry.usable = !entry.exchange.answer.trimmed().isEmpty();

    switch (result)
    {
    case LocalModel::Complete:
        entry.message = entry.usable ? QString() : tr("The model gave no answer. Try to ask in another way.");
        break;

    case LocalModel::Cut:
        entry.message = tr("The answer was too long and ends here. Ask for the rest.");
        break;

    case LocalModel::Stopped:
        entry.message = tr("Stopped.");
        break;

    case LocalModel::TooLong:
        entry.message = tr("The question is too long.");
        break;

    case LocalModel::Failed:
        entry.message = tr("The model could not be used. Close other programs to free memory, or choose a smaller model in the settings.");
        break;
    }

    m_textTimer.stop();
    m_statsTimer.stop();
    touch({ AnswerRole, MessageRole, StatsRole });
    m_busy = false;
    m_idleTimer.start();
    setStatus(QString());

    if (result == LocalModel::Complete || result == LocalModel::Cut)
    {
        emit answered();
    }
}

void Asker::touch(const QList<int> &roles)
{
    if (!m_entries.isEmpty())
    {
        const QModelIndex last = index(count() - 1);
        emit dataChanged(last, last, roles);
    }
}
