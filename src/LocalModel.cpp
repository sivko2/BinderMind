#include "LocalModel.h"

#include <ggml-backend.h>
#include <llama.h>
#include <mtmd-helper.h>
#include <mtmd.h>

#include <QCoreApplication>
#include <QDir>
#include <QStringDecoder>

#include <algorithm>
#include <mutex>

#include <intrin.h>
#include <windows.h>

// Longest prompt and answer together, in tokens
static const int CONTEXT_TOKENS = 8192;
// Tokens the processor works on at once
static const int BATCH_TOKENS = 512;
// Memory of the graphics card that stays free for other programs, in bytes
static const size_t GPU_SPARE = 400 * 1000 * 1000;
// Longest answer, in tokens
static const int ANSWER_TOKENS = 1536;
// Longest text of a page, in tokens
static const int PAGE_TOKENS = 4096;
// Longest answer to a second request about a page, in tokens
static const int FIND_TOKENS = 768;
// Largest number of tokens for the picture of a page: more show smaller letters, but take longer
static const int PICTURE_TOKENS = 2048;
// The same for Gemma, which was not trained with more
static const int PICTURE_TOKENS_GEMMA = 1120;
// Tokens worked on at once when the model sees; the larger Gemma models need a whole picture in one go
static const int PICTURE_BATCH_TOKENS = PICTURE_TOKENS_GEMMA;
// While the processor looks at a picture it may give up after this number of steps
static const int STOP_STEPS = 32;
// How the next token is chosen: among the best ones, with little chance and without endless repetition
static const int SAMPLE_TOP_K = 40;
static const float SAMPLE_TOP_P = 0.9f;
static const float SAMPLE_TEMPERATURE = 0.3f;
static const float SAMPLE_REPEAT = 1.05f;
// Number of last tokens that count as repetition
static const int SAMPLE_REPEAT_TOKENS = 128;
// Longest piece of text of one token, in bytes
static const int PIECE_BYTES = 256;

// Marks around the parts of a prompt, by LocalModel::Format
struct Marks
{
    // Before the instructions
    const char *system_ptr;
    // Between the instructions and the first question
    const char *user_ptr;
    // Between an earlier question and its answer
    const char *past_ptr;
    // Between an earlier answer and the next question
    const char *next_ptr;
    // Between the last question and the answer the model writes
    const char *model_ptr;
};

// The marks come from the chat templates inside the model files
static const Marks MARKS[] =
{
    { "<|im_start|>system\n", "<|im_end|>\n<|im_start|>user\n", "<|im_end|>\n<|im_start|>assistant\n", "<|im_end|>\n<|im_start|>user\n",
      "<|im_end|>\n<|im_start|>assistant\n" },
    { "<|im_start|>system\n", "<|im_end|>\n<|im_start|>user\n", "<|im_end|>\n<|im_start|>assistant\n", "<|im_end|>\n<|im_start|>user\n",
      "<|im_end|>\n<|im_start|>assistant\n<think>\n\n</think>\n\n" },
    { "<|turn>system\n", "<turn|>\n<|turn>user\n", "<turn|>\n<|turn>model\n", "<turn|>\n<|turn>user\n", "<turn|>\n<|turn>model\n" },
    { "<|turn>system\n", "<turn|>\n<|turn>user\n", "<turn|>\n<|turn>model\n", "<turn|>\n<|turn>user\n",
      "<turn|>\n<|turn>model\n<|channel>thought\n<channel|>" },
    { "[SYSTEM_PROMPT]", "[/SYSTEM_PROMPT][INST]", "[/INST]", "</s>[INST]", "[/INST]" },
    { "<|im_start|>system\n", "<|im_end|>\n<|im_start|>user\n", "<|im_end|>\n<|im_start|>assistant\n", "<|im_end|>\n<|im_start|>user\n",
      "<|im_end|>\n<|im_start|>assistant\n<think></think>" }
};

/*
 * Turns text into tokens.
 *
 * Parameters:
 * - vocab_ptr: Vocabulary.
 * - text: Text.
 * - special: True when the text holds marks of the prompt format; false for documents and questions, which must not add any.
 * - begin: True to add the mark for the beginning.
 *
 * Returns: Tokens.
 */
static std::vector<int32_t> tokenize(const llama_vocab *vocab_ptr, const QByteArray &text, bool special, bool begin = false)
{
    std::vector<int32_t> tokens(static_cast<size_t>(text.size()) + 8);
    const int count = llama_tokenize(vocab_ptr, text.constData(), static_cast<int32_t>(text.size()), tokens.data(),
                                     static_cast<int32_t>(tokens.size()), begin, special);
    tokens.resize(static_cast<size_t>(std::max(0, count)));

    return tokens;
}

/*
 * Loads the parts of llama.cpp for the processor and for graphics cards, once. They are taken from
 * the folder of BinderMind only. The one for graphics cards is missing without Vulkan.
 */
static void loadBackends()
{
    static std::once_flag once;
    std::call_once(once, []()
    {
        // Nothing is written to a console or log
        llama_log_set([](ggml_log_level, const char *, void *)
        {
        }, nullptr);
        const QDir folder(QCoreApplication::applicationDirPath());

        for (const char *name_ptr : { "ggml-vulkan.dll", "ggml-cpu.dll" })
        {
            ggml_backend_load(folder.filePath(QLatin1String(name_ptr)).toUtf8().constData());
        }

        llama_backend_init();
    });
}

LocalModel::~LocalModel()
{
    unload();
}

bool LocalModel::supported()
{
    int basic[4] = {};
    int extended[4] = {};
    __cpuid(basic, 0);

    if (basic[0] < 7)
    {
        return false;
    }

    __cpuid(basic, 1);
    __cpuidex(extended, 7, 0);
    const bool fma = (basic[2] & (1 << 12)) != 0;
    const bool f16c = (basic[2] & (1 << 29)) != 0;
    const bool bmi2 = (extended[1] & (1 << 8)) != 0;

    // Windows also checks that it saves the wide registers
    return IsProcessorFeaturePresent(PF_AVX2_INSTRUCTIONS_AVAILABLE) && fma && f16c && bmi2;
}

QString LocalModel::findGpu(qint64 memory)
{
    if (!supported())
    {
        return QString();
    }

    loadBackends();
    MEMORYSTATUSEX status = {};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    const size_t wanted = static_cast<size_t>(memory) + GPU_SPARE;

    // Cards with their own memory are the fastest
    for (const enum ggml_backend_dev_type type : { GGML_BACKEND_DEVICE_TYPE_GPU, GGML_BACKEND_DEVICE_TYPE_IGPU })
    {
        for (size_t i = 0; i < ggml_backend_dev_count(); ++i)
        {
            ggml_backend_dev_t device_ptr = ggml_backend_dev_get(i);

            if (ggml_backend_dev_type(device_ptr) != type)
            {
                continue;
            }

            size_t free = 0;
            size_t total = 0;
            ggml_backend_dev_memory(device_ptr, &free, &total);
            const bool shared = type == GGML_BACKEND_DEVICE_TYPE_IGPU;

            if (free >= wanted && (!shared || status.ullAvailPhys >= wanted))
            {
                return QString::fromUtf8(ggml_backend_dev_name(device_ptr));
            }
        }
    }

    return QString();
}

bool LocalModel::load(const QString &path, Format format, int threads, const QString &gpu, const std::function<bool()> &stop,
                      const QString &vision)
{
    unload();

    if (!supported())
    {
        return false;
    }

    m_format = format;
    m_stop = stop;
    loadBackends();
    llama_model_params modelParams = llama_model_default_params();
    // Without a list llama.cpp would use every graphics card it finds
    ggml_backend_dev_t devices[2] = { gpu.isEmpty() ? nullptr : ggml_backend_dev_by_name(gpu.toUtf8().constData()), nullptr };

    if (!gpu.isEmpty() && devices[0] == nullptr)
    {
        return false;
    }

    modelParams.devices = devices;
    // All layers or none
    modelParams.n_gpu_layers = gpu.isEmpty() ? 0 : -1;
    modelParams.progress_callback = [](float, void *self_ptr)
    {
        return !static_cast<LocalModel *>(self_ptr)->m_stop();
    };
    modelParams.progress_callback_user_data = this;
    m_model_ptr = llama_model_load_from_file(path.toUtf8().constData(), modelParams);

    if (m_model_ptr == nullptr)
    {
        return false;
    }

    llama_context_params contextParams = llama_context_default_params();
    contextParams.n_ctx = CONTEXT_TOKENS;
    contextParams.n_batch = vision.isEmpty() ? BATCH_TOKENS : PICTURE_BATCH_TOKENS;
    contextParams.n_ubatch = contextParams.n_batch;
    contextParams.n_threads = threads;
    contextParams.n_threads_batch = threads;
    contextParams.abort_callback = [](void *self_ptr)
    {
        return static_cast<LocalModel *>(self_ptr)->m_stop();
    };
    contextParams.abort_callback_data = this;
    m_context_ptr = llama_init_from_model(m_model_ptr, contextParams);

    if (m_context_ptr == nullptr)
    {
        unload();

        return false;
    }

    if (!vision.isEmpty())
    {
        mtmd_helper_log_set([](ggml_log_level, const char *, void *)
        {
        }, nullptr);
        mtmd_context_params visionParams = mtmd_context_params_default();
        visionParams.use_gpu = !gpu.isEmpty();
        visionParams.device = devices[0];
        visionParams.print_timings = false;
        visionParams.n_threads = threads;
        visionParams.warmup = false;
        visionParams.image_max_tokens = format == Gemma || format == GemmaLarge ? PICTURE_TOKENS_GEMMA : PICTURE_TOKENS;
        visionParams.progress_callback = [](float, void *self_ptr)
        {
            return !static_cast<LocalModel *>(self_ptr)->m_stop();
        };
        visionParams.progress_callback_user_data = this;

        // Looking at a picture takes the processor long. The graphics card would lose time by these breaks
        if (gpu.isEmpty())
        {
            visionParams.cb_eval = [](ggml_tensor *, bool ask, void *self_ptr)
            {
                LocalModel *model_ptr = static_cast<LocalModel *>(self_ptr);

                return ask ? ++model_ptr->m_steps % STOP_STEPS == 0 : !model_ptr->m_stop();
            };
            visionParams.cb_eval_user_data = this;
        }

        m_vision_ptr = mtmd_init_from_file(vision.toUtf8().constData(), m_model_ptr, visionParams);

        if (m_vision_ptr == nullptr || !mtmd_support_vision(m_vision_ptr))
        {
            unload();

            return false;
        }
    }

    m_batch_ptr = llama_batch_ext_init(m_context_ptr);
    m_path = path;

    return true;
}

QString LocalModel::path() const
{
    return m_path;
}

std::vector<int32_t> LocalModel::prompt(const QString &instructions, const QList<QPair<QString, QString>> &history, const QString &question) const
{
    const llama_vocab *vocab_ptr = llama_model_get_vocab(m_model_ptr);
    const Marks &marks = MARKS[m_format];
    std::vector<int32_t> start = tokenize(vocab_ptr, marks.system_ptr, true, true);
    std::vector<int32_t> end = tokenize(vocab_ptr, question.toUtf8(), false);
    std::vector<int32_t> past;
    const auto append = [](std::vector<int32_t> &target, const std::vector<int32_t> &more)
    {
        target.insert(target.end(), more.begin(), more.end());
    };
    append(start, tokenize(vocab_ptr, instructions.toUtf8(), false));
    append(start, tokenize(vocab_ptr, marks.user_ptr, true));
    append(end, tokenize(vocab_ptr, marks.model_ptr, true));
    const size_t room = static_cast<size_t>(CONTEXT_TOKENS - ANSWER_TOKENS);

    if (start.size() + end.size() > room)
    {
        return {};
    }

    // The latest exchanges are the most useful ones
    for (qsizetype i = history.size() - 1; i >= 0; --i)
    {
        std::vector<int32_t> exchange = tokenize(vocab_ptr, history.at(i).first.toUtf8(), false);
        append(exchange, tokenize(vocab_ptr, marks.past_ptr, true));
        append(exchange, tokenize(vocab_ptr, history.at(i).second.toUtf8(), false));
        append(exchange, tokenize(vocab_ptr, marks.next_ptr, true));

        if (start.size() + end.size() + past.size() + exchange.size() > room)
        {
            break;
        }

        past.insert(past.begin(), exchange.begin(), exchange.end());
    }

    append(start, past);
    append(start, end);

    return start;
}

LocalModel::Result LocalModel::answer(const QString &instructions, const QList<QPair<QString, QString>> &history, const QString &question,
                                      const std::function<void(const QString &)> &text, const std::function<void(int, int)> &count,
                                      const std::function<bool()> &stop)
{
    if (m_path.isEmpty())
    {
        return Failed;
    }

    m_stop = stop;
    const std::vector<int32_t> tokens = prompt(instructions, history, question);

    if (tokens.empty())
    {
        return TooLong;
    }

    const int asked = static_cast<int>(tokens.size());
    count(asked, 0);
    llama_memory_clear(llama_get_memory(m_context_ptr), false);

    if (!read(tokens, 0))
    {
        return stop() ? Stopped : Failed;
    }

    return write(asked, ANSWER_TOKENS, false, text, [&count, asked](int written)
    {
        count(asked, written);
    });
}

LocalModel::Result LocalModel::look(const QString &instructions, const QImage &page, const QString &request,
                                    const std::function<void(const QString &)> &text, const std::function<bool()> &stop)
{
    if (m_path.isEmpty() || m_vision_ptr == nullptr || page.isNull())
    {
        return Failed;
    }

    m_stop = stop;
    // Three bytes per point, without gaps between the lines
    const QImage picture = page.convertToFormat(QImage::Format_RGB888);
    const size_t line = static_cast<size_t>(picture.width()) * 3;
    std::vector<unsigned char> points(line * static_cast<size_t>(picture.height()));

    for (int y = 0; y < picture.height(); ++y)
    {
        std::copy_n(picture.constScanLine(y), line, points.data() + line * static_cast<size_t>(y));
    }

    mtmd_bitmap *bitmap_ptr = mtmd_bitmap_init(static_cast<uint32_t>(picture.width()), static_cast<uint32_t>(picture.height()), points.data());
    const Marks &marks = MARKS[m_format];
    const QByteArray words[] = { marks.system_ptr, instructions.toUtf8(), marks.user_ptr, request.toUtf8(), marks.model_ptr };
    mtmd_input_text texts[5] = {};
    mtmd_input_part parts[6] = {};
    const mtmd_input_part *list[6] = {};

    for (int i = 0; i < 5; ++i)
    {
        // Every second text is a mark of the prompt format
        texts[i] = { words[i].constData(), static_cast<size_t>(words[i].size()), false, i % 2 == 0 };
        // The picture stands before the request
        parts[i < 3 ? i : i + 1].text = &texts[i];
    }

    parts[3].bitmap = bitmap_ptr;

    for (int i = 0; i < 6; ++i)
    {
        list[i] = &parts[i];
    }

    mtmd_input_chunks *chunks_ptr = mtmd_input_chunks_init();
    Result result = mtmd_tokenize_from_parts(m_vision_ptr, chunks_ptr, list, 6, true) == 0 ? Complete : Failed;
    const size_t count = mtmd_input_chunks_size(chunks_ptr);

    if (result == Complete && mtmd_helper_get_n_tokens(chunks_ptr) + PAGE_TOKENS > static_cast<size_t>(CONTEXT_TOKENS))
    {
        result = TooLong;
    }

    llama_memory_clear(llama_get_memory(m_context_ptr), false);
    llama_pos position = 0;

    for (size_t i = 0; i < count && result == Complete; ++i)
    {
        const int32_t error = mtmd_helper_eval_chunk_single(m_vision_ptr, m_context_ptr, mtmd_input_chunks_get(chunks_ptr, i), position, 0,
                                                            PICTURE_BATCH_TOKENS, i + 1 == count, &position);

        if (stop())
        {
            result = Stopped;
        }
        else if (error != 0)
        {
            result = Failed;
        }
    }

    mtmd_input_chunks_free(chunks_ptr);
    mtmd_bitmap_free(bitmap_ptr);

    if (result != Complete)
    {
        return result;
    }

    return write(position, PAGE_TOKENS, true, text, [](int)
    {
    });
}

LocalModel::Result LocalModel::lookAgain(const QString &request, const std::function<void(const QString &)> &text, const std::function<bool()> &stop)
{
    if (m_path.isEmpty() || m_vision_ptr == nullptr)
    {
        return Failed;
    }

    m_stop = stop;
    const llama_vocab *vocab_ptr = llama_model_get_vocab(m_model_ptr);
    const Marks &marks = MARKS[m_format];
    std::vector<int32_t> tokens = tokenize(vocab_ptr, marks.next_ptr, true);

    for (const std::vector<int32_t> &more : { tokenize(vocab_ptr, request.toUtf8(), false), tokenize(vocab_ptr, marks.model_ptr, true) })
    {
        tokens.insert(tokens.end(), more.begin(), more.end());
    }

    if (m_position + static_cast<int>(tokens.size()) + FIND_TOKENS > CONTEXT_TOKENS)
    {
        return TooLong;
    }

    if (!read(tokens, m_position))
    {
        return stop() ? Stopped : Failed;
    }

    return write(m_position + static_cast<int>(tokens.size()), FIND_TOKENS, true, text, [](int)
    {
    });
}

LocalModel::Result LocalModel::write(int position, int limit, bool exact, const std::function<void(const QString &)> &text,
                                     const std::function<void(int)> &count)
{
    const llama_vocab *vocab_ptr = llama_model_get_vocab(m_model_ptr);
    llama_sampler *sampler_ptr = llama_sampler_chain_init(llama_sampler_chain_default_params());

    if (exact)
    {
        // Always the best token: pages repeat words and numbers, and nothing may be left to chance
        llama_sampler_chain_add(sampler_ptr, llama_sampler_init_greedy());
    }
    else
    {
        llama_sampler_chain_add(sampler_ptr, llama_sampler_init_top_k(SAMPLE_TOP_K));
        llama_sampler_chain_add(sampler_ptr, llama_sampler_init_penalties(llama_vocab_n_tokens(vocab_ptr), SAMPLE_REPEAT_TOKENS, SAMPLE_REPEAT, 0, 0));
        llama_sampler_chain_add(sampler_ptr, llama_sampler_init_top_p(SAMPLE_TOP_P, 1));
        llama_sampler_chain_add(sampler_ptr, llama_sampler_init_temp(SAMPLE_TEMPERATURE));
        llama_sampler_chain_add(sampler_ptr, llama_sampler_init_dist(LLAMA_DEFAULT_SEED));
    }

    // Characters can be split over tokens; the decoder keeps their beginning
    QStringDecoder decoder(QStringConverter::Utf8);
    Result result = Cut;

    for (int i = 0; i < limit; ++i)
    {
        const int32_t token = llama_sampler_sample(sampler_ptr, m_context_ptr, -1);

        if (llama_vocab_is_eog(vocab_ptr, token))
        {
            result = Complete;

            break;
        }

        count(i + 1);
        char piece[PIECE_BYTES];
        const int size = llama_token_to_piece(vocab_ptr, token, piece, PIECE_BYTES, 0, false);
        const QString more = decoder.decode(QByteArrayView(piece, std::max(0, size)));

        if (!more.isEmpty())
        {
            text(more);
        }

        if (m_stop() || !read({ token }, position++))
        {
            result = m_stop() ? Stopped : Failed;

            break;
        }
    }

    llama_sampler_free(sampler_ptr);
    m_position = position;

    return result;
}

void LocalModel::unload()
{
    m_path.clear();

    if (m_batch_ptr != nullptr)
    {
        llama_batch_ext_free(m_batch_ptr);
        m_batch_ptr = nullptr;
    }

    if (m_vision_ptr != nullptr)
    {
        mtmd_free(m_vision_ptr);
        m_vision_ptr = nullptr;
    }

    if (m_context_ptr != nullptr)
    {
        llama_free(m_context_ptr);
        m_context_ptr = nullptr;
    }

    if (m_model_ptr != nullptr)
    {
        llama_model_free(m_model_ptr);
        m_model_ptr = nullptr;
    }
}

bool LocalModel::read(const std::vector<int32_t> &tokens, int start)
{
    for (size_t from = 0; from < tokens.size(); from += BATCH_TOKENS)
    {
        const size_t to = std::min(tokens.size(), from + BATCH_TOKENS);

        // The graphics card cannot be stopped within a batch
        if (m_stop())
        {
            return false;
        }

        llama_batch_ext_clear(m_batch_ptr);

        for (size_t i = from; i < to; ++i)
        {
            const int32_t index = llama_batch_ext_add_token(m_batch_ptr, 0, tokens[i]);
            const llama_pos position = start + static_cast<llama_pos>(i);
            llama_batch_ext_set_pos(m_batch_ptr, index, &position);
        }

        llama_batch_ext_set_output_logits(m_batch_ptr, static_cast<int32_t>(to - from) - 1, true);

        if (llama_process(m_context_ptr, LLAMA_PROCESS_TYPE_DECODE, m_batch_ptr) != 0)
        {
            return false;
        }
    }

    return !tokens.empty();
}
