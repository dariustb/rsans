#include <iostream>
#include <ostream>
#include <rsans_ass.h>

#include <rsans_data.h>
#include <rsans_font_metrics.h>

#include <ass/ass.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <optional>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr int VIDEO_START_TIME = 0;
constexpr int LYRICS_BOTTOM_MARGIN = 75;  // Below the lowest line that scrolling shows
constexpr int RETURN_MS = 1500;           // How long the lyrics take to rubberband back to the start, at the end of the video
constexpr int MIN_RETURN_MS = 500;        // As short as the return gets, to keep BREATHING_MS after the last word
constexpr int BREATHING_MS = 2000;        // Kept still after the last word, as far as there's time, before the return
constexpr int STOP_MS = 1000;             // How long the lyrics take to slow to a stop after the last word
constexpr int RETURN_STEPS = 24;          // Straight slides the return is made of
constexpr int STOP_STEPS = 4;             // Straight slides the stop is made of, easing out

// How much of the way back is still to go, part way (0 to 1) through the
// return: snapping back, overshooting the start and settling on it as a
// stretched rubber band does, exactly there at the end
double rubberbandLeft(double progress) {
    constexpr double DAMPING = 5;      // How quickly the swings die down
    constexpr double SWINGS = 2.5;     // Half swings: it crosses the start at 0.2 and 0.6, and lands at 1
    constexpr double PI = 3.14159265358979323846;
    return std::exp(-DAMPING * progress) * std::cos(SWINGS * PI * progress);
}

// Subtitle times are in hundredths of a second
int64_t roundToCs(double ms) { return std::llround(ms / 10.0) * 10; }
int64_t floorToCs(double ms) { return static_cast<int64_t>(std::floor(ms / 10.0)) * 10; }
int64_t ceilToCs(double ms) { return static_cast<int64_t>(std::ceil(ms / 10.0)) * 10; }

namespace StyleName {
    std::string LyricText = "LyricText";
    std::string LyricHighlight = "LyricHighlight";
    std::string HeaderTitle = "HeaderTitle";
    std::string HeaderArtist = "HeaderArtist";
    std::string HeaderBackground = "HeaderBackground";
}

void silentAssLog(int, const char*, va_list, void*) {}

std::string formatTime(int ms) {
    const int cs = (ms / 10) % 100;
    const int sec = (ms / 1000) % 60;
    const int min = (ms / 60000) % 60;
    const int hour = ms / 3600000;

    std::ostringstream oss;
    oss << hour << ":"
        << (min < 10 ? "0" : "") << min << ":"
        << (sec < 10 ? "0" : "") << sec << "."
        << (cs < 10 ? "0" : "") << cs;
    return oss.str();
}

std::string getGroupNameFromValue(int value) {
    return StyleName::LyricHighlight + "_" + std::to_string(value);
}

void getImageDimensions(const std::string& path, int& width, int& height) {
    int channels = 0;

    unsigned char* data = stbi_load(path.c_str(),
                                     &width,
                                     &height,
                                     &channels,
                                     0);

    if (!data)
        throw std::runtime_error("Failed to load image: " + path);

    stbi_image_free(data);
}

}

Ass::Ass(const ProjectData& data)
    : d_data(data)
    , d_lineInfo_p(std::make_unique<LineInfo>(data.tokens))
    , d_lyricsSizeScale(assFontSizeScale(data.layout.fontPath))
    , d_headerSizeScale(assFontSizeScale(data.header.fontPath))
{
    // Init libass stuff
    d_library_p.reset(ass_library_init());
    if (!d_library_p) {
        throw std::runtime_error("Failed to initialize libass library");
    }
    ass_set_message_cb(d_library_p.get(), silentAssLog, nullptr);

    d_renderer_p.reset(ass_renderer_init(d_library_p.get()));
    if (!d_renderer_p) {
        throw std::runtime_error("Failed to initialize libass renderer");
    }
    ass_set_storage_size(d_renderer_p.get(), data.video.width, data.video.height);
    ass_set_frame_size(d_renderer_p.get(), data.video.width, data.video.height);

    // Load header font into the library so it is available for measurement and rendering
    {
        std::ifstream fontFile(data.header.fontPath, std::ios::binary | std::ios::ate);
        if (fontFile.is_open()) {
            const std::streamsize size = fontFile.tellg();
            fontFile.seekg(0, std::ios::beg);
            std::vector<char> fontData(size);
            fontFile.read(fontData.data(), size);
            ass_add_font(d_library_p.get(), data.header.fontName.c_str(),
                         fontData.data(), static_cast<int>(size));
        }
    }

    ass_set_fonts(d_renderer_p.get(), data.layout.fontPath.c_str(),
    data.layout.fontName.c_str(), ASS_FONTPROVIDER_NONE, nullptr, 0);

    int mediaHeight = 0;
    int mediaWidth  = 0;
    getImageDimensions(d_data.header.media, mediaWidth, mediaHeight);
    
    // The project's line height; validation requires it, but a project that
    // skipped validation still gets lines spaced by the font's own height
    d_lineHeight = d_data.layout.lineHeight > 0 ? d_data.layout.lineHeight : renderAssHeight(StyleName::LyricText);
    d_leftMargin = 50.0;  // TODO: Get left & top Margin to project.json instead
    d_mediaBottom = d_data.header.mediaHeight > 0
        ? d_data.header.mediaHeight
        : static_cast<int>(mediaHeight * static_cast<double>(d_data.video.width) / mediaWidth);
    d_topMargin  = 75.0 + d_mediaBottom;
    planScroll();

    // Set up ASS file stuff
    buildScriptInfo(d_ss);
    buildStyleInfo(d_ss);
    buildStyles(d_ss);
    buildEventInfo(d_ss);
    buildHeaderLabel(d_ss);
    buildEvents(d_ss);
    buildHighlights(d_ss);
}

std::string Ass::text() const {
    return d_ss.str();
}

int Ass::renderAssHeight(const std::string& styleName = StyleName::LyricText) {
    // Set temp ASS string for format info
    const std::string glyphText = "Hg";  // chars use the top and bottom of the glyph space
    std::ostringstream oss;

    buildScriptInfo(oss);
    buildStyleInfo(oss);
    buildStyles(oss);
    buildEventInfo(oss);

    oss << "Dialogue: 0,0:00:00.00,0:00:10.00," << styleName << ",,0,0,0,,{\\an7\\pos(0,0)}" << glyphText << "\n";

    std::unique_ptr<ASS_Track, TrackDeleter> track(ass_read_memory(
        d_library_p.get(),
        const_cast<char*>(oss.str().c_str()),
        oss.str().size(),
        nullptr));

    if (!track) {
        return 0;
    }

    int detect_change = 0;
    ASS_Image* img = ass_render_frame(d_renderer_p.get(), track.get(), 0, &detect_change);

    int maxY = 0;
    for (ASS_Image* cur = img; cur; cur = cur->next) {
        if (cur->w > 0 && cur->h > 0) {
            int bottom = cur->dst_y + cur->h;
            if (bottom > maxY) {
                maxY = bottom;
            }
        }
    }

    return maxY;
}

int Ass::renderAssWidth(const std::string& text, const std::string& styleName  = StyleName::LyricText) {
    std::ostringstream oss;

    buildScriptInfo(oss);
    buildStyleInfo(oss);
    buildStyles(oss);
    buildEventInfo(oss);

    oss << "Dialogue: 0,0:00:00.00,0:00:10.00," << styleName << ",,0,0,0,,{\\an7\\pos(0,0)}" << text << "\n";

    std::unique_ptr<ASS_Track, TrackDeleter> track(ass_read_memory(
        d_library_p.get(),
        const_cast<char*>(oss.str().c_str()),
        oss.str().size(),
        nullptr));

    if (!track) {
        return 0;
    }

    int detect_change = 0;
    ASS_Image* img = ass_render_frame(d_renderer_p.get(), track.get(), 0, &detect_change);

    int maxX = 0;
    for (ASS_Image* cur = img; cur; cur = cur->next) {
        if (cur->w > 0 && cur->h > 0) {
            int right = cur->dst_x + cur->w;
            if (right > maxX) {
                maxX = right;
            }
        }
    }

    return maxX;
}

// How far the text advances, as a browser measures it: to where the next letter
// would start, not just to its last letter's ink
int Ass::getStringWidth(const std::string& text, const std::string& styleName = StyleName::LyricText) {
    const std::string sentinel = "|";  // Trailing spaces get removed in libass render
    const int combined = renderAssWidth(text + sentinel, styleName);
    const int sentinelWidth = renderAssWidth(sentinel, styleName);
    return combined - sentinelWidth;
}

// Where a line of lyrics starts: at the margin, or centered on the video
double Ass::lineLeftX(const std::string& lineText) {
    if (d_data.layout.align == "center") {
        return (d_data.video.width - getStringWidth(lineText)) / 2.0;
    }
    return d_leftMargin;
}

void Ass::buildScriptInfo(std::ostringstream& ss) {
    ss << "[Script Info]\n"
       << "Title: RSANS Generated ASS\n"
       << "ScriptType: v4.00+\n"
       << "PlayResX: " << d_data.video.width << "\n"
       << "PlayResY: " << d_data.video.height << "\n\n";
}

void Ass::buildStyleInfo(std::ostringstream& ss) {
    ss << "[V4+ Styles]\n"
       << "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, "
       << "OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, "
       << "ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, "
       << "Alignment, MarginL, MarginR, MarginV, Encoding\n";
}

void Ass::buildStyles(std::ostringstream& ss) {
    // Text in its color, or the default; only the fill changes, with no outline
    const auto textStyle = [](const std::string& name, const std::string& font, double size,
                              Alignment alignment, const std::string& color) {
        Style style(name, font, size, alignment);
        style.primaryColor = Color(color.empty() ? DEFAULT_TEXT_COLOR : color).ass();
        return style.toAssLine();
    };

    // Lyrics text style
    const double lyricsSize = d_data.layout.fontSize * d_lyricsSizeScale;
    ss << textStyle(StyleName::LyricText, d_data.layout.fontName, lyricsSize, Alignment::TopLeft, d_data.layout.textColor);

    // Header title & artist styles use the header font
    const double titleSize = d_data.header.titleSize * d_headerSizeScale;
    const double artistSize = d_data.header.artistSize * d_headerSizeScale;
    ss << textStyle(StyleName::HeaderTitle, d_data.header.fontName, titleSize, Alignment::BottomCenter, d_data.header.textColor);
    ss << textStyle(StyleName::HeaderArtist, d_data.header.fontName, artistSize, Alignment::TopCenter, d_data.header.textColor);
    ss << Style(StyleName::HeaderBackground, d_data.header.fontName, artistSize,
    Alignment::TopLeft,
    Color(d_data.header.background.empty() ? DEFAULT_HEADER_BACKGROUND : d_data.header.background).ass(),
    BorderStyle::OpaqueBox).toAssLine();

    // Highlight styles
    for (int idx = 0; idx < d_data.colorSwatch.size(); idx++) {
        ss << Style(getGroupNameFromValue(idx), d_data.layout.fontName, lyricsSize,
                    Alignment::TopLeft, d_data.colorSwatch.at(idx).ass(), BorderStyle::OpaqueBox).toAssLine();
    }
    ss << "\n";
}

void Ass::buildEventInfo(std::ostringstream& ss) {
    ss << "[Events]\n"
       << "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
}

void Ass::buildHeaderLabel(std::ostringstream& ss) {
    // As the preview lays them out: the text's advance width, and each line as
    // tall as libass makes it, which is its (scaled) font size. The title's line
    // ends on the border and the artist's begins there.
    const int titleWidth   = getStringWidth(d_data.header.title, StyleName::HeaderTitle);
    const int artistWidth  = getStringWidth(d_data.header.artist, StyleName::HeaderArtist);
    const int titleHeight  = static_cast<int>(std::lround(d_data.header.titleSize * d_headerSizeScale));
    const int artistHeight = static_cast<int>(std::lround(d_data.header.artistSize * d_headerSizeScale));
    
    const int audioLengthMs = d_data.audio.length * 1000;
    const int centerOfVideoX = d_data.video.width / 2;
    const int bottomOfMediaY = d_mediaBottom;
    const int padding = 200;  // Either side of the text together, when the width isn't chosen
    const int textWidth = std::max(titleWidth, artistWidth);
    // A chosen width is kept to the text's, so the box never cuts it off
    const int headerWidth = d_data.header.width > 0 ? std::max(d_data.header.width, textWidth) : textWidth + padding;
    const int headerTopY = bottomOfMediaY - titleHeight;
    const int headerLeftX = centerOfVideoX - headerWidth / 2;
    const int headerHeight = titleHeight + artistHeight;

    ss << Dialogue(StyleName::HeaderTitle, Layer::HeaderText, VIDEO_START_TIME, audioLengthMs, d_data.header.title, centerOfVideoX, bottomOfMediaY).toAssLine();
    ss << Dialogue(StyleName::HeaderArtist, Layer::HeaderText, VIDEO_START_TIME, audioLengthMs, d_data.header.artist, centerOfVideoX, bottomOfMediaY).toAssLine();
    ss << Dialogue(StyleName::HeaderBackground, Layer::HeaderBackground, VIDEO_START_TIME, audioLengthMs, headerLeftX, headerTopY, headerWidth, headerHeight).toAssLine();
}

// When the lyrics have more lines than fit, they scroll at one speed while
// they're sung, fitted to when the lines start so the line being sung stays
// about a third of the way down: the first lines start further down, and the
// last ones carry on up. After the last word they slow to a stop and stay
// there to be read; then, at the very end and if the project wants, they
// rubberband back to where they started, so the video loops seamlessly.
void Ass::planScroll() {
    d_scroll = {{0, 0.0}};
    const int total = static_cast<int>(d_lineInfo_p->lines.size());
    const double bottom = d_data.video.height - LYRICS_BOTTOM_MARGIN;
    d_visibleLines = std::max(1, static_cast<int>(std::floor((bottom - d_topMargin) / d_lineHeight)));
    d_linesOverflow = total > d_visibleLines;
    if (!d_linesOverflow) {
        return;
    }

    // The straight line nearest each line's start (lines not timed yet, which
    // start at 0, left out), as lines per millisecond
    std::vector<std::pair<double, double>> starts;  // ms, line
    for (int line = 0; line < total; ++line) {
        if (d_lineInfo_p->lineStartMs.at(line) > 0) {
            starts.emplace_back(d_lineInfo_p->lineStartMs.at(line), line);
        }
    }
    if (starts.size() < 2) {
        return;  // Untimed lyrics open on the first lines and don't scroll
    }
    double meanMs = 0, meanLine = 0;
    for (const auto& [ms, line] : starts) {
        meanMs += ms / starts.size();
        meanLine += line / starts.size();
    }
    double spread = 0, together = 0;
    for (const auto& [ms, line] : starts) {
        spread += (ms - meanMs) * (ms - meanMs);
        together += (ms - meanMs) * (line - meanLine);
    }
    if (spread <= 0 || together <= 0) {
        return;
    }
    const double linesPerMs = together / spread;
    const int focusRow = d_visibleLines / 3;
    const auto offsetAt = [&](double ms) { return meanLine + (ms - meanMs) * linesPerMs - focusRow; };

    const int64_t songEnd = static_cast<int64_t>(d_data.audio.length * 1000);
    int64_t lastWordEnd = 0;
    for (const Token& token : d_data.tokens) {
        lastWordEnd = std::max<int64_t>(lastWordEnd, token.endMs);
    }
    const int64_t lyricsEnd = roundToCs(lastWordEnd);
    // Where they'd be without the return: gliding on after the last word, slowing to a stop
    const auto settledAt = [&](double ms) {
        if (ms <= lyricsEnd) {
            return offsetAt(ms);
        }
        const double progress = std::min(1.0, (ms - lyricsEnd) / STOP_MS);
        return offsetAt(lyricsEnd) + linesPerMs * STOP_MS * (progress - progress * progress / 2);
    };
    const double opening = offsetAt(0);
    d_scroll = {{0, opening}};
    if (lyricsEnd <= 0) {
        return;
    }

    // The return ends with the song, shortened if need be to leave BREATHING_MS
    // after the last word; with too little time for it, there's none
    const int64_t returnStart = roundToCs(
        songEnd - std::clamp<int64_t>(songEnd - lyricsEnd - BREATHING_MS, MIN_RETURN_MS, RETURN_MS));
    const int64_t returnMs = songEnd - returnStart;
    const bool returns = d_data.layout.rubberband && songEnd > 0 && returnStart >= lyricsEnd && returnMs > 0;

    d_scroll.push_back({lyricsEnd, offsetAt(lyricsEnd)});
    for (int step = 1; step <= STOP_STEPS; ++step) {
        const int64_t at = roundToCs(lyricsEnd + static_cast<double>(STOP_MS) * step / STOP_STEPS);
        if (returns && at >= returnStart) {
            break;
        }
        d_scroll.push_back({at, settledAt(at)});
    }
    if (!returns) {
        return;
    }
    const double closing = settledAt(returnStart);
    if (returnStart > d_scroll.back().startMs) {
        d_scroll.push_back({returnStart, closing});
    }
    for (int step = 1; step <= RETURN_STEPS; ++step) {
        const double progress = static_cast<double>(step) / RETURN_STEPS;
        const int64_t at = step == RETURN_STEPS ? songEnd : roundToCs(returnStart + returnMs * progress);
        const double left = step == RETURN_STEPS ? 0 : rubberbandLeft(progress);
        d_scroll.push_back({at, opening + (closing - opening) * left});
    }
}

void Ass::addLyricEvents(std::ostringstream& ss, const std::string& styleName, int layer, int64_t start,
                         int64_t end, const std::string& text, int x, std::size_t line) {
    const auto yAt = [&](double offset) {
        return std::round((d_topMargin + (static_cast<double>(line) - offset) * d_lineHeight) * 100) / 100;
    };
    if (!d_linesOverflow) {
        ss << Dialogue(styleName, layer, start, end, text, x, std::lround(yAt(0))).toAssLine();
        return;
    }

    const int64_t songEnd = static_cast<int64_t>(d_data.audio.length * 1000);
    // One event for each stretch between steps that the line is on screen for,
    // gliding steadily across it
    for (std::size_t i = 0; i < d_scroll.size(); ++i) {
        const ScrollStep& step = d_scroll[i];
        const bool last = i + 1 == d_scroll.size();
        const int64_t stepEnd = last ? std::max(songEnd, step.startMs) : d_scroll[i + 1].startMs;
        const int64_t from = std::max(start, step.startMs);
        const int64_t to = std::min(end, stepEnd);
        if (from >= to) {
            continue;
        }
        const auto offsetAt = [&](double ms) {
            return last ? step.offset
                        : step.offset + (d_scroll[i + 1].offset - step.offset) * (ms - step.startMs) /
                                            static_cast<double>(stepEnd - step.startMs);
        };

        // Rows down from the top; the line is in view between -1 and the bottom
        const double fromRow = static_cast<double>(line) - offsetAt(from);
        const double toRow = static_cast<double>(line) - offsetAt(to);
        double shownFrom = 0, shownTo = 1;  // Fractions of from-to
        if (fromRow == toRow) {
            if (fromRow <= -1 || fromRow >= d_visibleLines) {
                continue;
            }
        } else {
            const double aboveAt = (-1 - fromRow) / (toRow - fromRow);
            const double belowAt = (d_visibleLines - fromRow) / (toRow - fromRow);
            shownFrom = std::max(0.0, std::min(aboveAt, belowAt));
            shownTo = std::min(1.0, std::max(aboveAt, belowAt));
            if (shownFrom >= shownTo) {
                continue;
            }
        }
        const int64_t eventStart = floorToCs(from + (to - from) * shownFrom);
        const int64_t eventEnd = ceilToCs(from + (to - from) * shownTo);
        if (eventStart >= eventEnd) {
            continue;
        }

        Dialogue dialogue(styleName, layer, eventStart, eventEnd, text, x, yAt(offsetAt(eventStart)));
        const double endY = yAt(offsetAt(eventEnd));
        if (endY != dialogue.posY) {
            dialogue.moves = true;
            dialogue.moveToX = x;
            dialogue.moveToY = endY;
            dialogue.moveStart = 0;
            dialogue.moveEnd = static_cast<int>(eventEnd - eventStart);
        }
        dialogue.clipped = true;
        dialogue.clipX1 = 0;
        dialogue.clipY1 = static_cast<int>(std::lround(d_topMargin));
        dialogue.clipX2 = d_data.video.width;
        dialogue.clipY2 = static_cast<int>(std::lround(d_topMargin + d_visibleLines * d_lineHeight));
        ss << dialogue.toAssLine();
    }
}

void Ass::buildEvents(std::ostringstream& ss) {
    const int audioLengthMs = d_data.audio.length * 1000;

    // Build base text as separate dialogues per line with explicit positioning
    for (std::size_t idx = 0; idx < d_lineInfo_p->lines.size(); ++idx) {
        const std::string& lineText = d_lineInfo_p->lines.at(idx);
        addLyricEvents(ss, StyleName::LyricText, Layer::LyricText, VIDEO_START_TIME, audioLengthMs, lineText,
                       static_cast<int>(lineLeftX(lineText)), idx);
    }
}

void Ass::buildHighlights(std::ostringstream& ss) {
    const int audioLengthMs = d_data.audio.length * 1000;

    // A highlighted stretch of a line: bytes from..to of its text, in a rhyme group from startMs
    struct Stretch {
        int rhymeIndex;
        std::size_t from;
        std::size_t to;
        int startMs;
    };
    const auto draw = [&](const Stretch& stretch, std::size_t line) {
        const std::string& lineText = d_lineInfo_p->lines.at(line);
        const int colorIndex = stretch.rhymeIndex % static_cast<int>(d_data.colorSwatch.size());
        const double x = lineLeftX(lineText) + getStringWidth(lineText.substr(0, stretch.from));
        addLyricEvents(ss, getGroupNameFromValue(colorIndex), Layer::LyricHighlight, stretch.startMs, audioLengthMs,
                       lineText.substr(stretch.from, stretch.to - stretch.from), static_cast<int>(x), line);
    };

    // The last word with letters before this one, for joining rhymes: its line,
    // where its letters end on it, and its last highlight
    struct Previous {
        std::size_t line;
        std::size_t lettersTo;
        std::optional<Stretch> last;
    };
    std::optional<Previous> previous;

    for (size_t idx = 0; idx < d_data.tokens.size(); ++idx) {
        const Token& token = d_data.tokens.at(idx);
        // Its position among the lines, which can differ from its line number
        const std::size_t line = d_lineInfo_p->tokenLines.at(idx);
        const size_t tokenCharPos = d_lineInfo_p->tokenCharPositions.at(idx);

        // Only its letters and digits are highlighted, not punctuation at its ends
        const TextSpan letters = wordLetters(token.text);
        if (letters.from >= letters.to) {
            continue;  // Nothing to highlight, and rhymes join across it
        }

        // Its highlights, in order: a piece of the word, from byte `pieceFrom`
        // for `pieceLength` bytes, highlighted from `startMs`
        std::vector<Stretch> stretches;
        const auto highlight = [&](int rhymeIndex, std::size_t pieceFrom, std::size_t pieceLength, int startMs) {
            const std::size_t from = std::max(pieceFrom, letters.from);
            const std::size_t to = std::min(pieceFrom + pieceLength, letters.to);
            if (from < to) {
                stretches.push_back({rhymeIndex, tokenCharPos + from, tokenCharPos + to, startMs});
            }
        };

        if (token.parts.empty()) {
            if (token.rhymeIndex.has_value()) {
                highlight(token.rhymeIndex.value(), 0, token.text.size(), token.startMs);
            }
        } else {
            // Each part in a group comes on when it's sung, no later than the word's end
            for (const RhymePart& part : token.parts) {
                if (!part.rhymeIndex.has_value()) {
                    continue;
                }
                const std::size_t from = utf8Offset(token.text, static_cast<std::size_t>(part.from));
                const std::size_t to = utf8Offset(token.text, static_cast<std::size_t>(part.to));
                const int startMs =
                    token.startMs + std::clamp(part.offsetMs, 0, std::max(0, token.endMs - token.startMs));
                highlight(part.rhymeIndex.value(), from, to - from, startMs);
            }
        }
        for (const Stretch& stretch : stretches) {
            draw(stretch, line);
        }

        // Joined to the word before on its line, when asked and the highlight
        // it ends with and the one this starts with are in the same group: one
        // highlight over both and what's between them, once both are on. It's
        // drawn from letters to letters, so it never starts or ends with a space.
        if (token.joinBefore && previous && previous->line == line && previous->last && !stretches.empty()) {
            const Stretch& before = *previous->last;
            const Stretch& first = stretches.front();
            if (before.to == previous->lettersTo && first.from == tokenCharPos + letters.from &&
                before.rhymeIndex == first.rhymeIndex) {
                draw({first.rhymeIndex, before.from, first.to, std::max(before.startMs, first.startMs)}, line);
            }
        }
        previous = Previous{line, tokenCharPos + letters.to,
                            stretches.empty() ? std::nullopt : std::optional<Stretch>(stretches.back())};
    }
}

Ass::Style::Style(const std::string styleName, const std::string fontName, const double fontSize, const Alignment alignment)
    : name(styleName)
    , fontName(fontName)
    , fontSize(fontSize)
    , alignment(alignment)
{}

Ass::Style::Style(const std::string styleName, const std::string fontName, const double fontSize, const Alignment alignment,
                  const std::string& primaryColor, const BorderStyle borderStyle) 
    : name(styleName)
    , fontName(fontName)
    , fontSize(fontSize)
    , alignment(alignment)
    , primaryColor(primaryColor)
    , outlineColor(primaryColor)
    , borderStyle(borderStyle)
    , outlineWidth(1)
{}

std::string Ass::Style::toAssLine() const {
    std::ostringstream oss;
    oss << "Style: " << name << ',' << fontName << ',' << fontSize << ','
        << primaryColor << ',' << secondaryColor << ',' << outlineColor << ',' << backColor << ','
        << (isBold ? -1 : 0) << ',' << (isItalic ? -1 : 0) << ',' // ASS: -1 = true, 0 = false
        << (isUnderline ? -1 : 0) << ',' << (isStrikeOut ? -1 : 0) << ','
        << scaleX << ',' << scaleY << ','
        << spacing << ',' << angle << ','
        << static_cast<int>(borderStyle) << ','
        << outlineWidth << ',' << shadowDepth  << ','
        << static_cast<int>(alignment) << ','
        << marginL << ',' << marginR << ',' << marginV << ','
        << encoding << '\n';
    return oss.str();
}

Ass::Dialogue::Dialogue(const std::string& styleName, const int layer, const int64_t startTime, const int64_t endTime,
    const std::string text, const int posX, const double posY)
    : styleName(styleName)
    , layer(layer)
    , startTime(startTime)
    , endTime(endTime)
    , text(text)
    , posX(posX)
    , posY(posY)
{}

Ass::Dialogue::Dialogue(const std::string& styleName, const int layer, const int64_t startTime, const int64_t endTime,
    const int posX, const int posY, const int width, const int height)
    : styleName(styleName)
    , layer(layer)
    , startTime(startTime)
    , endTime(endTime)
    , posX(posX)
    , posY(posY)
    , rectangleWidth(width)
    , rectangleHeight(height)
{}

std::string Ass::Dialogue::toAssLine() const {
    std::ostringstream oss;
    oss << "Dialogue: " << layer << ','
        << formatTime(startTime) << ',' << formatTime(endTime) << ','
        << styleName << ',' << name << ','
        << marginL << ',' << marginR << ',' << marginV << ','
        << effect << ',';

    // Overrides tag
    oss << "{";
    if (moves) {
        oss << "\\move(" << posX << ',' << posY << ',' << moveToX << ',' << moveToY << ','
            << moveStart << ',' << moveEnd << ")";
    } else {
        oss << "\\pos(" << posX << ',' << posY << ")";
    }
    if (clipped) {
        oss << "\\clip(" << clipX1 << ',' << clipY1 << ',' << clipX2 << ',' << clipY2 << ")";
    }
    if (rectangleWidth && rectangleHeight) {
        oss << "\\an7\\bord0\\shad0\\p1}m "
            << "0 0 l "
            << rectangleWidth << " 0 "
            << rectangleWidth << ' ' << rectangleHeight << " "
            << "0 " << rectangleHeight
            << "{\\p0}" << "\n";
    }
    else {
        oss << "\\q" << textWrap 
            << "}" << text << "\n";
    }

    return oss.str();
}

Ass::LineInfo::LineInfo(const std::vector<Token>& tokens) {
    minLineIdx = -1;
    maxLineIdx = -1;

    std::string tokenLineStr;
    int lastLineIdx = -1;
    bool started = false;

    for (const Token& token : tokens) {
        if (minLineIdx == -1 || token.lineIndex < minLineIdx) {
            minLineIdx = token.lineIndex;
        }
        if (maxLineIdx == -1 || token.lineIndex > maxLineIdx) {
            maxLineIdx = token.lineIndex;
        }

        size_t charPos;
        if (!started || token.lineIndex != lastLineIdx) {
            if (started) {
                lines.push_back(std::move(tokenLineStr));
            }
            started = true;
            tokenLineStr = token.text;
            lastLineIdx = token.lineIndex;
            lineStartMs.push_back(token.startMs);
            charPos = 0;
        } else {
            // Put commas next to end of text for grammar
            if (token.text != ",") {
                charPos = tokenLineStr.size() + 1;  // +1 for the space
                tokenLineStr += ' ';
            } else {
                charPos = tokenLineStr.size();
            }
            tokenLineStr += token.text;
        }
        tokenCharPositions.push_back(charPos);
        tokenLines.push_back(lineStartMs.size() - 1);
    }

    if (started) {
        lines.push_back(std::move(tokenLineStr));
    }
}
