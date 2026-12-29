#pragma once

#include <QImage>
#include <QList>
#include <QPair>
#include <QString>

#include <cstdint>
#include <functional>
#include <vector>

struct llama_batch_ext;
struct llama_context;
struct llama_model;
struct mtmd_context;

// A language model on this computer (llama.cpp), on the graphics card or the processor.
// All functions of one object have to be called from the same thread.
class LocalModel
{
public:
    // Marks a model expects around the parts of a prompt
    enum Format
    {
        ChatMl,     // EuroLLM
        Qwen,       // Qwen 3.5, without thinking
        Gemma,      // Gemma 4 E2B and E4B, without thinking
        GemmaLarge, // Larger Gemma 4, without thinking
        Mistral,    // Ministral 3
        Granite     // Granite 4.2, without thinking
    };

    // How an answer ended
    enum Result
    {
        Complete, // The model said everything
        Cut,      // The longest answer was reached
        Stopped,  // The user gave up
        TooLong,  // The question does not fit into the working memory
        Failed    // The model or the graphics card failed
    };

    LocalModel() = default;
    ~LocalModel();
    LocalModel(const LocalModel &) = delete;
    LocalModel &operator=(const LocalModel &) = delete;

    /*
     * Returns: True when the processor has the instructions the library was built for (AVX2 and others).
     */
    static bool supported();

    /*
     * Looks for a graphics card with enough free memory: first one of its own, then the graphics of the processor.
     *
     * Parameters:
     * - memory: Memory the model needs, in bytes.
     *
     * Returns: Name of the graphics card, empty when there is none.
     */
    static QString findGpu(qint64 memory);

    /*
     * Loads a model.
     *
     * Parameters:
     * - path: File.
     * - format: Prompt format.
     * - threads: Number of processor threads.
     * - gpu: Name from findGpu, empty to use the processor.
     * - stop: Asked again and again while the model is loaded; true gives up.
     * - vision: File that lets the model see pictures, empty when it only has to answer questions.
     *
     * Returns: False when it failed or was given up.
     */
    bool load(const QString &path, Format format, int threads, const QString &gpu, const std::function<bool()> &stop,
              const QString &vision = QString());

    /*
     * Returns: File of the loaded model, empty when there is none.
     */
    QString path() const;

    /*
     * Answers a question.
     *
     * Parameters:
     * - instructions: What the model has to know about its task.
     * - history: Earlier questions and answers. The oldest ones are left out when there is no room.
     * - question: Question with everything that belongs to it.
     * - text: Receives every new piece of the answer.
     * - count: Receives the number of tokens the model has to read, and has written so far, whenever they change.
     * - stop: Asked again and again while the model works; true gives up.
     *
     * Returns: How the answer ended.
     */
    Result answer(const QString &instructions, const QList<QPair<QString, QString>> &history, const QString &question,
                  const std::function<void(const QString &)> &text, const std::function<void(int, int)> &count,
                  const std::function<bool()> &stop);

    /*
     * Looks at the picture of a page and writes what was asked for. The model must be loaded with its file for pictures.
     *
     * Parameters:
     * - instructions: What the model has to know about its task.
     * - page: Picture.
     * - request: What to write.
     * - text: Receives every new piece of the answer.
     * - stop: Asked again and again while the model works; true gives up.
     *
     * Returns: How the answer ended.
     */
    Result look(const QString &instructions, const QImage &page, const QString &request, const std::function<void(const QString &)> &text,
                const std::function<bool()> &stop);

    /*
     * Asks for more about the picture of the last call of "look". The model remembers it with its answer.
     *
     * Parameters:
     * - request: What to write.
     * - text: Receives every new piece of the answer.
     * - stop: Asked again and again while the model works; true gives up.
     *
     * Returns: How the answer ended.
     */
    Result lookAgain(const QString &request, const std::function<void(const QString &)> &text, const std::function<bool()> &stop);

    /*
     * Frees the model.
     */
    void unload();

private:
    /*
     * Writes the prompt.
     *
     * Parameters:
     * - instructions: What the model has to know about its task.
     * - history: Earlier questions and answers.
     * - question: Question with everything that belongs to it.
     *
     * Returns: Tokens; empty when they do not fit into the working memory.
     */
    std::vector<int32_t> prompt(const QString &instructions, const QList<QPair<QString, QString>> &history, const QString &question) const;

    /*
     * Writes the answer after the model has read the prompt.
     *
     * Parameters:
     * - position: Position after the prompt.
     * - limit: Longest answer, in tokens.
     * - exact: True to copy what the model sees, false to write freely.
     * - text: Receives every new piece of the answer.
     * - count: Receives the number of written tokens whenever it changes.
     *
     * Returns: How the answer ended.
     */
    Result write(int position, int limit, bool exact, const std::function<void(const QString &)> &text, const std::function<void(int)> &count);

    /*
     * Lets the model read tokens.
     *
     * Parameters:
     * - tokens: Tokens.
     * - start: Position of the first one.
     *
     * Returns: False when it failed or was given up.
     */
    bool read(const std::vector<int32_t> &tokens, int start);

    // Loaded file
    QString m_path;
    // Prompt format
    Format m_format = ChatMl;
    // Tells whether to give up
    std::function<bool()> m_stop;
    // Position after everything the model has read and written
    int m_position = 0;
    // Steps of the processor while it looks at a picture
    int m_steps = 0;
    // Model
    llama_model *m_model_ptr = nullptr;
    // Working memory of the model
    llama_context *m_context_ptr = nullptr;
    // Part that turns pictures into something the model understands; missing when it only answers questions
    mtmd_context *m_vision_ptr = nullptr;
    // Tokens handed to the model
    llama_batch_ext *m_batch_ptr = nullptr;
};
