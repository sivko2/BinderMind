#pragma once

#include "KnowledgeBase.h"

#include <QAbstractListModel>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <atomic>
#include <memory>

// Trains BinderMind: reads the documents and notes of the user in the background and adds them to the
// knowledge. The object is also the list of documents and notes for the training window.
class Trainer : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int trained READ trained NOTIFY changed)
    Q_PROPERTY(int failures READ failures NOTIFY changed)
    Q_PROPERTY(bool training READ training NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QStringList nameFilters READ nameFilters CONSTANT)

public:
    // Values of an entry
    enum Role
    {
        IdRole = Qt::UserRole,
        NoteRole,
        TitleRole,
        PathRole,
        StateRole,
        MessageRole,
        PiecesRole
    };

    /*
     * Opens the knowledge and goes on with everything that waits.
     *
     * Parameters:
     * - parent_ptr: Owning QObject.
     */
    explicit Trainer(QObject *parent_ptr = nullptr);

    /*
     * Stops after the document that is being read.
     */
    ~Trainer() override;

    /*
     * Returns: Number of documents and notes.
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
     * Returns: Number of documents and notes.
     */
    int count() const;

    /*
     * Returns: Number of trained documents and notes.
     */
    int trained() const;

    /*
     * Returns: Number of documents that could not be read.
     */
    int failures() const;

    /*
     * Returns: True while documents are read.
     */
    bool training() const;

    /*
     * Returns: State of the training for the user.
     */
    QString status() const;

    /*
     * Returns: Error of the database, empty when everything is fine.
     */
    QString error() const;

    /*
     * Returns: Filters for the file dialog.
     */
    QStringList nameFilters() const;

    /*
     * Adds files and folders with everything in them that can be read.
     *
     * Parameters:
     * - urls: Files and folders.
     */
    Q_INVOKABLE void add(const QList<QUrl> &urls);

    /*
     * Adds or changes a note.
     *
     * Parameters:
     * - id: Number of the note, 0 for a new one.
     * - title: Title.
     * - body: Text.
     */
    Q_INVOKABLE void saveNote(qint64 id, const QString &title, const QString &body);

    /*
     * Reads a note.
     *
     * Parameters:
     * - id: Number.
     *
     * Returns: Map with "title" and "body".
     */
    Q_INVOKABLE QVariantMap note(qint64 id);

    /*
     * Forgets a document or note. The file itself is not touched.
     *
     * Parameters:
     * - id: Number.
     */
    Q_INVOKABLE void remove(qint64 id);

    /*
     * Reads files that changed, and those that failed, again.
     */
    Q_INVOKABLE void trainAgain();

signals:
    // The list or the state changed
    void changed();
    // Everything that waited is trained
    void finished();
    // Short message for the user
    void notice(const QString &text);

private:
    /*
     * Reads the list again.
     */
    void refresh();

    /*
     * Trains everything that waits.
     */
    void start();

    /*
     * Trains one document in the background thread and then goes on with the next one.
     */
    void step();

    /*
     * Shows an error of the database when a change failed, then reads the list and starts the training.
     *
     * Parameters:
     * - ok: False when the change failed.
     */
    void applied(bool ok);

    // Knowledge for the user interface
    KnowledgeBase m_knowledge;
    // Knowledge for the background thread; lives there
    std::unique_ptr<KnowledgeBase> m_background_ptr;
    // Object that lives in the background thread
    QObject *m_worker_ptr;
    // Background thread
    QThread m_thread;
    // Tells the background thread to give up
    std::atomic_bool m_stop;
    // Documents and notes
    QList<KnowledgeItem> m_items;
    // The training runs
    bool m_training;
    // Error of the database
    QString m_error;
    // Collects changes of the list while many documents are read
    QTimer m_refreshTimer;
};
