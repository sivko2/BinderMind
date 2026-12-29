#include "ModelStore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QLocale>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QThread>

#include <algorithm>

// Where the models come from
static const char *const SERVER = "https://huggingface.co/";

#ifdef BINDERMIND_TEST
static const char *const FOLDER = "/BinderMindTest/models";
#else
// Below the local application data (installer/BinderMind.iss removes it)
static const char *const FOLDER = "/BinderMind/models";
#endif

// Ending of a file that is not complete
static const char *const PART = ".part";
// Longest silence of the server, in milliseconds
static const int TIMEOUT_MS = 60000;
// Largest number of redirects
static const int MAX_REDIRECTS = 5;
// Data waiting in memory, in bytes
static const qint64 BUFFER = 8 * 1024 * 1024;
// Space that stays free on the disk, in bytes
static const qint64 SPARE_SPACE = 1024LL * 1024 * 1024;

/*
 * Checks where a download may go.
 *
 * Parameters:
 * - url: Address.
 *
 * Returns: True for Hugging Face and its download servers.
 */
static bool isAllowed(const QUrl &url)
{
    const QString host = url.host().toLower();
    const bool known = (host == QLatin1String("huggingface.co") || host.endsWith(QLatin1String(".huggingface.co"))
                        || host.endsWith(QLatin1String(".hf.co"))) && url.port(443) == 443;

    return url.scheme() == QLatin1String("https") && known && url.userInfo().isEmpty();
}

/*
 * Formats a size for the user.
 *
 * Parameters:
 * - bytes: Size.
 *
 * Returns: Text in GB.
 */
static QString gigabytes(qint64 bytes)
{
    return QStringLiteral("%1 GB").arg(QLocale().toString(bytes / 1e9, 'f', 1));
}

ModelStore::ModelStore(Settings *settings_ptr, const Hardware &hardware, QObject *parent_ptr)
    : QObject(parent_ptr)
    , m_settings_ptr(settings_ptr)
    , m_hardware(hardware)
    , m_current(0)
    , m_downloading(false)
    , m_vision(false)
    , m_checking(false)
    , m_serial(0)
    , m_announced(-1)
    , m_failed(false)
{
    refresh();
    // Other models suit the processor than the graphics card
    connect(settings_ptr, &Settings::cpuOnlyChanged, this, [this]()
    {
        const QString before = info().id;
        refresh();
        const bool other = info().id != before;

        if (other)
        {
            // The text was about the model before
            m_status.clear();
            m_failed = false;
        }

        emit changed();

        if (other)
        {
            emit modelChanged();
        }
    });
}

ModelStore::~ModelStore()
{
    blockSignals(true);
    cancel();
}

bool ModelStore::supported() const
{
    static const bool result = LocalModel::supported();

    return result;
}

QStringList ModelStore::names() const
{
    QStringList result;

    for (const ModelInfo &model : m_models)
    {
        const QString text = m_recommended.contains(model.id) ? tr("%1 - recommended (download %2, memory %3)")
                                                              : tr("%1 (download %2, memory %3)");
        result.append(text.arg(model.name, gigabytes(model.size), gigabytes(model.memory)));
    }

    return result;
}

int ModelStore::current() const
{
    return m_current;
}

void ModelStore::setCurrent(int index)
{
    // A running download belongs to the chosen model
    if (index < 0 || index >= m_models.size() || index == m_current || m_downloading)
    {
        return;
    }

    m_current = index;
    m_settings_ptr->setModel(info().id);
    m_status.clear();
    m_failed = false;
    emit changed();
    emit modelChanged();
}

const ModelInfo &ModelStore::info() const
{
    return m_models.at(m_current);
}

QString ModelStore::name() const
{
    return info().name;
}

QString ModelStore::advice() const
{
    switch (ModelCatalog::place(info(), usable()))
    {
    case ModelCatalog::OnGraphics:
        return tr("Suits this computer: it runs fast on the graphics card.");

    case ModelCatalog::OnProcessor:
        return tr("Suits this computer: it runs on the processor, so answers take a while.");

    case ModelCatalog::Nowhere:
        break;
    }

    return tr("This model is large for this computer. It will be slow or may not start.");
}

Hardware ModelStore::usable() const
{
    Hardware result = m_hardware;

    if (m_settings_ptr->cpuOnly())
    {
        result.gpu = 0;
    }

    return result;
}

QString ModelStore::folder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1String(FOLDER) + QLatin1Char('/');
}

QString ModelStore::path() const
{
    return folder() + info().file;
}

void ModelStore::refresh()
{
    const QString chosen = m_settings_ptr->model();
    const Hardware hardware = usable();
    const QList<ModelInfo> best = ModelCatalog::best(hardware);
    const QList<ModelInfo> offered = ModelCatalog::offered(hardware);
    m_models.clear();
    m_recommended.clear();

    for (const ModelInfo &model : best)
    {
        // On a weak computer even the smallest model of a family may be too large
        if (ModelCatalog::place(model, hardware) != ModelCatalog::Nowhere)
        {
            m_recommended.append(model.id);
        }
    }

    for (const ModelInfo &model : ModelCatalog::all())
    {
        const bool suits = std::any_of(offered.begin(), offered.end(), [&model](const ModelInfo &other)
        {
            return other.id == model.id;
        });

        if (suits || model.id == chosen || QFileInfo::exists(folder() + model.file) || QFileInfo::exists(folder() + model.file + QLatin1String(PART)))
        {
            m_models.append(model);
        }
    }

    m_current = 0;

    for (int i = 0; i < m_models.size(); ++i)
    {
        if (m_models.at(i).id == chosen)
        {
            m_current = i;

            break;
        }

        // Until the user chooses a known model, the best one of the first family
        if (m_models.at(i).id == best.constFirst().id)
        {
            m_current = i;
        }
    }
}

bool ModelStore::installed() const
{
    return QFileInfo(path()).size() == info().size;
}

bool ModelStore::partial() const
{
    return QFileInfo::exists(path() + QLatin1String(PART));
}

bool ModelStore::downloading() const
{
    return m_downloading;
}

bool ModelStore::checking() const
{
    return m_checking;
}

double ModelStore::progress() const
{
    const QString name = m_downloading ? m_file.fileName() : path() + QLatin1String(PART);
    const qint64 size = m_file.isOpen() ? m_file.size() : QFileInfo(name).size();

    return qBound(0.0, static_cast<double>(size) / static_cast<double>(m_downloading ? wantedSize() : info().size), 1.0);
}

bool ModelStore::canSee() const
{
    return info().canSee();
}

QString ModelStore::visionPath() const
{
    // The files have the same name for several models
    return folder() + info().id + QStringLiteral("-vision.gguf");
}

bool ModelStore::visionInstalled() const
{
    return canSee() && QFileInfo(visionPath()).size() == info().visionSize;
}

bool ModelStore::visionPartial() const
{
    return canSee() && QFileInfo::exists(visionPath() + QLatin1String(PART));
}

QString ModelStore::visionSize() const
{
    return gigabytes(info().visionSize);
}

qint64 ModelStore::wantedSize() const
{
    return m_vision ? info().visionSize : info().size;
}

QString ModelStore::status() const
{
    return m_status;
}

bool ModelStore::failed() const
{
    return m_failed;
}

void ModelStore::download()
{
    if (!m_downloading && !installed() && supported())
    {
        begin(false);
    }
}

void ModelStore::downloadVision()
{
    if (!m_downloading && canSee() && !visionInstalled() && supported())
    {
        begin(true);
    }
}

void ModelStore::begin(bool vision)
{
    // From now on this is the choice, also when the computer changes
    m_settings_ptr->setModel(info().id);
    ++m_serial;
    m_downloading = true;
    m_vision = vision;
    m_checking = false;
    m_failed = false;
    m_announced = -1;
    m_status.clear();
    m_writeError.clear();
    m_file.setFileName((vision ? visionPath() : path()) + QLatin1String(PART));

    if (!QDir().mkpath(folder()) || !m_file.open(QIODevice::ReadWrite))
    {
        finish(tr("The file cannot be written: %1").arg(m_file.errorString()));

        return;
    }

    if (m_file.size() > wantedSize())
    {
        m_file.resize(0);
    }

    if (QStorageInfo(folder()).bytesAvailable() < wantedSize() - m_file.size() + SPARE_SPACE)
    {
        finish(tr("There is not enough free space on the disk."));

        return;
    }

    m_file.seek(m_file.size());
    emit changed();

    if (m_file.size() == wantedSize())
    {
        verify();

        return;
    }

    request(QUrl(QString::fromLatin1(SERVER) + info().address + (vision ? info().visionFile : info().file)), 0);
}

void ModelStore::cancel()
{
    if (m_downloading)
    {
        finish(QString());
    }
}

void ModelStore::remove()
{
    cancel();
    emit releaseRequested();
    QFile::remove(path() + QLatin1String(PART));

    if (canSee())
    {
        QFile::remove(visionPath() + QLatin1String(PART));
        QFile::remove(visionPath());
    }

    m_failed = QFile::exists(path()) && !QFile::remove(path());
    m_status = m_failed ? tr("The file could not be deleted.") : QString();
    refresh();
    emit changed();
    emit modelChanged();
}

void ModelStore::request(const QUrl &url, int redirects)
{
    if (!isAllowed(url))
    {
        finish(tr("The download was sent to an unknown server and was stopped."));

        return;
    }

    QNetworkRequest request(url);
    // The size and checksum are those of the file itself
    request.setRawHeader("Accept-Encoding", "identity");

    if (m_file.size() > 0)
    {
        request.setRawHeader("Range", "bytes=" + QByteArray::number(m_file.size()) + '-');
    }

    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(TIMEOUT_MS);

    QNetworkReply *reply_ptr = m_network.get(request);
    reply_ptr->setReadBufferSize(BUFFER);
    m_reply_ptr = reply_ptr;
    const int serial = m_serial;
    connect(reply_ptr, &QNetworkReply::readyRead, this, [this, reply_ptr, serial]()
    {
        if (serial == m_serial)
        {
            write(reply_ptr);
        }
    });
    connect(reply_ptr, &QNetworkReply::finished, this, [this, reply_ptr, serial, url, redirects]()
    {
        reply_ptr->deleteLater();

        if (serial != m_serial)
        {
            return;
        }

        const int status = reply_ptr->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray location = reply_ptr->rawHeader("Location");

        if (status >= 301 && status <= 308 && !location.isEmpty() && redirects < MAX_REDIRECTS)
        {
            this->request(url.resolved(QUrl::fromEncoded(location)), redirects + 1);

            return;
        }

        write(reply_ptr);

        if (!m_writeError.isEmpty())
        {
            finish(m_writeError);
        }
        else if (m_file.size() == wantedSize())
        {
            verify();
        }
        else
        {
            finish(tr("The download stopped: %1. Press Continue to go on.")
                       .arg(reply_ptr->error() == QNetworkReply::NoError ? tr("the server sent too little") : reply_ptr->errorString()));
        }
    });
}

void ModelStore::write(QNetworkReply *reply_ptr)
{
    const int status = reply_ptr->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if ((status != 200 && status != 206) || !m_writeError.isEmpty())
    {
        reply_ptr->readAll();

        return;
    }

    // Checked once, before the first byte of this answer is written
    if (!reply_ptr->property("started").toBool())
    {
        reply_ptr->setProperty("started", true);
        const QByteArray start = "bytes " + QByteArray::number(m_file.size()) + '-';

        if (status == 200)
        {
            // The server starts from the beginning
            m_file.resize(0);
            m_file.seek(0);
        }
        else if (!reply_ptr->rawHeader("Content-Range").startsWith(start))
        {
            m_writeError = tr("The server sent another part of the file.");
            reply_ptr->abort();

            return;
        }
    }

    const QByteArray data = reply_ptr->readAll();

    if (m_file.size() + data.size() > wantedSize())
    {
        m_file.resize(0);
        m_writeError = tr("The file is not the expected one and was deleted.");
        reply_ptr->abort();

        return;
    }

    if (m_file.write(data) != data.size() || !m_file.flush())
    {
        m_writeError = tr("The file cannot be written: %1").arg(m_file.errorString());
        reply_ptr->abort();

        return;
    }

    const int thousandths = static_cast<int>(progress() * 1000);

    if (thousandths != m_announced)
    {
        m_announced = thousandths;
        emit changed();
    }
}

void ModelStore::verify()
{
    m_file.close();
    m_checking = true;
    m_status = tr("Checking the file...");
    emit changed();

    const int serial = m_serial;
    m_stop_ptr = std::make_shared<std::atomic_bool>(false);
    auto good_ptr = std::make_shared<std::atomic_bool>(false);
    QThread *thread_ptr = QThread::create([stop_ptr = m_stop_ptr, good_ptr, name = m_file.fileName(), expected = m_vision ? info().visionHash : info().hash]()
    {
        QFile file(name);
        QCryptographicHash hash(QCryptographicHash::Sha256);

        if (!file.open(QIODevice::ReadOnly))
        {
            return;
        }

        while (!file.atEnd() && !*stop_ptr)
        {
            const QByteArray data = file.read(BUFFER);

            if (data.isEmpty())
            {
                return;
            }

            hash.addData(data);
        }

        *good_ptr = !*stop_ptr && hash.result().toHex() == expected;
    });
    connect(thread_ptr, &QThread::finished, thread_ptr, &QObject::deleteLater);
    connect(thread_ptr, &QThread::finished, this, [this, serial, good_ptr]()
    {
        if (serial != m_serial)
        {
            return;
        }

        if (!*good_ptr)
        {
            QFile::remove(m_file.fileName());
            finish(tr("The file is not the expected one and was deleted."));
        }
        else if (!QFile::rename(m_file.fileName(), m_vision ? visionPath() : path()))
        {
            finish(tr("The file cannot be written: %1").arg(m_vision ? visionPath() : path()));
        }
        else
        {
            finish(QString());

            // The model itself stays the same
            if (!m_vision)
            {
                emit modelChanged();
            }
        }
    });
    thread_ptr->start(QThread::LowPriority);
}

void ModelStore::finish(const QString &error)
{
    ++m_serial;
    m_downloading = false;
    m_checking = false;
    m_failed = !error.isEmpty();
    m_status = error;

    if (m_stop_ptr)
    {
        *m_stop_ptr = true;
    }

    if (m_reply_ptr)
    {
        m_reply_ptr->abort();
    }

    m_file.close();
    emit changed();
}
