#pragma once

#include <QObject>
#include <QString>

class Asker;
class ModelStore;
class QQmlApplicationEngine;
class Trainer;

// Drives the test variant of BinderMind. What it does comes from environment variables:
// BINDERMIND_SHOTS   folder for pictures of all windows
// BINDERMIND_ADD     file or folder that is trained first
// BINDERMIND_ASK     questions, separated by "|"
// BINDERMIND_MODEL   model (ModelInfo::id) that is chosen first
// BINDERMIND_CPU_ONLY "1": the model runs on the processor only, "0": also on the graphics card
// BINDERMIND_DOWNLOAD "1": downloads the model, stops, continues and deletes it
// The program ends when everything is done.
class TestDriver : public QObject
{
    Q_OBJECT

public:
    /*
     * Creates the driver and starts it after the intro.
     *
     * Parameters:
     * - engine_ptr: User interface.
     * - models_ptr: Models.
     * - trainer_ptr: Training.
     * - asker_ptr: Questions.
     */
    TestDriver(QQmlApplicationEngine *engine_ptr, ModelStore *models_ptr, Trainer *trainer_ptr, Asker *asker_ptr);

private:
    /*
     * Does everything that is wanted.
     */
    void run();

    /*
     * Downloads the chosen model with a break, and deletes it.
     */
    void testDownload();

    /*
     * Opens a window and stores its picture.
     *
     * Parameters:
     * - function_ptr: Function of the main window that opens it; empty for the main window.
     * - name: Name of the picture.
     * - keep: True to leave the window open.
     */
    void shoot(const char *function_ptr, const QString &name, bool keep = false);

    // User interface
    QQmlApplicationEngine *m_engine_ptr;
    // Models
    ModelStore *m_models_ptr;
    // Training
    Trainer *m_trainer_ptr;
    // Questions
    Asker *m_asker_ptr;
};
