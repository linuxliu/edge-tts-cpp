#pragma once

#include <string>
#include <variant>
#include <vector>

namespace edge_tts {

enum class BoundaryType {
    WordBoundary,
    SentenceBoundary
};

struct TTSConfig {
    std::string voice;
    std::string rate;
    std::string volume;
    std::string pitch;
    BoundaryType boundary;

    TTSConfig(const std::string& voice = "en-US-EmmaMultilingualNeural",
              const std::string& rate = "+0%",
              const std::string& volume = "+0%", 
              const std::string& pitch = "+0Hz",
              BoundaryType boundary = BoundaryType::SentenceBoundary);

    void validate();
private:
    void validate_string_param(const std::string& param_name, 
                              const std::string& param_value, 
                              const std::string& pattern);
};

struct AudioChunk {
    std::vector<uint8_t> data;
};

struct MetadataChunk {
    std::string type;
    uint64_t offset;
    uint64_t duration;
    std::string text;
};

using TTSChunk = std::variant<AudioChunk, MetadataChunk>;

struct Voice {
    std::string name;
    std::string short_name;
    std::string gender;
    std::string locale;
    std::vector<std::string> content_categories;
    std::vector<std::string> voice_personalities;
};

} // namespace edge_tts