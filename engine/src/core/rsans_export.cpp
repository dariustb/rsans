#include <rsans_export.h>

#include <rsans_ass.h>
#include <rsans_data.h>
#include <rsans_process.h>
#include <rsans_task.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <memory>
#include <sstream>
#include <string>
#include <stdexcept>
#include <system_error>
#include <vector>

#include <cerrno>
#include <cstring>
#include <fcntl.h>   // fcntl
#include <stdlib.h>  // mkdtemp

namespace  {

// The subtitles for one export, in a temporary file from std::tmpfile. It has
// no name, so it's gone as soon as it's closed or the engine ends, however it
// ends (even by SIGKILL). ffmpeg, started while this is open, reads it through
// /dev/fd: the file stays open across exec for it, rewound so it starts at the
// top (on macOS, ffmpeg's copy shares this file's position).
class TempSubtitles {
  private:
    std::unique_ptr<std::FILE, int (*)(std::FILE*)> d_file;

  public:
    explicit TempSubtitles(const std::string& text) : d_file(std::tmpfile(), &std::fclose) {
        if (!d_file) {
            throw std::runtime_error("Can't make a temporary file for the subtitles: " +
                                     std::string(std::strerror(errno)));
        }
        if (std::fwrite(text.data(), 1, text.size(), d_file.get()) != text.size() ||
            std::fflush(d_file.get()) != 0 || std::fseek(d_file.get(), 0, SEEK_SET) != 0) {
            throw std::runtime_error("Can't write the subtitles to a temporary file: " +
                                     std::string(std::strerror(errno)));
        }
        const int fd = fileno(d_file.get());
        const int flags = ::fcntl(fd, F_GETFD);
        if (flags == -1 || ::fcntl(fd, F_SETFD, flags & ~FD_CLOEXEC) == -1) {
            throw std::runtime_error("Can't pass the subtitles to ffmpeg: " +
                                     std::string(std::strerror(errno)));
        }
    }

    // Where ffmpeg can open it, while this is open
    std::string path() const { return "/dev/fd/" + std::to_string(fileno(d_file.get())); }
};

// Escapes a value placed inside an ffmpeg filtergraph (e.g. movie=<path>).
// ffmpeg parses these in two passes, each with its own special characters,
// so the value is escaped once per pass. See "Notes on filtergraph escaping"
// in the ffmpeg-filters documentation.
std::string escapeFilterValue(const std::string& value) {
    const auto escapeChars = [](const std::string& input, const std::string& special) {
        std::string escaped;
        for (const char c : input) {
            if (special.find(c) != std::string::npos) {
                escaped += '\\';
            }
            escaped += c;
        }
        return escaped;
    };

    const std::string optionLevel = escapeChars(value, "\\':");
    return escapeChars(optionLevel, "\\'[],;");
}

// One of the mesh's glows: a radial gradient, as CSS draws one, from its color
// at the center to clear at 70% of the way to its edge
struct Glow {
    double x, y;              // Center, as a fraction of the width and height
    double radiusX, radiusY;  // As a fraction of the width and height
    int rgb[3];
    double alpha;
};

// The app's background (gui/src/app.css: --grain-under and --grain-layers),
// bottom glow first
const int meshBase[3] = {0x0e, 0x0f, 0x12};
const Glow meshGlows[] = {
    {0.22, 0.78, 0.40, 0.40, {236, 102, 170}, 0.07},
    {0.85, 0.10, 0.40, 0.45, {84, 132, 255}, 0.08},
    {0.90, 0.72, 0.55, 0.60, {84, 132, 255}, 0.18},
    {0.10, 0.12, 0.55, 0.60, {236, 102, 170}, 0.14},
};

// A geq expression for one channel of the mesh. Each glow's strength goes in
// a variable, then the grain's: white, in 2-pixel grains so it survives the
// encoder, as faint as the app's (0.2 * noise - 0.07, noise averaging 0.5).
std::string meshChannel(int channel) {
    std::ostringstream expr;
    constexpr int count = sizeof(meshGlows) / sizeof(meshGlows[0]);
    for (int i = 0; i < count; ++i) {
        const Glow& g = meshGlows[i];
        expr << "st(" << i << "," << g.alpha << "*max(0,1-hypot((X/W-" << g.x << ")/" << g.radiusX
             << ",(Y/H-" << g.y << ")/" << g.radiusY << ")/0.7));";
    }
    // Two hashes of the grain's position, each 0 to 1, averaged for noise
    const auto hash = [](double a, double b, double scale) {
        std::ostringstream h;
        h.precision(10);
        h << "mod(abs(sin(floor(X/2)*" << a << "+floor(Y/2)*" << b << "))*" << scale << ",1)";
        return h.str();
    };
    expr << "st(" << count << ",max(0,0.1*(" << hash(12.9898, 78.233, 43758.5453) << "+"
         << hash(39.346, 11.135, 24634.6345) << ")-0.07));";

    std::string value = std::to_string(meshBase[channel]);
    for (int i = 0; i < count; ++i) {
        value = "(" + value + ")*(1-ld(" + std::to_string(i) + "))+" +
                std::to_string(meshGlows[i].rgb[channel]) + "*ld(" + std::to_string(i) + ")";
    }
    expr << "(" << value << ")*(1-ld(" << count << "))+255*ld(" << count << ")";
    return expr.str();
}

// The lavfi source behind the video: a plain color, or the mesh, drawn once
// and repeated for the whole video
std::string backgroundSource(const ProjectData& data) {
    std::ostringstream source;
    const std::string size = std::to_string(data.video.width) + "x" + std::to_string(data.video.height);
    if (data.video.background != MESH_BACKGROUND) {
        source << "color=c=" << escapeFilterValue(data.video.background)
               << ":s=" << size << ":d=" << data.audio.length;
        return source.str();
    }
    source << "color=c=black:s=" << size << ":r=25:d=0.04,format=gbrp,geq="
           << "r=" << escapeFilterValue(meshChannel(0))
           << ":g=" << escapeFilterValue(meshChannel(1))
           << ":b=" << escapeFilterValue(meshChannel(2))
           << ",loop=loop=-1:size=1,trim=duration=" << data.audio.length;
    return source.str();
}

// Lines ffmpeg writes for -progress are "key=value" with no spaces, unlike
// its log lines
bool isProgressLine(const std::string& line) {
    const std::size_t equals = line.find('=');
    if (equals == std::string::npos || equals == 0) {
        return false;
    }
    if (line.find(' ') != std::string::npos) {
        return false;
    }
    return std::all_of(line.begin(), line.begin() + static_cast<std::ptrdiff_t>(equals),
                       [](unsigned char c) { return std::islower(c) || std::isdigit(c) || c == '_'; });
}

// Turns ffmpeg's -progress lines into a fraction of the video's length
class FfmpegProgress {
  private:
    const ProgressHandler& d_onProgress;
    double d_durationUs;
    double d_lastFraction = -1.0;

    void report(double fraction) {
        fraction = std::clamp(fraction, 0.0, 1.0);
        if (fraction > d_lastFraction && d_onProgress) {
            d_lastFraction = fraction;
            d_onProgress(fraction);
        }
    }

  public:
    FfmpegProgress(const ProgressHandler& onProgress, double durationSeconds)
    : d_onProgress(onProgress)
    , d_durationUs(durationSeconds * 1'000'000.0) {}

    void handle(const std::string& line) {
        const std::size_t equals = line.find('=');
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);

        if (key == "progress" && value == "end") {
            report(1.0);
        } else if (key == "out_time_us" && d_durationUs > 0.0) {
            char* end = nullptr;
            const long long timeUs = std::strtoll(value.c_str(), &end, 10);
            if (end != value.c_str()) {  // Skips "N/A"
                report(static_cast<double>(timeUs) / d_durationUs);
            }
        }
    }
};

int executeFfmpegBuild(const ProjectData& data,
                       const std::string& outputVideoPath,
                       const std::string& ffmpegPath,
                       const std::string& assPath,
                       const std::string& fontsDir,
                       const FfmpegOutputHandler& onOutput,
                       const ProgressHandler& onProgress,
                       const CancelFlag* cancel) {
    std::ostringstream filterGraph;
    filterGraph << "movie=" << escapeFilterValue(data.header.media) << ","
                << "scale=" << data.video.width << ":-1";
    if (data.header.mediaHeight > 0) {
        // The cover stops where the lyrics begin, moved up by the offset but no
        // further than its bottom. Quoted: the commas are part of min().
        filterGraph << ",crop=iw:'min(ih," << data.header.mediaHeight << ")'"
                    << ":0:'min(" << data.header.mediaOffset << ",ih-oh)'";
    }
    filterGraph << "[cover];[0:v][cover]"
                << "overlay=0:0,"
                << "subtitles=" << escapeFilterValue(assPath)
                << ":fontsdir=" << escapeFilterValue(fontsDir);

    // Arguments go straight to ffmpeg without a shell, so they need no quoting.
    // -nostdin: don't read keypresses meant for the caller
    // -nostats -progress pipe:1: replace the '\r' status line with
    //   machine-readable key=value progress lines on stdout
    const std::vector<std::string> args = {
        ffmpegPath, "-nostdin", "-nostats", "-progress", "pipe:1", "-y",
        "-f", "lavfi", "-i", backgroundSource(data),
        "-i", data.audio.path,
        "-vf", filterGraph.str(),
        "-c:v", "libx264", "-c:a", "aac", "-shortest",
        outputVideoPath
    };

    constexpr std::size_t maxRecentLines = 10;
    std::deque<std::string> recentOutput;
    FfmpegProgress progress(onProgress, data.audio.length);

    const int result = runProcess(args, [&](const std::string& line) {
        if (isProgressLine(line)) {
            progress.handle(line);
            return;
        }
        if (onOutput) {
            onOutput(line);
        }
        recentOutput.push_back(line);
        if (recentOutput.size() > maxRecentLines) {
            recentOutput.pop_front();
        }
    }, cancel);

    if (result != 0) {
        std::string message = "ffmpeg command failed with exit code " +
                              std::to_string(result);
        if (!recentOutput.empty()) {
            message += "\nLast ffmpeg output:";
            for (const std::string& outputLine : recentOutput) {
                message += "\n  " + outputLine;
            }
        }
        throw std::runtime_error(message);
    }

    return 0;
}

}

StagedFonts::StagedFonts(const std::vector<std::string>& fontPaths) {
    std::string pattern = (std::filesystem::temp_directory_path() / "rsans-fonts-XXXXXX").string();
    if (::mkdtemp(pattern.data()) == nullptr) {
        throw std::runtime_error("Can't make a temporary folder for the fonts: " +
                                 std::string(std::strerror(errno)));
    }
    d_dir = pattern;

    std::vector<std::filesystem::path> copied;  // Originals, to copy each once
    try {
        for (const std::string& path : fontPaths) {
            std::error_code ec;
            const std::filesystem::path original = std::filesystem::weakly_canonical(path, ec);
            const auto seen = std::find(copied.begin(), copied.end(), original);
            if (seen != copied.end()) {
                d_files.push_back(d_files[static_cast<std::size_t>(seen - copied.begin())]);
                continue;
            }
            const std::filesystem::path copy = std::filesystem::path(d_dir) /
                (std::to_string(copied.size()) + "-" + original.filename().string());
            std::filesystem::copy_file(path, copy, ec);
            if (ec) {
                throw std::runtime_error("Can't copy the font " + path + " for the export: " + ec.message());
            }
            copied.push_back(original);
            d_files.push_back(copy.string());
        }
    } catch (...) {
        std::error_code ec;
        std::filesystem::remove_all(d_dir, ec);
        throw;
    }
}

StagedFonts::~StagedFonts() {
    std::error_code ec;
    std::filesystem::remove_all(d_dir, ec);
}

int exportVideo(const ProjectData& data,
                const std::string& outputVideoPath,
                const std::string& ffmpegPath,
                const FfmpegOutputHandler& onOutput,
                const ProgressHandler& onProgress,
                const CancelFlag* cancel,
                const StageHandler& onStage) {
    throwIfCancelled(cancel, "Export cancelled");

    if (onStage) {
        onStage("building-subtitles");
    }
    const TempSubtitles subtitles(Ass(data).text());

    try {
        // Copied now, for this render only, and deleted when it ends
        const StagedFonts fonts({data.header.fontPath, data.layout.fontPath});
        if (onStage) {
            onStage("rendering");
        }
        return executeFfmpegBuild(data, outputVideoPath, ffmpegPath, subtitles.path(), fonts.dir(),
                                  onOutput, onProgress, cancel);
    } catch (const CancelledError&) {
        // A cancelled export leaves no half-written video behind
        std::error_code ec;
        std::filesystem::remove(outputVideoPath, ec);
        throw CancelledError("Export cancelled");
    }
}
