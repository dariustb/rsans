#ifndef INCLUDED_RSANS_DATA
#define INCLUDED_RSANS_DATA

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

// A piece of a word, for rhymes inside words: "stition" in "Superstition".
// A word's parts cover it from start to end, in order, and with any of them
// in a rhyme group they're highlighted in place of the whole word.
struct RhymePart {
    // Its letters: from (counted from 0) up to but not including to, in
    // characters rather than bytes, so accented letters count once
    int from = 0;
    int to = 0;
    std::optional<int> rhymeIndex;
    // When it's sung: this long after the word starts, up to the word's end
    int offsetMs = 0;
};

// How many characters a UTF-8 string has
std::size_t utf8Length(const std::string& text);
// Where a string's character number `chars` starts, in bytes. Past the end
// gives the string's size.
std::size_t utf8Offset(const std::string& text, std::size_t chars);

// Where a word's letters and digits are, in bytes: from its first one up to
// (not including) the end of its last one, leaving out quotes, commas and
// other punctuation at its start and end. Punctuation between them ("don't")
// is inside. from == to for a word with none, like a comma. Only this span of
// a word is highlighted; the GUI's shownPiecesOf follows the same rule.
struct TextSpan {
    std::size_t from = 0;
    std::size_t to = 0;
};
TextSpan wordLetters(const std::string& text);

struct Token {
    int id;
    std::string text;
    int startMs;
    int endMs;
    int lineIndex;
    std::optional<int> rhymeIndex;
    // Its start was set by hand, so syncing other words never moves it
    bool anchored = false;
    // Its end was set by hand, so it can stop short of the next word's start
    bool endSet = false;
    // Its highlight is joined to the word before's, over the space and any
    // punctuation between them, when they're on one line, that word ends
    // highlighted in the group this one starts in, and no word with letters is
    // between them. Has no effect otherwise.
    bool joinBefore = false;
    // Its pieces, for rhymes inside it. Empty for a word highlighted whole.
    std::vector<RhymePart> parts;

    Token() = delete;
    Token(
        int id,
        const std::string& text,
        int startMs,
        int endMs,
        int lineIndex,
        const std::optional<int>& rhymeIndex
    );
};

class Color {
  private:
    std::string d_hex;
    std::string d_ass;

    std::string toAss(const std::string& hexValue);
  public:
    std::string hex() const;
    std::string ass() const;

    Color() = delete;
    Color(const std::string& hexValue);
};

struct ValidationError {
    std::string field;    // Dotted path matching the JSON keys, e.g. "audio.path"
    std::string message;
};

// The clay header box of projects that don't choose a color
inline const std::string DEFAULT_HEADER_BACKGROUND = "#D98B71";
// The title, artist and lyrics of projects that don't choose a color
inline const std::string DEFAULT_TEXT_COLOR = "#000000";
// A video.background that isn't a color: the app's own dark mesh of pink and
// blue glows under a fine grain
inline const std::string MESH_BACKGROUND = "mesh";

struct ProjectData {
    struct HeaderData {
        std::string fontName;
        std::string fontPath;
        std::string title;
        int titleSize = 0;
        std::string artist;
        int artistSize = 0;
        std::string media;
        // Where the cover ends and the lyrics begin, in video pixels from the
        // top. 0 means the cover's own height when it fills the width.
        int mediaHeight = 0;
        // How far the cover is moved up within that height, in video pixels,
        // when it's taller. Limited to its bottom meeting the border.
        int mediaOffset = 0;
        // The header box's color, #RRGGBB. Empty for the default, DEFAULT_HEADER_BACKGROUND.
        std::string background;
        // The title's and artist's color, #RRGGBB. Empty for the default, DEFAULT_TEXT_COLOR.
        std::string textColor;
        // The header box's width in video pixels, centered. 0 fits it to the
        // title and artist with padding. Never narrower than the text.
        int width = 0;
    } header;

    struct AudioData {
        std::string path;
        double length = 0.0;
    } audio;

    struct VideoConfig {
        int width = 0;
        int height = 0;
        // An FFmpeg color, or MESH_BACKGROUND
        std::string background;
    } video;
    
    struct LayoutConfig {
        std::string fontName;
        std::string fontPath;
        int fontSize = 0;
        int lineHeight = 0;
        // "left" or "center". Empty for left, as projects that don't choose are.
        std::string align;
        // The lyrics' color, #RRGGBB. Empty for the default, DEFAULT_TEXT_COLOR.
        std::string textColor;
        // When the lyrics scroll, they rubberband back to the start at the end
        // of the video, so it loops seamlessly; otherwise they stay where the
        // last words leave them. On for projects that don't choose.
        bool rubberband = true;
    } layout;

    struct ModelPaths {
        // Any Whisper model file (tiny to large); "base" is only the field's name
        std::string base;
    } model;

    std::string cmudict;

    std::vector<Token> tokens;

    std::vector<Color> colorSwatch;

    ProjectData() = default;  // Blank project: not valid until mandatory values are filled in.
    // Parses a project file. Every field is required except cmudict. Throws
    // std::runtime_error naming the problem and where it is if the text isn't
    // JSON, a field is missing, or a field is the wrong type. Values that are
    // only unusable (a missing file, a bad color) are left for validate().
    ProjectData(const std::string& jsonContent);

    // Copyable and movable; every member copies or moves on its own
    ProjectData(const ProjectData& other) = default;
    ProjectData(ProjectData&& other) noexcept = default;
    ProjectData& operator=(const ProjectData& other) = default;
    ProjectData& operator=(ProjectData&& other) noexcept = default;
    ~ProjectData() = default;

    std::string toJson() const;

    // Checks that mandatory values are present and that every value present is
    // usable. Returns one error per problem, or an empty vector if valid.
    std::vector<ValidationError> validate() const;
    bool isValid() const;

    // Per-step checks: only what each step reads, so a project can be ready
    // for one step but not another (e.g. analyze before any fonts are chosen).
    // Each returns one error per problem, or an empty vector if ready.
    std::vector<ValidationError> validateForAnalyze() const;  // audio.path, model.path
    std::vector<ValidationError> validateForRhyme() const;    // cmudict, tokens
    std::vector<ValidationError> validateForExport() const;   // all visual settings, audio, tokens
    std::vector<ValidationError> validateForFull() const;     // all of the above, except tokens
};

// Returns the length of the audio file in seconds, or -1.0 if libsndfile
// cannot open it.
double getAudioDuration(const std::string& audioPath);

#endif
