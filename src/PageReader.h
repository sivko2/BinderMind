#pragma once

#include "Asker.h"
#include "LocalModel.h"
#include "ModelStore.h"
#include "PageImage.h"
#include "PagePdf.h"
#include "Settings.h"

#include <QAbstractListModel>
#include <QMutex>
#include <QQuickImageProvider>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include <atomic>
#include <memory>

// Reads pages: gets them from the scanner, pictures or PDF files, lets the chosen language model write down their
// text in a background thread, and stores the text and the pictures of the pages as a PDF file. The object is also the list of pages for the
// window "Scan pages". Pages are kept until the user saves or removes them, or BinderMind ends.
class PageReader : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int unread READ unread NOTIFY changed)
    Q_PROPERTY(int written READ written NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString suggestedTitle READ suggestedTitle NOTIFY changed)
    Q_PROPERTY(QStringList nameFilters READ nameFilters CONSTANT)

public:
    // Values of an entry
    enum Role
    {
        NameRole = Qt::UserRole,
        PictureRole,
        StateRole,
        MessageRole,
        TextRole,
        PicturesRole
    };

    // Progress of a page
    enum State
    {
        Waiting,
        Reading,
        Done,
        Failed
    };

    /*
     * Creates an empty list.
     *
     * Parameters:
     * - models_ptr: Chosen model.
     * - settings_ptr: Use of the graphics card.
     * - asker_ptr: Questions; they need the same memory, so only one of both works at a time.
     * - parent_ptr: Owning QObject.
     */
    PageReader(ModelStore *models_ptr, const Settings *settings_ptr, Asker *asker_ptr, QObject *parent_ptr = nullptr);

    /*
     * Gives up a page that is being read, and deletes the scanned pictures.
     */
    ~PageReader() override;

    /*
     * Returns: Number of pages.
     *
     * Parameters:
     * - parent: Not used.
     */
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;

    /*
     * Returns: Value of a page.
     *
     * Parameters:
     * - index: Page.
     * - role: Value.
     */
    QVariant data(const QModelIndex &index, int role) const override;

    /*
     * Returns: Names of the values for QML.
     */
    QHash<int, QByteArray> roleNames() const override;

    /*
     * Returns: Number of pages.
     */
    int count() const;

    /*
     * Returns: Number of pages that are not read.
     */
    int unread() const;

    /*
     * Returns: Number of pages with text.
     */
    int written() const;

    /*
     * Returns: True while pages are read.
     */
    bool busy() const;

    /*
     * Returns: What is being done, for the user.
     */
    QString status() const;

    /*
     * Returns: Title from the text of the first page.
     */
    QString suggestedTitle() const;

    /*
     * Returns: Filters for the file dialog.
     */
    QStringList nameFilters() const;

    /*
     * Reads the picture of a page. May be called from any thread.
     *
     * Parameters:
     * - id: Number of the page.
     * - side: Longest side, in points.
     *
     * Returns: Picture; empty when there is none.
     */
    QImage picture(int id, int side) const;

    /*
     * Gets pages from the scanner.
     *
     * Parameters:
     * - window_ptr: Window that waits for it.
     */
    Q_INVOKABLE void scan(QWindow *window_ptr);

    /*
     * Adds pictures and the pages of PDF files.
     *
     * Parameters:
     * - urls: Files.
     */
    Q_INVOKABLE void add(const QList<QUrl> &urls);

    /*
     * Turns a page to the right by a quarter.
     *
     * Parameters:
     * - row: Page.
     */
    Q_INVOKABLE void turn(int row);

    /*
     * Removes a page from the list. A file of the user is not touched.
     *
     * Parameters:
     * - row: Page.
     */
    Q_INVOKABLE void remove(int row);

    /*
     * Changes the text of a page.
     *
     * Parameters:
     * - row: Page.
     * - text: Text.
     */
    Q_INVOKABLE void setText(int row, const QString &text);

    /*
     * Marks a part of a page as a picture for the PDF file.
     *
     * Parameters:
     * - row: Page.
     * - area: Part of the page, from 0 to 1.
     *
     * Returns: Mark that belongs into the text; empty when it is not possible.
     */
    Q_INVOKABLE QString addPicture(int row, const QRectF &area);

    /*
     * Reads all pages that are not read yet.
     */
    Q_INVOKABLE void read();

    /*
     * Reads one page again. Its text is replaced.
     *
     * Parameters:
     * - row: Page.
     */
    Q_INVOKABLE void readAgain(int row);

    /*
     * Stops reading.
     */
    Q_INVOKABLE void stop();

    /*
     * Writes the text and pictures of all pages to a PDF file and empties the list.
     *
     * Parameters:
     * - title: Title.
     *
     * Returns: False when there is no text or the file cannot be written.
     */
    Q_INVOKABLE bool save(const QString &title);

    /*
     * Opens the folder of the PDF files.
     */
    Q_INVOKABLE void openFolder() const;

    /*
     * Returns: Folder of the PDF files.
     */
    static QString folder();

    /*
     * Frees the model and waits for it, so its file can be deleted.
     */
    void release();

signals:
    // The list or the state changed
    void changed();
    // The text of a page was written by the model
    void textChanged(int row);
    // Everything that waited is read
    void finished();
    // A PDF file was written
    void saved(const QUrl &file);
    // Short message for the user
    void notice(const QString &text);

private:
    // Page of the list
    struct Page
    {
        // Number that never changes
        int id = 0;
        // Picture
        PageSource source;
        // Name for the user
        QString name;
        // Progress
        State state = Waiting;
        // Remark or error
        QString message;
        // Markdown text
        QString text;
        // Pictures that were marked on the page
        QList<PagePicture> pictures;
    };

    // Everything the background thread needs for a page
    struct Job
    {
        // Number of the page
        int id = 0;
        // Picture
        PageSource source;
        // Model
        ModelInfo model;
        // File of the model
        QString path;
        // File that lets it see
        QString vision;
        // The model must not use the graphics card
        bool cpuOnly = false;
        // Tells to give up
        std::shared_ptr<std::atomic_bool> stop_ptr;
    };

    // What became of a page
    enum Outcome
    {
        Read,       // Complete
        TooMuch,    // The page has more text than the model may write
        Repeated,   // The model began to write the same again and again
        NoPicture,  // The picture cannot be read
        NoModel,    // The model cannot be used
        GivenUp     // The user stopped it
    };

    /*
     * Adds pages to the list.
     *
     * Parameters:
     * - files: Pictures and PDF files.
     * - scanned: True for pictures from the scanner.
     */
    void append(const QStringList &files, bool scanned);

    /*
     * Reads the next waiting page, or ends the work when there is none.
     */
    void next();

    /*
     * Ends the work and frees the model.
     *
     * Parameters:
     * - complete: True when no page was left out.
     */
    void end(bool complete);

    /*
     * Reads a page; runs in the background thread.
     *
     * Parameters:
     * - job: Page.
     */
    void work(const Job &job);

    /*
     * Lets the model write down a page; runs in the background thread.
     *
     * Parameters:
     * - job: Page.
     * - picture: Its picture.
     * - processor: True to keep off the graphics card.
     * - text: Receives the text.
     * - areas: Receives the places of the pictures in the text.
     *
     * Returns: What became of the page.
     */
    Outcome look(const Job &job, const QImage &picture, bool processor, QString &text, QList<QRectF> &areas);

    /*
     * Lets the model find the pictures it noted in its text; runs in the background thread.
     *
     * Parameters:
     * - job: Page.
     * - picture: Its picture.
     * - text: Text with the notes.
     *
     * Returns: Places of the pictures; empty where one was not found.
     */
    QList<QRectF> findPictures(const Job &job, const QImage &picture, const QString &text);

    /*
     * Loads the model unless it is loaded; runs in the background thread.
     *
     * Parameters:
     * - job: Page.
     * - processor: True to keep off the graphics card.
     *
     * Returns: False when it failed or was given up.
     */
    bool load(const Job &job, bool processor);

    /*
     * Shows the text of a page while it is written.
     *
     * Parameters:
     * - id: Number of the page.
     * - text: Text so far.
     */
    void show(int id, const QString &text);

    /*
     * Stores the result of a page and goes on with the next one.
     *
     * Parameters:
     * - id: Number of the page.
     * - outcome: What became of it.
     * - text: Text.
     * - areas: Places of the pictures.
     */
    void finish(int id, Outcome outcome, const QString &text, const QList<QRectF> &areas);

    /*
     * Looks for a page.
     *
     * Parameters:
     * - id: Number.
     *
     * Returns: Its place in the list, -1 when there is none.
     */
    int find(int id) const;

    /*
     * Tells the views that a page changed.
     *
     * Parameters:
     * - row: Page.
     */
    void touch(int row);

    /*
     * Shows what is being done.
     *
     * Parameters:
     * - text: Text for the user.
     */
    void setStatus(const QString &text);

    // Chosen model
    ModelStore *m_models_ptr;
    // Settings
    const Settings *m_settings_ptr;
    // Questions
    Asker *m_asker_ptr;
    // Object that lives in the background thread
    QObject *m_worker_ptr;
    // Background thread
    QThread m_thread;
    // Model; belongs to the background thread
    LocalModel m_model;
    // The model runs on the processor; belongs to the background thread
    bool m_processor;
    // Pages
    QList<Page> m_pages;
    // Guards the pages against the thread that loads pictures for the views
    mutable QMutex m_mutex;
    // Pictures from the scanner; deleted at the end
    QTemporaryDir m_scans;
    // Number of the last page
    int m_lastId;
    // Number of the last scan
    int m_lastScan;
    // The scan window is open
    bool m_scanning;
    // Pages are read
    bool m_busy;
    // Tells the page that is being read to give up
    std::shared_ptr<std::atomic_bool> m_stop_ptr;
    // What is being done
    QString m_status;
};

// Hands the pictures of the pages to QML: image://pages/[number of the page]/[number of turns]
class PagePictures : public QQuickImageProvider
{
public:
    /*
     * Creates the provider.
     *
     * Parameters:
     * - reader_ptr: Pages. It must live longer than the user interface.
     */
    explicit PagePictures(const PageReader *reader_ptr);

    /*
     * Reads a picture.
     *
     * Parameters:
     * - id: Number of the page and its turns.
     * - size_ptr: Receives the size of the picture.
     * - wanted: Size the view wants.
     *
     * Returns: Picture.
     */
    QImage requestImage(const QString &id, QSize *size_ptr, const QSize &wanted) override;

private:
    // Pages
    const PageReader *m_reader_ptr;
};
