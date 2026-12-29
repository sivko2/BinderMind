#include "ModelCatalog.h"

// Memory of the graphics card that Windows and other programs keep, in bytes
static const qint64 GPU_RESERVED = 1000LL * 1000 * 1000;
// Largest model for the processor, in bytes: bigger ones would take minutes for an answer
static const qint64 PROCESSOR_LIMIT = 6000LL * 1000 * 1000;

const QList<ModelInfo> &ModelCatalog::all()
{
    static const QList<ModelInfo> models
    {
        { QStringLiteral("qwen-0.8b"), QStringLiteral("qwen"), QStringLiteral("Qwen 3.5 0.8B"),
          QStringLiteral("unsloth/Qwen3.5-0.8B-GGUF/resolve/6ab461498e2023f6e3c1baea90a8f0fe38ab64d0/"),
          QStringLiteral("Qwen3.5-0.8B-Q8_0.gguf"), 811843840,
          "0ad885ffd4bb022fc4f0d33a3308fa108ef8613159d3b3a67e23abca056b7a6c", 1500000000, LocalModel::Qwen,
          QStringLiteral("mmproj-F16.gguf"), 204987232,
          "56e4c6cfe73b0c82e3e82bc518d7591997e61d81f723fc41a586f4fa69ea2453" },
        { QStringLiteral("qwen-2b"), QStringLiteral("qwen"), QStringLiteral("Qwen 3.5 2B"),
          QStringLiteral("unsloth/Qwen3.5-2B-GGUF/resolve/f6d5376be1edb4d416d56da11e5397a961aca8ae/"),
          QStringLiteral("Qwen3.5-2B-Q8_0.gguf"), 2012012800,
          "1b04acba824817554f4ce23639bc8495ff70453b8fcb047900c731521021f2c1", 2800000000, LocalModel::Qwen,
          QStringLiteral("mmproj-F16.gguf"), 668227264,
          "7035e9cb8d7c6a9681d07eef9a364783e86ea4cd73faab2eabb4f43a101830c7" },
        { QStringLiteral("qwen-4b"), QStringLiteral("qwen"), QStringLiteral("Qwen 3.5 4B"),
          QStringLiteral("unsloth/Qwen3.5-4B-GGUF/resolve/e87f176479d0855a907a41277aca2f8ee7a09523/"),
          QStringLiteral("Qwen3.5-4B-Q8_0.gguf"), 4482403488,
          "10cc391b403021dd11c614679d2fd92f611c3681d29e29651b717316965d61e1", 5500000000, LocalModel::Qwen,
          QStringLiteral("mmproj-F16.gguf"), 672423616,
          "cd88edcf8d031894960bb0c9c5b9b7e1fea6ebee02b9f7ce925a00d12891f864" },
        { QStringLiteral("qwen-9b"), QStringLiteral("qwen"), QStringLiteral("Qwen 3.5 9B"),
          QStringLiteral("unsloth/Qwen3.5-9B-GGUF/resolve/3885219b6810b007914f3a7950a8d1b469d598a5/"),
          QStringLiteral("Qwen3.5-9B-Q4_K_M.gguf"), 5680522464,
          "03b74727a860a56338e042c4420bb3f04b2fec5734175f4cb9fa853daf52b7e8", 7000000000, LocalModel::Qwen,
          QStringLiteral("mmproj-F16.gguf"), 918166080,
          "f70dc3509053962b0d0d3ee8a7eacebf5d60aa560cad78254ae8698516ae029f" },
        { QStringLiteral("qwen-27b"), QStringLiteral("qwen"), QStringLiteral("Qwen 3.5 27B"),
          QStringLiteral("unsloth/Qwen3.5-27B-GGUF/resolve/3221f178a6b842d04f1fb42f1c413534adcc0a6a/"),
          QStringLiteral("Qwen3.5-27B-Q4_K_M.gguf"), 16740812704,
          "84b5f7f112156d63836a01a69dc3f11a6ba63b10a23b8ca7a7efaf52d5a2d806", 18700000000, LocalModel::Qwen,
          QStringLiteral("mmproj-F16.gguf"), 927607040,
          "458bc46d8f275866fde5d88c9c554d9d462a6e8e3a028090d9850e17ab6a1217" },
        { QStringLiteral("gemma-e2b"), QStringLiteral("gemma"), QStringLiteral("Gemma 4 E2B"),
          QStringLiteral("google/gemma-4-E2B-it-qat-q4_0-gguf/resolve/675cff42a74c774d6cb76f76d8eacb49b48c9b93/"),
          QStringLiteral("gemma-4-E2B_q4_0-it.gguf"), 3349516256,
          "fa401b55b07ee70a54c6dae3903c783a6e65064312529ea57175cb5f8dec6634", 4000000000, LocalModel::Gemma,
          QStringLiteral("gemma-4-E2B-it-mmproj.gguf"), 986833664,
          "021059cce659fe7f9170d5599761d7bbaf644b798dab9503aca30dc43e6beb14" },
        { QStringLiteral("gemma-e4b"), QStringLiteral("gemma"), QStringLiteral("Gemma 4 E4B"),
          QStringLiteral("google/gemma-4-E4B-it-qat-q4_0-gguf/resolve/4b4a2c1d584be7264f87aac328a1bc739ce81b6c/"),
          QStringLiteral("gemma-4-E4B_q4_0-it.gguf"), 5154941280,
          "676c35070db6dbe52f93e9c864ee0fba4eddea94b9c875d9cb10daff453fbaee", 5900000000, LocalModel::Gemma,
          QStringLiteral("gemma-4-E4B-it-mmproj.gguf"), 991552256,
          "7498a37cb619e55f2fcf87eb931f56e99389ed6d432e4c5c66110694c0d65578" },
        { QStringLiteral("gemma-12b"), QStringLiteral("gemma"), QStringLiteral("Gemma 4 12B"),
          QStringLiteral("google/gemma-4-12B-it-qat-q4_0-gguf/resolve/29d097773436b69ff9feafd636ab4cf873786537/"),
          QStringLiteral("gemma-4-12b-it-qat-q4_0.gguf"), 6975879296,
          "93567e57a8fe10b23569b9d9ec38cd005deedf71e29477c421a4b83f418a538b", 9000000000, LocalModel::GemmaLarge,
          QStringLiteral("mmproj-gemma-4-12b-it-qat-q4_0.gguf"), 175115616,
          "cb018338a7538a9814d994bfe54644c71eb7ed54e31eae2f721e45fd3c260da7" },
        { QStringLiteral("gemma-26b-a4b"), QStringLiteral("gemma"), QStringLiteral("Gemma 4 26B A4B"),
          QStringLiteral("google/gemma-4-26B-A4B-it-qat-q4_0-gguf/resolve/d1c082be9cf3c8a514acf63b8761f4b41935842e/"),
          QStringLiteral("gemma-4-26B_q4_0-it.gguf"), 14439363584,
          "3eca3b8f6d7baf218a7dd6bba5fb59a56ee25fe2d567b6f5f589b4f697eca51d", 16500000000, LocalModel::GemmaLarge,
          QStringLiteral("gemma-4-26B-it-mmproj.gguf"), 1194828160,
          "a359953a076b877db30c31dbbb4c6d93b4a6e017ee5db5784247e4d4c0dd4f3b" },
        { QStringLiteral("gemma-31b"), QStringLiteral("gemma"), QStringLiteral("Gemma 4 31B"),
          QStringLiteral("google/gemma-4-31B-it-qat-q4_0-gguf/resolve/59dde24573e7e61570dba08b18a2e1fe246955ed/"),
          QStringLiteral("gemma-4-31B_q4_0-it.gguf"), 17651001568,
          "179cfb99212709597eae5929112cfca677e1bbf566178b479ae1da0c4772874b", 20500000000, LocalModel::GemmaLarge,
          QStringLiteral("gemma-4-31B-it-mmproj.gguf"), 1200726368,
          "6bd60bdb958548b4093196d38744b0f2290c12503a3fddd7486bffa9c5eb07a4" },
        { QStringLiteral("ministral-3b"), QStringLiteral("ministral"), QStringLiteral("Ministral 3 3B"),
          QStringLiteral("mistralai/Ministral-3-3B-Instruct-2512-GGUF/resolve/eb599d408350ea2bb60452cb86be7c7b2fc28227/"),
          QStringLiteral("Ministral-3-3B-Instruct-2512-Q8_0.gguf"), 3652204704,
          "8c2b72eb5861304fcfd5e82f1eddd6efa4115737f4239fd216a028a8852413ef", 4800000000, LocalModel::Mistral,
          QStringLiteral("Ministral-3-3B-Instruct-2512-BF16-mmproj.gguf"), 841501856,
          "70ca26e41ecea9da997e2887462ad68b848fbf64da011ff4107bbe7353519ee0" },
        { QStringLiteral("ministral-8b"), QStringLiteral("ministral"), QStringLiteral("Ministral 3 8B"),
          QStringLiteral("mistralai/Ministral-3-8B-Instruct-2512-GGUF/resolve/0102285ad796bd99af90f58de616092e5630e970/"),
          QStringLiteral("Ministral-3-8B-Instruct-2512-Q4_K_M.gguf"), 5198911904,
          "33e7a72cf5e6e2cfc2f2847075acc013d68bba023e35310cef86b5cf8fdca761", 6800000000, LocalModel::Mistral,
          QStringLiteral("Ministral-3-8B-Instruct-2512-BF16-mmproj.gguf"), 858283168,
          "e799380f596d152ff4026a72d409ecc89c96cd437676804bc3f2ab3bd6b486ec" },
        { QStringLiteral("ministral-14b"), QStringLiteral("ministral"), QStringLiteral("Ministral 3 14B"),
          QStringLiteral("mistralai/Ministral-3-14B-Instruct-2512-GGUF/resolve/74fac473c43357d7fb2671713608183cc72496d0/"),
          QStringLiteral("Ministral-3-14B-Instruct-2512-Q4_K_M.gguf"), 8239593024,
          "824e0f3373e69b84f2cae46fdcb9bd1ebc6ab3bfc7acc125d818b7b8178cc613", 10200000000, LocalModel::Mistral,
          QStringLiteral("Ministral-3-14B-Instruct-2512-BF16-mmproj.gguf"), 879258784,
          "ab7616148b7081030fd38e410c9213ce8346a8b0588291c8ca279058e78cfae7" },
        { QStringLiteral("eurollm-1.7b"), QStringLiteral("eurollm"), QStringLiteral("EuroLLM 1.7B"),
          QStringLiteral("mradermacher/EuroLLM-1.7B-Instruct-GGUF/resolve/1aa52b74d3ae149da5c6885d4693dea0fa572489/"),
          QStringLiteral("EuroLLM-1.7B-Instruct.Q8_0.gguf"), 1763775712,
          "2a8567f5247eb288dd7cd19efe541fa1c34f9a689ba7ed2974264499255b73f0", 2600000000, LocalModel::ChatMl },
        { QStringLiteral("eurollm-9b"), QStringLiteral("eurollm"), QStringLiteral("EuroLLM 9B"),
          QStringLiteral("mradermacher/EuroLLM-9B-Instruct-2512-GGUF/resolve/9e32d033922d35113b7f48055b8258b49ed0efe4/"),
          QStringLiteral("EuroLLM-9B-Instruct-2512.Q4_K_M.gguf"), 5582838912,
          "fe9b50d4ba67eb0131f1ceeaab2e56ea8fb6b2bbc37391d3219c791c3b140a28", 7200000000, LocalModel::ChatMl },
        { QStringLiteral("eurollm-22b"), QStringLiteral("eurollm"), QStringLiteral("EuroLLM 22B"),
          QStringLiteral("mradermacher/EuroLLM-22B-Instruct-2512-GGUF/resolve/4976cb0694d9e13592fffd61c2db500b0d0fced3/"),
          QStringLiteral("EuroLLM-22B-Instruct-2512.Q4_K_M.gguf"), 13658576320,
          "d2680ecbf23655a13d0de39d4eeaaedc94da9390fd482ecc95e36b155428d655", 16200000000, LocalModel::ChatMl },
        { QStringLiteral("granite-3b"), QStringLiteral("granite"), QStringLiteral("Granite 4.2 3B"),
          QStringLiteral("ibm-granite/granite-4.2-3b-GGUF/resolve/c40945d71cd90f249a56985e8155551a9188dc30/"),
          QStringLiteral("granite-4.2-3b-Q8_0.gguf"), 3892651552,
          "fbe986738041418e26de9e123ba740cb654931f85bf572a71bd01f9e6b85e53d", 5000000000, LocalModel::Granite },
        { QStringLiteral("granite-8b"), QStringLiteral("granite"), QStringLiteral("Granite 4.2 8B"),
          QStringLiteral("ibm-granite/granite-4.2-8b-GGUF/resolve/40810e10af3567962da08f06a982d795f4238bd5/"),
          QStringLiteral("granite-4.2-8b-Q4_K_M.gguf"), 5347917952,
          "16a9369d0805f80b7377d25d87f937a90c05dc04ad79173a52001e42c9aab311", 7000000000, LocalModel::Granite },
        { QStringLiteral("granite-30b"), QStringLiteral("granite"), QStringLiteral("Granite 4.2 30B"),
          QStringLiteral("ibm-granite/granite-4.2-30b-GGUF/resolve/b9528693a048ec5dd5a93a5ffd08595e71aa66b7/"),
          QStringLiteral("granite-4.2-30b-Q4_K_M.gguf"), 17721455328,
          "f299dace85d77ee0e24ca0b6720bd211b1f4cd1f65b9c0a2111e79692e29c9be", 20800000000, LocalModel::Granite }
    };

    return models;
}

bool ModelInfo::canSee() const
{
    return !visionFile.isEmpty();
}

ModelCatalog::Place ModelCatalog::place(const ModelInfo &model, const Hardware &hardware)
{
    if (model.memory <= hardware.gpu - GPU_RESERVED)
    {
        return OnGraphics;
    }

    // Half of the memory stays for Windows and other programs
    return model.memory <= qMin(hardware.ram / 2, PROCESSOR_LIMIT) ? OnProcessor : Nowhere;
}

QList<ModelInfo> ModelCatalog::best(const Hardware &hardware)
{
    QList<ModelInfo> result;
    // The place of the last model in the result
    Place chosen = Nowhere;

    for (const ModelInfo &model : all())
    {
        const Place where = place(model, hardware);

        if (result.isEmpty() || result.constLast().family != model.family)
        {
            result.append(model);
            chosen = where;
        }
        else if (where == OnGraphics || (where == OnProcessor && chosen != OnGraphics))
        {
            // A fast model on the graphics card beats a larger one on the processor
            result.last() = model;
            chosen = where;
        }
    }

    return result;
}

QList<ModelInfo> ModelCatalog::offered(const Hardware &hardware)
{
    QList<ModelInfo> result;

    for (const ModelInfo &largest : best(hardware))
    {
        for (const ModelInfo &model : all())
        {
            if (model.family == largest.family)
            {
                result.append(model);
            }

            // The models of a family are sorted by size
            if (model.id == largest.id)
            {
                break;
            }
        }
    }

    return result;
}
