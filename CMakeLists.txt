cmake_minimum_required(VERSION 3.21)

# Version of BinderMind: v[MAJOR].[MINOR]-b[BUILDRUN]
set(VERSION_MAJOR 0)
set(VERSION_MINOR 5)

project(BinderMind VERSION ${VERSION_MAJOR}.${VERSION_MINOR} LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Test build: unit tests plus an application that uses its own registry key and folder and is
# driven by tests/TestDriver.cpp. Never ship it.
option(BINDERMIND_TEST "Build the tests and the test variant of the application" OFF)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Qml Quick QuickControls2 QuickDialogs2 Network Svg Sql Pdf)

# QZipReader (Word and OpenDocument files) is a private class of Qt Gui
if(Qt6_VERSION VERSION_GREATER_EQUAL 6.10)
    find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
endif()

qt_standard_project_setup(REQUIRES 6.8)

# Content of downloaded design from Figma to Qt or similar
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/importedcontent/CMakeLists.txt")
    add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/importedcontent)
endif()

# ---------------------------------------------------------------------------
# BUILDRUN: increased by one on every build (buildrun.txt)
# ---------------------------------------------------------------------------
set(BINDERMIND_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(BINDERMIND_BUILDRUN_HEADER "${BINDERMIND_GENERATED_DIR}/BinderMind_buildrun.h")
set(BINDERMIND_BUILDRUN_ISS "${BINDERMIND_GENERATED_DIR}/BinderMind_version.iss")
set(_bump_arguments
    -DBUILDRUN_FILE=${CMAKE_SOURCE_DIR}/buildrun.txt
    -DHEADER_FILE=${BINDERMIND_BUILDRUN_HEADER}
    -DISS_FILE=${BINDERMIND_BUILDRUN_ISS}
    -DVERSION_MAJOR=${VERSION_MAJOR}
    -DVERSION_MINOR=${VERSION_MINOR})

# Make sure the header exists at configure time so the first compile works
execute_process(COMMAND ${CMAKE_COMMAND} ${_bump_arguments} -DBUMP=OFF
    -P ${CMAKE_SOURCE_DIR}/cmake/BumpBuildRun.cmake)

# Test builds do not count
if(NOT BINDERMIND_TEST)
    add_custom_target(bump_buildrun ALL
        COMMAND ${CMAKE_COMMAND} ${_bump_arguments} -DBUMP=ON
            -P ${CMAKE_SOURCE_DIR}/cmake/BumpBuildRun.cmake
        BYPRODUCTS ${BINDERMIND_BUILDRUN_HEADER} ${BINDERMIND_BUILDRUN_ISS}
        COMMENT "Increasing BinderMind BUILDRUN"
        VERBATIM)
endif()

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
include(cmake/Llama.cmake)

# Code without user interface, shared with the unit tests
set(BINDERMIND_CORE_SOURCES
    src/AnswerStats.h src/AnswerStats.cpp
    src/AnswerText.h src/AnswerText.cpp
    src/AskPrompt.h src/AskPrompt.cpp
    src/KnowledgeBase.h src/KnowledgeBase.cpp
    src/ModelCatalog.h src/ModelCatalog.cpp
    src/PageImage.h src/PageImage.cpp
    src/PagePdf.h src/PagePdf.cpp
    src/PageText.h src/PageText.cpp
    src/Temperatures.h src/Temperatures.cpp
    src/TextChunker.h src/TextChunker.cpp
    src/TextExtractor.h src/TextExtractor.cpp
)

qt_add_executable(BinderMind
    src/main.cpp
    src/AppInfo.h src/AppInfo.cpp
    src/Asker.h src/Asker.cpp
    src/HardwareInfo.h src/HardwareInfo.cpp
    src/HelpDocument.h src/HelpDocument.cpp
    src/LocalModel.h src/LocalModel.cpp
    src/ModelStore.h src/ModelStore.cpp
    src/NoNetwork.h src/NoNetwork.cpp
    src/PageReader.h src/PageReader.cpp
    src/Scanner.h src/Scanner.cpp
    src/Settings.h src/Settings.cpp
    src/SingleInstance.h src/SingleInstance.cpp
    src/Trainer.h src/Trainer.cpp
    src/TrayController.h src/TrayController.cpp
    ${BINDERMIND_CORE_SOURCES}
    resources/BinderMind.rc
)

if(NOT BINDERMIND_TEST)
    add_dependencies(BinderMind bump_buildrun)
endif()

target_include_directories(BinderMind PRIVATE ${BINDERMIND_GENERATED_DIR} src)
target_compile_definitions(BinderMind PRIVATE
    BINDERMIND_VERSION_MAJOR=${VERSION_MAJOR}
    BINDERMIND_VERSION_MINOR=${VERSION_MINOR}
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

qt_add_qml_module(BinderMind
    URI BinderMind
    QML_FILES
        qml/Main.qml
        qml/SplashWindow.qml
        qml/TrainWindow.qml
        qml/NoteDialog.qml
        qml/ScanWindow.qml
        qml/AskWindow.qml
        qml/SourceDialog.qml
        qml/ConfirmDialog.qml
        qml/SettingsDialog.qml
        qml/HelpDialog.qml
        qml/AboutDialog.qml
        qml/ExitDialog.qml
        qml/ImageButton.qml
        qml/PushButton.qml
        qml/IconButton.qml
    RESOURCES
        resources/icons/BinderMind.svg
        resources/images/splash.svg
        resources/images/train.svg
        resources/images/ask.svg
        resources/images/pronic_apps_logo.png
        resources/help/help.html
)

set_target_properties(BinderMind PROPERTIES WIN32_EXECUTABLE TRUE)

target_link_libraries(BinderMind PRIVATE
    Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Qml Qt6::Quick Qt6::QuickControls2
    Qt6::Network Qt6::Svg Qt6::Sql Qt6::Pdf
    user32 dxgi gdi32 pdh ole32 oleaut32 wiaguid llama ggml ggml-base mtmd delayimp)

# The DLLs of llama.cpp are loaded when a model is used for the first time, so BinderMind
# also starts on processors that cannot run them
target_link_options(BinderMind PRIVATE /DELAYLOAD:llama.dll /DELAYLOAD:ggml.dll /DELAYLOAD:ggml-base.dll /DELAYLOAD:mtmd.dll)
add_dependencies(BinderMind ggml-cpu ggml-vulkan)
add_custom_command(TARGET BinderMind POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${BINDERMIND_LLAMA_DLLS} $<TARGET_FILE_DIR:BinderMind>
    VERBATIM)

install(TARGETS BinderMind RUNTIME DESTINATION .)

# ---------------------------------------------------------------------------
# Tests: cmake -DBINDERMIND_TEST=ON, then ctest
# ---------------------------------------------------------------------------
if(BINDERMIND_TEST)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()

    target_sources(BinderMind PRIVATE tests/TestDriver.h tests/TestDriver.cpp)
    target_include_directories(BinderMind PRIVATE tests)
    target_compile_definitions(BinderMind PRIVATE BINDERMIND_TEST)

    qt_add_executable(tst_knowledge tests/tst_knowledge.cpp ${BINDERMIND_CORE_SOURCES})
    target_include_directories(tst_knowledge PRIVATE src)
    target_compile_definitions(tst_knowledge PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(tst_knowledge PRIVATE Qt6::Core Qt6::Gui Qt6::GuiPrivate Qt6::Sql Qt6::Pdf Qt6::Test gdi32 pdh)
    add_test(NAME tst_knowledge COMMAND tst_knowledge)
endif()

# ---------------------------------------------------------------------------
# Installer (Inno Setup): cmake --build <dir> --target installer
# ---------------------------------------------------------------------------
get_target_property(_bindermind_qmake Qt6::qmake IMPORTED_LOCATION)
get_filename_component(_bindermind_qt_bin "${_bindermind_qmake}" DIRECTORY)
find_program(BINDERMIND_WINDEPLOYQT windeployqt HINTS "${_bindermind_qt_bin}")
find_program(BINDERMIND_ISCC ISCC
    HINTS "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6"
          "C:/Program Files (x86)/Inno Setup 6"
          "C:/Program Files/Inno Setup 6")

set(BINDERMIND_DEPLOY_DIR "${CMAKE_BINARY_DIR}/deploy")

# The runtime of the compiler goes next to BinderMind.exe. windeployqt would only add the
# installer of the redistributable, so its DLLs are copied from Visual Studio instead
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)

if(BINDERMIND_WINDEPLOYQT AND BINDERMIND_ISCC AND NOT BINDERMIND_TEST)
    add_custom_target(installer
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${BINDERMIND_DEPLOY_DIR}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${BINDERMIND_DEPLOY_DIR}
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:BinderMind> ${BINDERMIND_LLAMA_DLLS} ${BINDERMIND_DEPLOY_DIR}
        COMMAND ${CMAKE_COMMAND} -E copy ${llama_SOURCE_DIR}/LICENSE ${BINDERMIND_DEPLOY_DIR}/llama.cpp-LICENSE.txt
        # Decoder of pictures inside mtmd.dll
        COMMAND ${CMAKE_COMMAND} -E copy ${llama_SOURCE_DIR}/vendor/wuffs/LICENSE ${BINDERMIND_DEPLOY_DIR}/wuffs-LICENSE.txt
        # The shader compiler inside ggml-vulkan.dll
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/vk-shaderc/_deps/shaderc-src/LICENSE ${BINDERMIND_DEPLOY_DIR}/shaderc-LICENSE.txt
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/vk-shaderc/_deps/glslang-src/LICENSE.txt ${BINDERMIND_DEPLOY_DIR}/glslang-LICENSE.txt
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/vk-shaderc/_deps/spirv-tools-src/LICENSE ${BINDERMIND_DEPLOY_DIR}/SPIRV-Tools-LICENSE.txt
        COMMAND ${CMAKE_COMMAND} -E env "PATH=${_bindermind_qt_bin};$ENV{PATH}"
            ${BINDERMIND_WINDEPLOYQT} --release --no-compiler-runtime --no-translations --no-opengl-sw
            --skip-plugin-types qmltooling,generic
            --exclude-plugins qpdf,qsqlodbc,qsqlpsql,qsqlmysql,qsqlmimer,qsqlibase,qsqloci
            --qmldir ${CMAKE_SOURCE_DIR}/qml ${BINDERMIND_DEPLOY_DIR}/BinderMind.exe
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} ${BINDERMIND_DEPLOY_DIR}
        COMMAND ${BINDERMIND_ISCC} /Q
            "/DSourceDir=${BINDERMIND_DEPLOY_DIR}"
            "/DVersionFile=${BINDERMIND_BUILDRUN_ISS}"
            "/O${CMAKE_SOURCE_DIR}/installables"
            ${CMAKE_SOURCE_DIR}/installer/BinderMind.iss
        DEPENDS BinderMind
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/installer
        COMMENT "Building BinderMind installer"
        VERBATIM)
else()
    message(STATUS "BinderMind: 'installer' target disabled (windeployqt or Inno Setup not found, or test build)")
endif()
