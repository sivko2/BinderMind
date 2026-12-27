#pragma once

#include "TextChunker.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>

// Document or note the user gave to BinderMind
struct KnowledgeItem
{
    // Where the text comes from
    enum Kind
    {
        File,
        Note
    };

    // Progress of the training
    enum State
    {
        Waiting,
        Trained,
        Failed
    };

    // Number in the database
    qint64 id = 0;
    // Where the text comes from
    Kind kind = File;
    // Name of the file or title of the note
    QString title;
    // File; empty for a note
    QString path;
    // Text of a note
    QString body;
    // Progress of the training
    State state = Waiting;
    // Reason for a failure, or a remark
    QString message;
    // Number of pieces
    int pieces = 0;
    // Size of the file when it was read, in bytes
    qint64 size = 0;
    // Last change of the file when it was read, in milliseconds since 1970
    qint64 modified = 0;
    // Raised by every change, so a training that is under way notices it
    int revision = 0;
};

// Piece of knowledge that fits a question
struct Passage
{
    // Document or note
    qint64 item = 0;
    // Its name
    QString title;
    // Its file; empty for a note
    QString path;
    // Place inside the document
    QString place;
    // Text
    QString text;
};

// The knowledge of the user: documents and notes, cut into pieces and indexed for full-text search in a
// SQLite database on this computer. An object belongs to one thread; several objects can use the same file.
class KnowledgeBase
{
    Q_DECLARE_TR_FUNCTIONS(KnowledgeBase)

public:
    KnowledgeBase();
    ~KnowledgeBase();
    KnowledgeBase(const KnowledgeBase &) = delete;
    KnowledgeBase &operator=(const KnowledgeBase &) = delete;

    /*
     * Returns: Database file of the user.
     */
    static QString defaultPath();

    /*
     * Opens the database and creates its tables when they are missing.
     *
     * Parameters:
     * - path: Database file.
     *
     * Returns: False on failure.
     */
    bool open(const QString &path);

    /*
     * Returns: Text of the last error.
     */
    QString lastError() const;

    /*
     * Returns: All documents and notes by name.
     */
    QList<KnowledgeItem> items();

    /*
     * Reads one document or note.
     *
     * Parameters:
     * - id: Number.
     *
     * Returns: The item; its id is 0 when there is none.
     */
    KnowledgeItem item(qint64 id);

    /*
     * Returns: Next item to be trained; its id is 0 when there is none.
     */
    KnowledgeItem nextWaiting();

    /*
     * Adds a file, or marks a known one to be trained again.
     *
     * Parameters:
     * - path: File.
     *
     * Returns: False on failure.
     */
    bool addFile(const QString &path);

    /*
     * Adds or changes a note.
     *
     * Parameters:
     * - id: Number of the note, 0 for a new one.
     * - title: Title.
     * - body: Text.
     *
     * Returns: False on failure.
     */
    bool saveNote(qint64 id, const QString &title, const QString &body);

    /*
     * Deletes a document or note with its pieces. The file itself is not touched.
     *
     * Parameters:
     * - id: Number.
     *
     * Returns: False on failure.
     */
    bool remove(qint64 id);

    /*
     * Marks files that changed since they were read, and failed ones, to be trained again.
     *
     * Returns: Number of marked files.
     */
    int markChanged();

    /*
     * Replaces the pieces of an item and marks it as trained. Does nothing when the item was deleted or changed meanwhile.
     *
     * Parameters:
     * - item: Item as it was read by nextWaiting, with the new size and time of the file.
     * - pieces: Pieces.
     *
     * Returns: False on failure.
     */
    bool finish(const KnowledgeItem &item, const QList<TextPart> &pieces);

    /*
     * Marks an item as failed. Pieces of an earlier training are kept.
     *
     * Parameters:
     * - item: Item as it was read by nextWaiting.
     * - message: Reason for the user.
     *
     * Returns: False on failure.
     */
    bool fail(const KnowledgeItem &item, const QString &message);

    /*
     * Finds the pieces that fit a question best.
     *
     * Parameters:
     * - question: Question in any language.
     * - limit: Largest number of pieces.
     *
     * Returns: Pieces, the best one first.
     */
    QList<Passage> search(const QString &question, int limit);

    /*
     * Finds the words of a question that are worth looking for.
     *
     * Parameters:
     * - question: Question.
     *
     * Returns: Words in lower case, without common ones and repetitions.
     */
    static QStringList searchTerms(const QString &question);

    /*
     * Writes the search expression for words. The ends of longer words are left open, because they change in many languages.
     *
     * Parameters:
     * - terms: Words from searchTerms.
     *
     * Returns: Expression for the full-text search of SQLite.
     */
    static QString matchExpression(const QStringList &terms);

private:
    /*
     * Runs a statement.
     *
     * Parameters:
     * - sql: Statement.
     * - values: Values of its placeholders.
     *
     * Returns: False on failure.
     */
    bool run(const QString &sql, const QVariantList &values = {});

    /*
     * Reads items.
     *
     * Parameters:
     * - condition: End of the statement.
     * - values: Values of its placeholders.
     *
     * Returns: Items.
     */
    QList<KnowledgeItem> readItems(const QString &condition, const QVariantList &values = {});

    // Name of the connection
    QString m_name;
    // Connection
    QSqlDatabase m_database;
    // Text of the last error
    QString m_error;
};
