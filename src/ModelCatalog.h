#pragma once

#include "LocalModel.h"

#include <QByteArray>
#include <QList>
#include <QString>

// Sizes of a computer, in bytes
struct Hardware
{
    // Memory
    qint64 ram = 0;
    // Memory of the graphics card, 0 without one
    qint64 gpu = 0;
};

// Language model that can be downloaded
struct ModelInfo
{
    // Name in the settings
    QString id;
    // Family: qwen, gemma, ministral, eurollm or granite
    QString family;
    // Name for the user
    QString name;
    // Folder at Hugging Face with a fixed revision
    QString address;
    // File
    QString file;
    // Size of the file, in bytes
    qint64 size;
    // SHA-256 of the file
    QByteArray hash;
    // Memory the model needs while it works, in bytes
    qint64 memory;
    // Prompt format
    LocalModel::Format format;
    // File at the same address that lets the model see pictures; empty for a model that only knows text
    QString visionFile;
    // Size of this file, in bytes
    qint64 visionSize = 0;
    // SHA-256 of this file
    QByteArray visionHash;

    /*
     * Returns: True when the model can read pictures of pages.
     */
    bool canSee() const;
};

// The language models BinderMind knows, and which of them suit a computer
class ModelCatalog
{
public:
    // Where a model would run
    enum Place
    {
        OnGraphics,
        OnProcessor,
        Nowhere
    };

    /*
     * Returns: All models, by family and from small to large.
     */
    static const QList<ModelInfo> &all();

    /*
     * Looks where a model would run.
     *
     * Parameters:
     * - model: Model.
     * - hardware: Computer.
     *
     * Returns: Place.
     */
    static Place place(const ModelInfo &model, const Hardware &hardware);

    /*
     * Chooses the largest suitable model of every family, or the smallest one when none is suitable.
     *
     * Parameters:
     * - hardware: Computer.
     *
     * Returns: One model per family.
     */
    static QList<ModelInfo> best(const Hardware &hardware);

    /*
     * Finds the models to offer: the best one of every family and all smaller ones of that family.
     *
     * Parameters:
     * - hardware: Computer.
     *
     * Returns: Models, by family and from small to large.
     */
    static QList<ModelInfo> offered(const Hardware &hardware);
};
