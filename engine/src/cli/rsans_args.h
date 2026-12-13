#ifndef INCLUDED_RSANS_ARGS
#define INCLUDED_RSANS_ARGS

#include <string>

enum class CommandType {
    None,
    Analyze,
    Rhyme,
    Export,
    Full,
    Validate,
    Help   // No subcommand: print helpText
};

struct Args {
    CommandType command = CommandType::None;
    std::string ffmpegPath = "ffmpeg";
    bool json = false;         // --json: report on stdout as events, for other programs

    struct AnalyzeOpts { std::string input; std::string output; } analyze;
    struct RhymeOpts   { std::string input; std::string output; } rhyme;
    struct ExportOpts  { std::string input; std::string output; } exportOpt;
    struct FullOpts    { std::string input; std::string output; } full;
    struct ValidateOpts { std::string input; } validate;

    std::string helpText;  // Set when command is Help
};

// Parses the command line. With no subcommand, the result is Help.
Args parseArgs(int argc, char** argv);

#endif
