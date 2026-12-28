#include "TestDriver.h"

#include "Asker.h"
#include "ModelStore.h"
#include "Trainer.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTimer>

#include <cstdio>
#include <functional>

// Time until the intro is over, in milliseconds
static const int INTRO_MS = 3500;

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

TestDriver::TestDriver(QQmlApplicationEngine *engine_ptr, ModelStore *models_ptr, Trainer *trainer_ptr, Asker *asker_ptr)
    : m_engine_ptr(engine_ptr)
    , m_models_ptr(models_ptr)
    , m_trainer_ptr(trainer_ptr)
    , m_asker_ptr(asker_ptr)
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
