# BinderMind

*Quiet shelf that remembers everything.*

BinderMind is a local knowledge manager for Windows 11. You give it your documents and notes (**Train**) and ask
questions (**Ask**). A language model on your own computer answers with their help, names its sources and adds its
general knowledge. Documents, notes and questions never leave the computer.

![BinderMind main screenshot](screen_1.png)

![BinderMind training screenshot](screen_2.png)

![BinderMind chat screenshot](screen_3.png)

Made by Pronic Apps, Roman Verhovšek s.p. Written in C++ and QML with Qt 6 and [llama.cpp](https://github.com/ggml-org/llama.cpp).

## For users

1. Install `BinderMindSetup-v[MAJOR].[MINOR]-b[BUILDRUN].exe` and start BinderMind.
2. Open **BinderMind > Settings** and download a language model. BinderMind looks at the processor, memory and graphics
   card and recommends the size of every family (Qwen, Gemma 4, Ministral, EuroLLM, Granite) that suits the computer best.
   The smaller sizes are offered too: they are faster and need less memory, but answer less well.
3. Press **Train** and add files, folders or notes. **Scan pages** reads printed and handwritten pages from a scanner, photos or
   scanned PDF files; you check the text and save it with the pictures of the pages as a PDF file that is trained.
4. Press **Ask**. Below every answer BinderMind shows the tokens of the request and the response, the time and the writing
   speed. They are counted while the model works.

The bar at the bottom of the main window shows the temperatures of the processor (CPU) and graphics card (GPU). From 90 °C on
they are highlighted.

Readable files: PDF, docx, odt, HTML, Markdown, text, log, CSV, JSON, XML, YAML, INI. The built-in help (F1) explains the rest.

| Data | Place | New version | Uninstall |
| --- | --- | --- | --- |
| Settings | `HKCU\Software\BinderMind\BinderMind` | kept | deleted |
| Language models | `%LOCALAPPDATA%\BinderMind\models` | kept | deleted |
| Knowledge | `%LOCALAPPDATA%\BinderMind\knowledge.db` | kept | asks; a silent uninstall keeps it |
| Scanned pages (PDF) | `%LOCALAPPDATA%\BinderMind\scans` | kept | together with the knowledge |

## What "training" means

Training does **not** change the weights of the language model. That would need far more memory and time than a desktop has,
and single facts could not be corrected or forgotten. Instead BinderMind uses retrieval:

1. `TextExtractor` reads the text of a document, `TextChunker` cuts it into overlapping passages of up to 1200 characters.
2. `KnowledgeBase` stores them in SQLite with a full-text index (FTS5, no accents, open word ends).
3. For a question the six best passages (BM25) are put in front of it (`AskPrompt`), and the model writes the answer.

## How pages are read

1. `Scanner` opens the scan window of Windows (WIA 2). `PageImage` reads pictures and draws the pages of PDF files.
2. `LocalModel::look` shows the picture to the chosen model with mtmd, the part of llama.cpp for pictures. Models that can see (Qwen,
   Gemma 4, Ministral) need a second file (mmproj), which `ModelStore` downloads as `[model]-vision.gguf`.
3. `PageText` holds the requests and removes endless repetitions. The model notes every drawing or photo in its text
   (`[Picture: ...]`). When there are any, `LocalModel::lookAgain` asks for their places, and `PageImage::fit` moves the frames to
   the end of the ink. The notes become marks like `![a red car](picture-1)`.
4. The user corrects the text and the frames. `PagePdf` cuts the pictures out and writes a PDF file with real text, which is trained.

`PageReader` has a model of its own and frees it after the last page. Because two models do not fit into the memory, questions
(`Asker`) wait while pages are read. When the graphics card has too little memory, the processor does the work.

## Build

Needed: Windows 11, Visual Studio 2022 (C++), Qt 6.8 or newer for MSVC 2022 64-bit **with the extension Qt PDF**, CMake,
Ninja, and Inno Setup 6 for the installer. In an "x64 Native Tools Command Prompt for VS 2022":

```
set PATH=C:\Qt\6.12.1\msvc2022_64\bin;%PATH%
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/msvc2022_64
cmake --build build/release
cmake --build build/release --target installer
```

The first configuration downloads llama.cpp, the Vulkan headers and the shader compiler (fixed versions, see
`cmake/Llama.cmake`); the first build takes a while. The Vulkan SDK is not needed.

The version is `VERSION_MAJOR` and `VERSION_MINOR` in `CMakeLists.txt` plus BUILDRUN in `buildrun.txt`, which every build
increases by one, also the build of the installer. Installers are written to `installables/`.

After changing `resources/icons/BinderMind.svg`:

```
cmake -S tools/icongen -B build/icongen -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/msvc2022_64
cmake --build build/icongen
build\icongen\icongen resources/icons/BinderMind.svg resources/icons/BinderMind.ico installer
```

## Tests

```
cmake -S . -B build/test -G Ninja -DCMAKE_BUILD_TYPE=Release -DBINDERMIND_TEST=ON -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/msvc2022_64
cmake --build build/test
ctest --test-dir build/test --output-on-failure
```

`tests/tst_knowledge.cpp` tests everything between a document and the prompt. The test variant of the application uses its own
registry key and folder (`BinderMindTest`), never the data of the user. `tests/TestDriver` drives it through environment
variables (see `TestDriver.h`), for example:

```
set BINDERMIND_ADD=C:\some\folder
set BINDERMIND_ASK=First question?|Second question?
set BINDERMIND_SHOTS=C:\pictures
build\test\BinderMind.exe
```

## Source code

| File | Task |
| --- | --- |
| `src/main.cpp` | Start; hands the C++ objects to QML (module `BinderMind.Core`) |
| `src/Trainer` | Background training; list of documents and notes |
| `src/TextExtractor`, `src/TextChunker` | Text of documents, passages |
| `src/KnowledgeBase` | SQLite database and search |
| `src/Asker`, `src/AskPrompt`, `src/AnswerText` | Conversation, prompt, answers without pictures and links |
| `src/PageReader`, `src/PageImage`, `src/PageText`, `src/PagePdf`, `src/Scanner` | Scanned pages: list and background work, pictures, texts, PDF file, scanner |
| `src/AnswerStats` | Tokens, time and speed below an answer |
| `src/LocalModel` | llama.cpp on the graphics card (Vulkan) or the processor (always with the setting **CPU only**) |
| `src/ModelCatalog`, `src/HardwareInfo` | Known models; which ones suit the computer |
| `src/Temperatures` | Temperatures of the processor and graphics card in the status bar |
| `src/ModelStore` | Download with checksum, continue, delete |
| `src/Settings`, `src/SingleInstance`, `src/TrayController`, `src/HelpDocument`, `src/AppInfo` | Settings, one instance, tray, help, version |
| `src/NoNetwork` | The user interface has no network access |
| `qml/` | Windows and dialogs; `Main.openWindow` opens each of them once |
| `installer/BinderMind.iss` | Installer |

A new model needs an entry in `src/ModelCatalog.cpp` with a fixed revision, size and SHA-256 (also of its mmproj file when it can see), and the marks of its chat
template in `src/LocalModel.cpp`.

## Known gaps

- The search compares words, not meanings: a question in another language than the document, or with synonyms only, finds nothing.
- Scanned PDF files are only read in the window "Scan pages", not when they are added as files. Old Word files (doc), presentations
  and spreadsheets are not read.
- Models misread words, above all in handwriting, and do not always notice it. The text has to be checked.
- Models miss some pictures or frame them badly (Ministral often); the user can frame them by hand. Only the description of a
  picture is trained, not the picture itself.
- Photos in the formats HEIC, WebP and TIFF cannot be added. Unsaved pages are lost when BinderMind ends.
- A page may have about 4000 tokens of text; the rest of a fuller page is missing (BinderMind says so).
- Changed files are only read again after **Train again**.
- Windows does not tell the temperature of the processor without a driver of its own. BinderMind shows the one of the graphics
  inside the processor (same chip), otherwise the hottest thermal zone of the computer, which can differ. Some computers have
  neither, and "–" is shown. BinderMind only shows temperatures; it does not slow down or stop when they are high.
- The knowledge is not encrypted, and conversations are not saved.
- Only the text of a document counts; pictures and the layout of tables are lost.
- The user interface is in English only. The models answer in the language of the question.
- The installer is not signed, so Windows SmartScreen warns about it.
- When the installer runs with another administrator account, uninstalling cleans the settings and models of that account only.
- "Run BinderMind" on the last page of the installer starts it with administrator rights; files cannot be dropped
  into the training window then. Start it from the Start menu instead.
- CLAUDE.md was written from the one of a mail program. What it says about mails (unread number, mail notifications, the
  tab "Mailbox", accounts and contacts) does not exist here; the tray has Train and Ask instead.
