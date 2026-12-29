#include "TestDriver.h"

#include "Asker.h"
#include "ModelStore.h"
#include "PageReader.h"
#include "Trainer.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMouseEvent>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTimer>

#include <cstdio>
#include <functional>

// Time until the intro is over, in milliseconds
static const int INTRO_MS = 3500;
// Time until reading pages is stopped, in milliseconds
static const int STOP_MS = 6000;

/*
 * Writes a line to the console.
 *
 * Parameters:
 * - text: Text.
 */
static void say(const QString &text)
{
    std::printf("%s\n", text.toUtf8().constData());
    std::fflush(stdout);
}

/*
 * Handles events for a while.
 *
 * Parameters:
 * - milliseconds: Time.
 */
static void pause(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

/*
 * Waits for something.
 *
 * Parameters:
 * - done: Tells whether it happened.
 * - seconds: Longest time.
 *
 * Returns: True when it happened.
 */
static bool waitFor(const std::function<bool()> &done, int seconds)
{
    QElapsedTimer timer;
    timer.start();

    while (!done() && timer.elapsed() < seconds * 1000LL)
    {
        pause(50);
    }

    return done();
}

TestDriver::TestDriver(QQmlApplicationEngine *engine_ptr, ModelStore *models_ptr, Trainer *trainer_ptr, Asker *asker_ptr, PageReader *pages_ptr)
    : m_engine_ptr(engine_ptr)
    , m_models_ptr(models_ptr)
    , m_trainer_ptr(trainer_ptr)
    , m_asker_ptr(asker_ptr)
    , m_pages_ptr(pages_ptr)
{
    QTimer::singleShot(INTRO_MS, this, &TestDriver::run);
}

void TestDriver::run()
{
    const QString cpuOnly = qEnvironmentVariable("BINDERMIND_CPU_ONLY");

    if (!cpuOnly.isEmpty())
    {
        m_engine_ptr->singletonInstance<QObject *>("BinderMind.Core", "Settings")->setProperty("cpuOnly", cpuOnly == QLatin1String("1"));
    }

    const QString model = qEnvironmentVariable("BINDERMIND_MODEL");
    const QStringList names = m_models_ptr->names();
    say(QStringLiteral("models: ") + names.join(QStringLiteral(" | ")));

    for (int i = 0; i < names.size() && !model.isEmpty(); ++i)
    {
        m_models_ptr->setCurrent(i);

        if (m_models_ptr->info().id == model)
        {
            break;
        }
    }

    say(QStringLiteral("model: %1, installed %2, %3").arg(m_models_ptr->info().id).arg(m_models_ptr->installed()).arg(m_models_ptr->advice()));

    if (qEnvironmentVariable("BINDERMIND_DOWNLOAD") == QLatin1String("1"))
    {
        testDownload();
    }

    const QString path = qEnvironmentVariable("BINDERMIND_ADD");

    if (!path.isEmpty())
    {
        const int before = m_trainer_ptr->count();
        m_trainer_ptr->add({ QUrl::fromLocalFile(path) });
        waitFor([this, before]()
        {
            return m_trainer_ptr->count() > before || m_trainer_ptr->training();
        }, 10);
        waitFor([this]()
        {
            return !m_trainer_ptr->training();
        }, 300);
    }

    const QStringList pages = qEnvironmentVariable("BINDERMIND_SCAN").split(QLatin1Char('|'), Qt::SkipEmptyParts);

    if (!pages.isEmpty())
    {
        testPages(pages);
    }

    say(QStringLiteral("training: ") + m_trainer_ptr->status() + m_trainer_ptr->error());

    for (int i = 0; i < m_trainer_ptr->count(); ++i)
    {
        const QModelIndex index = m_trainer_ptr->index(i);
        say(QStringLiteral("  %1: %2 pieces %3").arg(index.data(Trainer::TitleRole).toString()).arg(index.data(Trainer::PiecesRole).toInt())
                .arg(index.data(Trainer::MessageRole).toString()));
    }

    const QStringList questions = qEnvironmentVariable("BINDERMIND_ASK").split(QLatin1Char('|'), Qt::SkipEmptyParts);

    for (const QString &question : questions)
    {
        QElapsedTimer timer;
        timer.start();
        say(QStringLiteral("\nquestion: %1 (accepted %2)").arg(question).arg(m_asker_ptr->ask(question)));
        const QModelIndex index = m_asker_ptr->index(m_asker_ptr->count() - 1);
        QElapsedTimer shown;
        shown.start();
        waitFor([this, &index, &shown]()
        {
            // Tokens and time have to change while the model works
            if (shown.elapsed() >= 1000)
            {
                shown.restart();
                say(QStringLiteral("  running: ") + index.data(Asker::StatsRole).toString());
            }

            return !m_asker_ptr->busy();
        }, 600);
        QString html = index.data(Asker::AnswerRole).toString();
        html = html.mid(html.indexOf(QLatin1String("<body")));
        say(html.remove(QRegularExpression(QStringLiteral("<[^>]*>"))).trimmed());
        const QVariantList sources = index.data(Asker::SourcesRole).toList();

        for (const QVariant &source : sources)
        {
            say(QStringLiteral("  source: ") + source.toMap().value(QStringLiteral("title")).toString() + QLatin1Char(' ')
                + source.toMap().value(QStringLiteral("place")).toString());
        }

        say(QStringLiteral("  %1 s %2").arg(timer.elapsed() / 1000.0).arg(index.data(Asker::MessageRole).toString()));
        say(QStringLiteral("  stats: ") + index.data(Asker::StatsRole).toString());
    }

    if (!qEnvironmentVariable("BINDERMIND_SHOTS").isEmpty())
    {
        for (const bool dark : { false, true })
        {
            const QString suffix = dark ? QStringLiteral("-dark") : QString();
            QObject *settings_ptr = m_engine_ptr->singletonInstance<QObject *>("BinderMind.Core", "Settings");
            settings_ptr->setProperty("darkMode", dark);
            shoot("", QStringLiteral("main") + suffix, true);
            shoot("openTrain", QStringLiteral("train") + suffix);
            shoot("openScan", QStringLiteral("scan") + suffix);
            shoot("openAsk", QStringLiteral("ask") + suffix);
            shoot("openSettings", QStringLiteral("settings") + suffix);
            shoot("openHelp", QStringLiteral("help") + suffix);
            shoot("openAbout", QStringLiteral("about") + suffix);
            shoot("openExit", QStringLiteral("exit") + suffix);
            settings_ptr->setProperty("darkMode", false);
        }
    }

    QCoreApplication::quit();
}

void TestDriver::testPages(const QStringList &files)
{
    connect(m_pages_ptr, &PageReader::notice, this, [](const QString &text)
    {
        say(QStringLiteral("notice: ") + text);
    });

    if (!m_models_ptr->visionInstalled())
    {
        m_models_ptr->downloadVision();
        waitFor([this]()
        {
            return !m_models_ptr->downloading();
        }, 1800);
        say(QStringLiteral("file for pictures: installed %1, status '%2'").arg(m_models_ptr->visionInstalled()).arg(m_models_ptr->status()));
    }

    QList<QUrl> urls;

    for (const QString &file : files)
    {
        urls.append(QUrl::fromLocalFile(file));
    }

    m_pages_ptr->add(urls);
    QElapsedTimer timer;
    // Stopping in the middle leaves the page unread
    m_pages_ptr->read();
    pause(STOP_MS);
    timer.start();
    m_pages_ptr->stop();
    waitFor([this]()
    {
        return !m_pages_ptr->busy();
    }, 120);
    say(QStringLiteral("stopped after %1 ms, unread %2 of %3").arg(timer.elapsed()).arg(m_pages_ptr->unread()).arg(m_pages_ptr->count()));
    timer.start();
    m_pages_ptr->read();
    say(QStringLiteral("pages: %1, question accepted meanwhile %2").arg(m_pages_ptr->count()).arg(m_asker_ptr->ask(QStringLiteral("Now?"))));
    waitFor([this]()
    {
        return !m_pages_ptr->busy();
    }, 3600);

    for (int i = 0; i < m_pages_ptr->count(); ++i)
    {
        const QModelIndex index = m_pages_ptr->index(i);
        say(QStringLiteral("--- %1, state %2 %3\n%4").arg(index.data(PageReader::NameRole).toString()).arg(index.data(PageReader::StateRole).toInt())
                .arg(index.data(PageReader::MessageRole).toString(), index.data(PageReader::TextRole).toString()));
    }

    say(QStringLiteral("--- %1 s, title '%2'").arg(timer.elapsed() / 1000.0).arg(m_pages_ptr->suggestedTitle()));

    if (!qEnvironmentVariable("BINDERMIND_SHOTS").isEmpty())
    {
        testFrame();
        shoot("openScan", QStringLiteral("scan-read"));
    }

    const int before = m_trainer_ptr->count();
    say(QStringLiteral("saved: %1").arg(m_pages_ptr->save(m_pages_ptr->suggestedTitle())));
    waitFor([this, before]()
    {
        return m_trainer_ptr->count() > before;
    }, 10);
    waitFor([this]()
    {
        return !m_trainer_ptr->training();
    }, 60);
}

void TestDriver::testFrame()
{
    QVariant result;
    QMetaObject::invokeMethod(m_engine_ptr->rootObjects().constFirst(), "openScan", Q_RETURN_ARG(QVariant, result));
    QQuickWindow *window_ptr = qobject_cast<QQuickWindow *>(result.value<QObject *>());
    pause(2000);

    if (window_ptr == nullptr)
    {
        say(QStringLiteral("frame: no window"));

        return;
    }

    window_ptr->setProperty("framing", true);
    QQuickItem *item_ptr = window_ptr->findChild<QQuickItem *>(QStringLiteral("framer"));
    const QPointF from = item_ptr->mapToScene(QPointF(item_ptr->width() * 0.55, item_ptr->height() * 0.83));
    const QPointF to = item_ptr->mapToScene(QPointF(item_ptr->width() * 0.8, item_ptr->height() * 0.92));
    const auto send = [window_ptr](QEvent::Type type, const QPointF &point, Qt::MouseButton button, Qt::MouseButtons buttons)
    {
        QMouseEvent event(type, point, window_ptr->mapToGlobal(point), button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(window_ptr, &event);
        pause(100);
    };
    send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    send(QEvent::MouseMove, (from + to) / 2, Qt::NoButton, Qt::LeftButton);
    send(QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    const QModelIndex index = m_pages_ptr->index(0);
    say(QStringLiteral("frame: %1 pictures, text\n%2").arg(index.data(PageReader::PicturesRole).toList().size()).arg(index.data(PageReader::TextRole).toString()));
}

void TestDriver::testDownload()
{
    m_models_ptr->download();
    waitFor([this]()
    {
        return m_models_ptr->progress() > 0.1 || !m_models_ptr->downloading();
    }, 600);
    m_models_ptr->cancel();
    const double part = m_models_ptr->progress();
    say(QStringLiteral("cancelled at %1, partial %2, status '%3'").arg(part).arg(m_models_ptr->partial()).arg(m_models_ptr->status()));
    m_models_ptr->download();
    pause(200);
    say(QStringLiteral("continued at %1").arg(m_models_ptr->progress()));
    waitFor([this]()
    {
        return !m_models_ptr->downloading();
    }, 1800);
    say(QStringLiteral("installed %1, failed %2, status '%3'").arg(m_models_ptr->installed()).arg(m_models_ptr->failed()).arg(m_models_ptr->status()));
    m_asker_ptr->ask(QStringLiteral("Say hello."));
    waitFor([this]()
    {
        return !m_asker_ptr->busy();
    }, 300);
    say(QStringLiteral("answer has %1 characters").arg(m_asker_ptr->index(0).data(Asker::AnswerRole).toString().size()));
    // The model is loaded, so its file has to be released first
    m_models_ptr->remove();
    say(QStringLiteral("deleted: installed %1, failed %2").arg(m_models_ptr->installed()).arg(m_models_ptr->failed()));
}

void TestDriver::shoot(const char *function_ptr, const QString &name, bool keep)
{
    QObject *root_ptr = m_engine_ptr->rootObjects().value(0);
    QQuickWindow *window_ptr = qobject_cast<QQuickWindow *>(root_ptr);

    if (*function_ptr != '\0')
    {
        QVariant opened;
        QMetaObject::invokeMethod(root_ptr, function_ptr, Q_RETURN_ARG(QVariant, opened));
        window_ptr = qobject_cast<QQuickWindow *>(opened.value<QObject *>());
    }

    if (window_ptr == nullptr)
    {
        say(QStringLiteral("FAILED: no window ") + name);

        return;
    }

    pause(900);
    const QDir folder(qEnvironmentVariable("BINDERMIND_SHOTS"));
    say(QStringLiteral("picture %1: %2").arg(name).arg(window_ptr->grabWindow().save(folder.filePath(name + QStringLiteral(".png")))));

    if (!keep)
    {
        window_ptr->close();
        pause(100);
    }
}
