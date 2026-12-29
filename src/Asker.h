#pragma once

#include "AnswerStats.h"
#include "AskPrompt.h"
#include "KnowledgeBase.h"
#include "LocalModel.h"
#include "ModelStore.h"

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <memory>

// Answers questions: looks for fitting pieces of the knowledge and lets the chosen language model write
// the answer in a background thread. The object is also the conversation shown in the window "Ask".
// The conversation is only kept in memory.
class Asker : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool blocked READ blocked NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)

public:
    // Values of an entry
    enum Role
    {
        QuestionRole = Qt::UserRole,
        AnswerRole,
        SourcesRole,
        MessageRole,
        StatsRole
    };

    /*
     * Creates the conversation.
     *
     * Parameters:
     * - models_ptr: Chosen model.
     * - settings_ptr: Use of the graphics card.
     * - parent_ptr: Owning QObject.
     */
    Asker(ModelStore *models_ptr, const Settings *settings_ptr, QObject *parent_ptr = nullptr);

    /*
     * Gives up a running answer and frees the model.
     */
    ~Asker() override;

    /*
     * Returns: Number of questions.
     *
     * Parameters:
     * - parent: Not used.
     */
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;

    /*
     * Returns: Value of an entry.
     *
     * Parameters:
     * - index: Entry.
     * - role: Value.
     */
    QVariant data(const QModelIndex &index, int role) const override;

    /*
     * Returns: Names of the values for QML.
     */
    QHash<int, QByteArray> roleNames() const override;

    /*
     * Returns: Number of questions.
     */
    int count() const;

    /*
     * Returns: True while a question is being answered.
     */
    bool busy() const;

    /*
     * Returns: True while pages are read, which needs the memory of the model.
     */
    bool blocked() const;

    /*
     * Allows questions or not.
     *
     * Parameters:
     * - blocked: True when nothing can be asked.
     */
    void setBlocked(bool blocked);

    /*
     * Returns: Number of processor cores. More threads than cores would make a model slower.
     */
    static int coreCount();

    /*
     * Returns: What is being done, for the user.
     */
    QString status() const;

    /*
     * Asks a question.
     *
     * Parameters:
     * - question: Question.
     *
     * Returns: False when it cannot be asked now.
     */
    Q_INVOKABLE bool ask(const QString &question);

    /*
     * Gives up the running answer. What is written already stays.
     */
    Q_INVOKABLE void stop();

    /*
     * Starts a new conversation.
     */
    Q_INVOKABLE void clear();

    /*
     * Copies an answer to the clipboard.
     *
     * Parameters:
     * - row: Entry.
     */
    Q_INVOKABLE void copy(int row) const;

    /*
     * Opens the file of a source in its program.
     *
     * Parameters:
     * - path: File.
     *
     * Returns: False when the file is gone or cannot be opened.
     */
    Q_INVOKABLE bool openSource(const QString &path) const;

    /*
     * Frees the model and waits for it, so its file can be deleted.
     */
    void release();

signals:
    // The conversation or the state changed
    void changed();
    // An answer is complete
    void answered();

private:
    // Question with its answer
    struct Entry
    {
        // Question and answer
        Exchange exchange;
        // Pieces of the knowledge the model got
        QList<Passage> sources;
        // Remark or error below the answer
        QString message;
        // Tokens and time
        AnswerStats stats;
        // The answer counts for the next questions
        bool usable = false;
    };

    // Everything the background thread needs for a question
    struct Job
    {
        // Question
        QString question;
        // Earlier questions and answers
        QList<Exchange> history;
        // Model
        ModelInfo model;
        // File of the model
        QString path;
        // The model must not use the graphics card
        bool cpuOnly = false;
        // Tells to give up
        std::shared_ptr<std::atomic_bool> stop_ptr;
        // Number of the question
        int serial = 0;
        // Runs since the question was asked
        QElapsedTimer clock;
    };

    /*
     * Answers a question; runs in the background thread.
     *
     * Parameters:
     * - job: Question.
     */
    void work(const Job &job);

    /*
     * Loads the model of a question unless it is loaded; runs in the background thread.
     *
     * Parameters:
     * - job: Question.
     *
     * Returns: False when it failed or was given up.
     */
    bool load(const Job &job);

    /*
     * Runs a function in the thread of the user interface, unless the question was given up meanwhile.
     *
     * Parameters:
     * - serial: Number of the question.
     * - function: Function.
     */
    void post(int serial, const std::function<void()> &function);

    /*
     * Shows what is being done.
     *
     * Parameters:
     * - text: Text for the user, empty when nothing is done.
     */
    void setStatus(const QString &text);

    /*
     * Ends the running question.
     *
     * Parameters:
     * - result: How the answer ended.
     * - elapsed: Time since the question was asked, in milliseconds.
     */
    void finish(LocalModel::Result result, qint64 elapsed);

    /*
     * Tells the views that the last entry changed.
     *
     * Parameters:
     * - roles: Changed values.
     */
    void touch(const QList<int> &roles);

    // Chosen model
    ModelStore *m_models_ptr;
    // Settings
    const Settings *m_settings_ptr;
    // Object that lives in the background thread
    QObject *m_worker_ptr;
    // Background thread
    QThread m_thread;
    // Model; belongs to the background thread
    LocalModel m_model;
    // The model was loaded for the processor only; belongs to the background thread
    bool m_cpuOnly;
    // Knowledge; belongs to the background thread
    std::unique_ptr<KnowledgeBase> m_knowledge_ptr;
    // Conversation
    QList<Entry> m_entries;
    // Tells the running question to give up
    std::shared_ptr<std::atomic_bool> m_stop_ptr;
    // Number of the last question, so late results are ignored
    int m_serial;
    // A question is being answered
    bool m_busy;
    // Pages are read
    bool m_blocked;
    // What is being done
    QString m_status;
    // Collects pieces of the answer, because the formatting takes time
    QTimer m_textTimer;
    // Runs since the last question was asked
    QElapsedTimer m_clock;
    // Shows tokens and time while a question is being answered
    QTimer m_statsTimer;
    // Frees the memory of the model when nothing was asked for a while
    QTimer m_idleTimer;
};
