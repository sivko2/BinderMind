#include "KnowledgeBase.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>
#include <QVariant>

#include <algorithm>

// Database below the local application data (installer/BinderMind.iss asks before it removes it)
#ifdef BINDERMIND_TEST
static const char *const FILE_NAME = "/BinderMindTest/knowledge.db";
#else
static const char *const FILE_NAME = "/BinderMind/knowledge.db";
#endif

// Version of the tables
static const int SCHEMA = 1;
// Largest number of words that are looked for
static const int MAX_TERMS = 32;
// Shortest word whose end is left open
static const int OPEN_LENGTH = 5;
// Shortest word that loses two letters instead of one
static const int LONG_LENGTH = 7;

// Tables and the full-text index, which follows the table of pieces through triggers
static const char *const TABLES[] =
{
    "CREATE TABLE IF NOT EXISTS items (id INTEGER PRIMARY KEY AUTOINCREMENT, kind INTEGER NOT NULL, title TEXT NOT NULL,"
    " path TEXT UNIQUE COLLATE NOCASE, body TEXT NOT NULL DEFAULT '', state INTEGER NOT NULL DEFAULT 0, message TEXT NOT NULL DEFAULT '',"
    " size INTEGER NOT NULL DEFAULT 0, modified INTEGER NOT NULL DEFAULT 0, revision INTEGER NOT NULL DEFAULT 0)",
    "CREATE TABLE IF NOT EXISTS pieces (id INTEGER PRIMARY KEY, item INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,"
    " title TEXT NOT NULL, place TEXT NOT NULL, text TEXT NOT NULL)",
    "CREATE INDEX IF NOT EXISTS pieces_item ON pieces(item)",
    "CREATE VIRTUAL TABLE IF NOT EXISTS search USING fts5(title, text, content='pieces', content_rowid='id',"
    " tokenize='unicode61 remove_diacritics 2')",
    "CREATE TRIGGER IF NOT EXISTS pieces_added AFTER INSERT ON pieces BEGIN"
    " INSERT INTO search(rowid, title, text) VALUES (new.id, new.title, new.text); END",
    "CREATE TRIGGER IF NOT EXISTS pieces_removed AFTER DELETE ON pieces BEGIN"
    " INSERT INTO search(search, rowid, title, text) VALUES ('delete', old.id, old.title, old.text); END"
};

/*
 * Returns: Words that say nothing about the subject of a question, in the languages of our users.
 */
static const QSet<QString> &commonWords()
{
    static const QSet<QString> words = []()
    {
        const QString text = QStringLiteral(
            // English
            "a an and are as at be been but by can could did do does for from had has have how i if in into is it its me my of on or our "
            "should so some tell than that the their them then there these they this to was we were what when where which who why will with "
            "would you your about please explain "
            // Slovenian
            "ali bi bil bila bilo biti brez če da do ga in iz ima imam jaz je jih jo k kaj kako kako kam katera kateri katero kdaj kdo ker ki "
            "kje ko kot la lahko mi moj moja moje na naj ne ni njegov o ob od pa po pod povej pri prosim s se sem si so sta su ta tam te ti to tudi v vse z za zakaj "
            // German
            "aber als am auch auf aus bei bin bis bist das dass dem den der des die dir du ein eine einem einen einer er es für hat ich ihr im "
            "ist kann mein mich mir mit nach nicht oder sein sich sie sind über um und uns von vor wann warum was wenn wer wie wir wird wo zu zum zur");
        const QStringList list = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);

        return QSet<QString>(list.begin(), list.end());
    }();

    return words;
}

KnowledgeBase::KnowledgeBase()
    : m_name(QUuid::createUuid().toString())
{
}

KnowledgeBase::~KnowledgeBase()
{
    if (m_database.isValid())
    {
        m_database.close();
        // The connection must not be in use when it is removed
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_name);
    }
}

QString KnowledgeBase::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1String(FILE_NAME);
}

bool KnowledgeBase::open(const QString &path)
{
    QDir().mkpath(QFileInfo(path).path());
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_name);
    m_database.setDatabaseName(path);
    m_database.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=10000"));

    if (!m_database.open())
    {
        m_error = m_database.lastError().text();

        return false;
    }

    // One object can read while another one writes
    if (!run(QStringLiteral("PRAGMA journal_mode=WAL")) || !run(QStringLiteral("PRAGMA foreign_keys=ON"))
        || !run(QStringLiteral("PRAGMA secure_delete=ON")))
    {
        return false;
    }

    QSqlQuery version(QStringLiteral("PRAGMA user_version"), m_database);

    if (version.next() && version.value(0).toInt() > SCHEMA)
    {
        m_error = tr("The knowledge was written by a newer version of BinderMind.");

        return false;
    }

    version.finish();

    for (const char *const table_ptr : TABLES)
    {
        if (!run(QString::fromLatin1(table_ptr)))
        {
            return false;
        }
    }

    return run(QStringLiteral("PRAGMA user_version=%1").arg(SCHEMA));
}

QString KnowledgeBase::lastError() const
{
    return m_error;
}

QList<KnowledgeItem> KnowledgeBase::items()
{
    return readItems(QStringLiteral("ORDER BY title COLLATE NOCASE, id"));
}

KnowledgeItem KnowledgeBase::item(qint64 id)
{
    return readItems(QStringLiteral("WHERE id = ?"), { id }).value(0);
}

KnowledgeItem KnowledgeBase::nextWaiting()
{
    return readItems(QStringLiteral("WHERE state = 0 ORDER BY id LIMIT 1")).value(0);
}

bool KnowledgeBase::addFile(const QString &path)
{
    const QFileInfo file(path);

    return run(QStringLiteral("INSERT INTO items(kind, title, path) VALUES (?, ?, ?)"
                              " ON CONFLICT(path) DO UPDATE SET state = 0, message = '', revision = revision + 1"),
               { int(KnowledgeItem::File), file.fileName(), QDir::cleanPath(file.absoluteFilePath()) });
}

bool KnowledgeBase::saveNote(qint64 id, const QString &title, const QString &body)
{
    if (id == 0)
    {
        return run(QStringLiteral("INSERT INTO items(kind, title, body) VALUES (?, ?, ?)"), { int(KnowledgeItem::Note), title, body });
    }

    return run(QStringLiteral("UPDATE items SET title = ?, body = ?, state = 0, message = '', revision = revision + 1 WHERE id = ? AND kind = ?"),
               { title, body, id, int(KnowledgeItem::Note) });
}

bool KnowledgeBase::remove(qint64 id)
{
    // The pieces and their index follow
    return run(QStringLiteral("DELETE FROM items WHERE id = ?"), { id });
}

int KnowledgeBase::markChanged()
{
    int count = 0;
    const QList<KnowledgeItem> all = items();
    m_database.transaction();

    for (const KnowledgeItem &item : all)
    {
        const QFileInfo file(item.path);
        const bool changed = item.kind == KnowledgeItem::File
            && (!file.exists() || file.size() != item.size || file.lastModified().toMSecsSinceEpoch() != item.modified);

        if (item.state == KnowledgeItem::Failed || (item.state == KnowledgeItem::Trained && changed))
        {
            run(QStringLiteral("UPDATE items SET state = 0, message = '', revision = revision + 1 WHERE id = ?"), { item.id });
            ++count;
        }
    }

    m_database.commit();

    return count;
}

bool KnowledgeBase::finish(const KnowledgeItem &item, const QList<TextPart> &pieces)
{
    if (!m_database.transaction())
    {
        m_error = m_database.lastError().text();

        return false;
    }

    // The write comes first, so the item cannot change until the end
    QSqlQuery update(m_database);
    update.prepare(QStringLiteral("UPDATE items SET state = 1, message = '', size = ?, modified = ?"
                                  " WHERE id = ? AND state = 0 AND revision = ?"));
    update.addBindValue(item.size);
    update.addBindValue(item.modified);
    update.addBindValue(item.id);
    update.addBindValue(item.revision);
    bool ok = update.exec();

    if (!ok)
    {
        m_error = update.lastError().text();
    }
    else if (update.numRowsAffected() == 0)
    {
        // Deleted, or changed meanwhile: it waits for its next turn
        m_database.rollback();

        return true;
    }

    ok = ok && run(QStringLiteral("DELETE FROM pieces WHERE item = ?"), { item.id });
    QSqlQuery insert(m_database);
    insert.prepare(QStringLiteral("INSERT INTO pieces(item, title, place, text) VALUES (?, ?, ?, ?)"));

    for (qsizetype i = 0; ok && i < pieces.size(); ++i)
    {
        const TextPart &piece = pieces.at(i);
        insert.bindValue(0, item.id);
        insert.bindValue(1, item.title);
        insert.bindValue(2, piece.place.isNull() ? QStringLiteral("") : piece.place);
        insert.bindValue(3, piece.text);
        ok = insert.exec();

        if (!ok)
        {
            m_error = insert.lastError().text();
        }
    }

    if (ok && m_database.commit())
    {
        return true;
    }

    m_database.rollback();

    return false;
}

bool KnowledgeBase::fail(const KnowledgeItem &item, const QString &message)
{
    return run(QStringLiteral("UPDATE items SET state = 2, message = ? WHERE id = ? AND revision = ?"), { message, item.id, item.revision });
}

QList<Passage> KnowledgeBase::search(const QString &question, int limit)
{
    const QString expression = matchExpression(searchTerms(question));
    QList<Passage> result;

    if (expression.isEmpty())
    {
        return result;
    }

    QSqlQuery query(m_database);
    query.setForwardOnly(true);
    // A word in the title counts twice
    query.prepare(QStringLiteral("SELECT pieces.item, pieces.title, items.path, pieces.place, pieces.text FROM search"
                                 " JOIN pieces ON pieces.id = search.rowid JOIN items ON items.id = pieces.item"
                                 " WHERE search MATCH ? ORDER BY bm25(search, 2.0, 1.0) LIMIT ?"));
    query.addBindValue(expression);
    query.addBindValue(limit);

    if (!query.exec())
    {
        m_error = query.lastError().text();

        return result;
    }

    while (query.next())
    {
        result.append({ query.value(0).toLongLong(), query.value(1).toString(), query.value(2).toString(),
                        query.value(3).toString(), query.value(4).toString() });
    }

    return result;
}

QStringList KnowledgeBase::searchTerms(const QString &question)
{
    QStringList result;
    QString word;
    const QString text = question.toLower() + QLatin1Char(' ');

    for (const QChar character : text)
    {
        if (character.isLetterOrNumber() || character.isMark() || character.isSurrogate())
        {
            word += character;

            continue;
        }

        if ((word.size() > 1 || (word.size() == 1 && word.at(0).isDigit())) && !commonWords().contains(word)
            && !result.contains(word) && result.size() < MAX_TERMS)
        {
            result.append(word);
        }

        word.clear();
    }

    return result;
}

QString KnowledgeBase::matchExpression(const QStringList &terms)
{
    QStringList parts;

    for (const QString &term : terms)
    {
        const bool hasDigit = std::any_of(term.begin(), term.end(), [](QChar character)
        {
            return character.isDigit();
        });

        // Numbers and names like "A320" are looked up as they are
        if (term.size() < OPEN_LENGTH || hasDigit)
        {
            parts.append(QLatin1Char('"') + term + QLatin1Char('"'));
        }
        else
        {
            parts.append(QLatin1Char('"') + term.chopped(term.size() >= LONG_LENGTH ? 2 : 1) + QStringLiteral("\"*"));
        }
    }

    return parts.join(QStringLiteral(" OR "));
}

bool KnowledgeBase::run(const QString &sql, const QVariantList &values)
{
    QSqlQuery query(m_database);
    query.prepare(sql);

    for (const QVariant &value : values)
    {
        // An empty text would be stored as NULL
        const bool nullText = value.typeId() == QMetaType::QString && value.toString().isNull();
        query.addBindValue(nullText ? QVariant(QStringLiteral("")) : value);
    }

    if (!query.exec())
    {
        m_error = query.lastError().text();

        return false;
    }

    return true;
}

QList<KnowledgeItem> KnowledgeBase::readItems(const QString &condition, const QVariantList &values)
{
    QList<KnowledgeItem> result;
    QSqlQuery query(m_database);
    query.setForwardOnly(true);
    query.prepare(QStringLiteral("SELECT id, kind, title, path, body, state, message, size, modified, revision,"
                                 " (SELECT COUNT(*) FROM pieces WHERE item = items.id) FROM items ") + condition);

    for (const QVariant &value : values)
    {
        query.addBindValue(value);
    }

    if (!query.exec())
    {
        m_error = query.lastError().text();

        return result;
    }

    while (query.next())
    {
        KnowledgeItem item;
        item.id = query.value(0).toLongLong();
        item.kind = static_cast<KnowledgeItem::Kind>(query.value(1).toInt());
        item.title = query.value(2).toString();
        item.path = query.value(3).toString();
        item.body = query.value(4).toString();
        item.state = static_cast<KnowledgeItem::State>(query.value(5).toInt());
        item.message = query.value(6).toString();
        item.size = query.value(7).toLongLong();
        item.modified = query.value(8).toLongLong();
        item.revision = query.value(9).toInt();
        item.pieces = query.value(10).toInt();
        result.append(item);
    }

    return result;
}
