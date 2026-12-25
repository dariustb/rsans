cmake_minimum_required(VERSION 3.28)

# The version is kept in one place, gui/package.json, for the whole repository.
# RSANS_VERSION is it in full (e.g. 0.1.0-beta.1); project() takes only its
# numbers, so PROJECT_VERSION leaves out any pre-release part.
set(RSANS_VERSION_FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gui/package.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RSANS_VERSION_FILE}")
file(READ "${RSANS_VERSION_FILE}" RSANS_PACKAGE_JSON)
string(JSON RSANS_VERSION GET "${RSANS_PACKAGE_JSON}" version)
if(NOT RSANS_VERSION MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+)")
  message(FATAL_ERROR "gui/package.json has no valid version: '${RSANS_VERSION}'")
endif()
project(rsans VERSION ${CMAKE_MATCH_1} LANGUAGES CXX)
message(STATUS "RSANS version ${RSANS_VERSION}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# Fetch CMUdict from GitHub. It has no releases, so it's pinned to a commit
# (master on 2025-10-24); every build of a release ships the same dictionary.
FetchContent_Declare(
    cmudict
    GIT_REPOSITORY https://github.com/cmusphinx/cmudict.git
    GIT_TAG 74790861f652b15e4ac49015a90074ad62a27690
)
FetchContent_MakeAvailable(cmudict)

# Copy the pronouncing dictionary and its license to engine/cmudict/, where the
# GUI finds it during development
set(CMUDICT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/cmudict)
file(MAKE_DIRECTORY ${CMUDICT_DIR})
file(COPY ${cmudict_SOURCE_DIR}/cmudict.dict
     DESTINATION ${CMUDICT_DIR})
file(COPY ${cmudict_SOURCE_DIR}/LICENSE
     DESTINATION ${CMUDICT_DIR})

# Download a Whisper model to engine/models/, once, as part of the build, so
# analyze works straight away. Off in CI (GitHub Actions), which has no use for
# it; configure with -DRSANS_DOWNLOAD_WHISPER_MODEL=OFF to skip it anywhere.
if(DEFINED ENV{GITHUB_ACTIONS})
    set(downloadModelDefault OFF)
else()
    set(downloadModelDefault ON)
endif()
option(RSANS_DOWNLOAD_WHISPER_MODEL "Download a Whisper model to engine/models/ when building" ${downloadModelDefault})
set(RSANS_WHISPER_MODEL "base.en" CACHE STRING "The Whisper model the build downloads (base.en, base, ...)")

if(RSANS_DOWNLOAD_WHISPER_MODEL)
    if(DEFINED ENV{GITHUB_ACTIONS})
        message(FATAL_ERROR "RSANS_DOWNLOAD_WHISPER_MODEL is not allowed in GitHub Actions")
    endif()
    set(MODELS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/models)
    set(modelFile ${MODELS_DIR}/ggml-${RSANS_WHISPER_MODEL}.bin)
    file(MAKE_DIRECTORY ${MODELS_DIR})
    add_custom_command(
        OUTPUT ${modelFile}
        COMMAND ${CMAKE_COMMAND} -DMODEL=${RSANS_WHISPER_MODEL} -DDESTINATION=${modelFile}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/DownloadWhisperModel.cmake
        COMMENT "Downloading Whisper model ${RSANS_WHISPER_MODEL}"
        VERBATIM
    )
    add_custom_target(whisper_model ALL DEPENDS ${modelFile})
endif()

# The whisper.cpp checkout the desktop app lists and downloads Whisper models
# from; gui/src-tauri/build.rs reads it from here. Empty for the copy CMake
# fetches to build the engine (engine/build/_deps/whisper-src).
set(RSANS_WHISPER_CPP_DIR "" CACHE PATH "whisper.cpp checkout the desktop app uses for Whisper models (default: the fetched copy)")

include(CTest)

add_subdirectory(src)
add_subdirectory(tests)

# Run clang-tidy on project targets only (not on fetched dependencies)
set_target_properties(rsans-engine rsans_cli rsans_core rsans_io test_rsans
    PROPERTIES CXX_CLANG_TIDY "clang-tidy"
)

install(TARGETS rsans-engine
    RUNTIME DESTINATION bin
)
