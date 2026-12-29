#pragma once

#include "HardwareInfo.h"
#include "ModelCatalog.h"
#include "Settings.h"

#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QStringList>

#include <atomic>
#include <memory>

// Downloads language models from Hugging Face when the user asks for it, and keeps them in
// %LOCALAPPDATA%\BinderMind\models. Files, sizes and checksums are built in, so nobody can
// hand BinderMind another file. Nothing about the user or their knowledge is sent.
// Of every family the best size for this computer and all smaller ones are offered, and every model that is already here.
class ModelStore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(QStringList names READ names NOTIFY changed)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY changed)
    Q_PROPERTY(bool installed READ installed NOTIFY changed)
    Q_PROPERTY(bool partial READ partial NOTIFY changed)
    Q_PROPERTY(bool downloading READ downloading NOTIFY changed)
    Q_PROPERTY(bool checking READ checking NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool failed READ failed NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString advice READ advice NOTIFY changed)
    Q_PROPERTY(bool canSee READ canSee NOTIFY changed)
    Q_PROPERTY(bool visionInstalled READ visionInstalled NOTIFY changed)
    Q_PROPERTY(bool visionPartial READ visionPartial NOTIFY changed)
    Q_PROPERTY(QString visionSize READ visionSize NOTIFY changed)

public:
    /*
     * Creates the store.
     *
     * Parameters:
     * - settings_ptr: Chosen model and use of the graphics card.
     * - hardware: Sizes of this computer.
     * - parent_ptr: Owning QObject.
     */
    ModelStore(Settings *settings_ptr, const Hardware &hardware, QObject *parent_ptr = nullptr);
    ~ModelStore() override;

    /*
     * Returns: True when this computer can run the models.
     */
    bool supported() const;

    /*
     * Returns: Names of the models with their sizes, for the user. The best ones are marked as recommended.
     */
    QStringList names() const;

    /*
     * Returns: Position of the chosen model.
     */
    int current() const;

    /*
     * Chooses a model.
     *
     * Parameters:
     * - index: Position.
     */
    void setCurrent(int index);

    /*
     * Returns: The chosen model.
     */
    const ModelInfo &info() const;

    /*
     * Returns: File of the chosen model.
     */
    QString path() const;

    /*
     * Returns: True when the chosen model is downloaded.
     */
    bool installed() const;

    /*
     * Returns: True when a part of the chosen model is downloaded.
     */
    bool partial() const;

    /*
     * Returns: True while a model is downloaded or checked.
     */
    bool downloading() const;

    /*
     * Returns: True while the checksum is calculated.
     */
    bool checking() const;

    /*
     * Returns: Downloaded part of the running download, otherwise of the chosen model, 0 to 1.
     */
    double progress() const;

    /*
     * Returns: Result of the last download, for the user.
     */
    QString status() const;

    /*
     * Returns: True when the status is an error.
     */
    bool failed() const;

    /*
     * Returns: Name of the chosen model.
     */
    QString name() const;

    /*
     * Returns: How the chosen model will work on this computer, for the user.
     */
    QString advice() const;

    /*
     * Returns: True when the chosen model can read pages, once its additional file is downloaded.
     */
    bool canSee() const;

    /*
     * Returns: File that lets the chosen model see.
     */
    QString visionPath() const;

    /*
     * Returns: True when this file is downloaded.
     */
    bool visionInstalled() const;

    /*
     * Returns: True when a part of this file is downloaded.
     */
    bool visionPartial() const;

    /*
     * Returns: Size of this file, for the user.
     */
    QString visionSize() const;

    /*
     * Downloads the chosen model, or goes on with a part.
     */
    Q_INVOKABLE void download();

    /*
     * Downloads the file that lets the chosen model see, or goes on with a part.
     */
    Q_INVOKABLE void downloadVision();

    /*
     * Stops the download. The downloaded part is kept.
     */
    Q_INVOKABLE void cancel();

    /*
     * Deletes the chosen model with the file that lets it see, or the downloaded parts.
     */
    Q_INVOKABLE void remove();

signals:
    // Anything shown in the settings changed
    void changed();
    // Another model is chosen, or the chosen one was downloaded or deleted
    void modelChanged();
    // The file of a model is about to be deleted: it must not be in use any more
    void releaseRequested();

private:
    /*
     * Returns: Sizes of this computer the models may use: without the graphics card when the user wants the processor only.
     */
    Hardware usable() const;

    /*
     * Returns: Folder of the models.
     */
    static QString folder();

    /*
     * Starts a download, or goes on with a part.
     *
     * Parameters:
     * - vision: True for the file that lets the model see, false for the model itself.
     */
    void begin(bool vision);

    /*
     * Returns: Complete size of the file that is downloaded, in bytes.
     */
    qint64 wantedSize() const;

    /*
     * Reads from an address.
     *
     * Parameters:
     * - url: Address.
     * - redirects: Number of redirects so far.
     */
    void request(const QUrl &url, int redirects);

    /*
     * Finds the models to offer: the best one of every family, the smaller ones, the chosen one and those on the disk.
     */
    void refresh();

    /*
     * Writes received data to the file.
     *
     * Parameters:
     * - reply_ptr: Reply.
     */
    void write(QNetworkReply *reply_ptr);

    /*
     * Compares the checksum of the complete file in the background.
     */
    void verify();

    /*
     * Ends the download.
     *
     * Parameters:
     * - error: Error text, empty on success or after "cancel".
     */
    void finish(const QString &error);

    // Settings
    Settings *m_settings_ptr;
    // Sizes of this computer
    Hardware m_hardware;
    // Offered models
    QList<ModelInfo> m_models;
    // Names (ModelInfo::id) of the models that suit this computer best
    QStringList m_recommended;
    // Position of the chosen model
    int m_current;
    // Connections
    QNetworkAccessManager m_network;
    // Running request
    QPointer<QNetworkReply> m_reply_ptr;
    // Downloaded part
    QFile m_file;
    // A download is running
    bool m_downloading;
    // The download is the file that lets the model see
    bool m_vision;
    // The checksum is calculated
    bool m_checking;
    // Raised by every start and end, so late answers are ignored
    int m_serial;
    // Last progress that was announced, in thousandths
    int m_announced;
    // Error while writing
    QString m_writeError;
    // Text for the settings
    QString m_status;
    // The text is an error
    bool m_failed;
    // Tells the calculation of the checksum to give up
    std::shared_ptr<std::atomic_bool> m_stop_ptr;
};
