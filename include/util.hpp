#pragma once

#include <string>
#include <vector>

namespace edge_tts {

struct CliArgs {
    std::string text;
    std::string file;
    std::string voice = "en-US-EmmaMultilingualNeural";
    bool list_voices = false;
    std::string rate = "+0%";
    std::string volume = "+0%";
    std::string pitch = "+0Hz";
    std::string write_media;
    std::string write_subtitles;
    std::string proxy;
};

// Command line interface functions
CliArgs parse_arguments(int argc, char* argv[]);
void run_tts(const CliArgs& args);
void print_help();

// Utility functions
std::string escape_xml(const std::string& text);
std::string unescape_xml(const std::string& text);
std::vector<uint8_t> read_file_binary(const std::string& filename);
void write_file_binary(const std::string& filename, const std::vector<uint8_t>& data);

} // namespace edge_tts