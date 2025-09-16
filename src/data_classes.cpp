#include "data_classes.hpp"
#include "exceptions.hpp"
#include <regex>

namespace edge_tts {

TTSConfig::TTSConfig(const std::string& voice,
                     const std::string& rate,
                     const std::string& volume, 
                     const std::string& pitch,
                     BoundaryType boundary)
    : voice(voice), rate(rate), volume(volume), pitch(pitch), boundary(boundary) {
    validate();
}

void TTSConfig::validate() {
    // Validate voice format and convert to Microsoft format
    std::regex voice_pattern(R"(^([a-z]{2,})-([A-Z]{2,})-(.+Neural)$)");
    std::smatch match;
    
    if (std::regex_match(voice, match, voice_pattern)) {
        std::string lang = match[1].str();
        std::string region = match[2].str();
        std::string name = match[3].str();
        
        // Handle compound regions
        size_t dash_pos = name.find('-');
        if (dash_pos != std::string::npos) {
            region = region + "-" + name.substr(0, dash_pos);
            name = name.substr(dash_pos + 1);
        }
        
        voice = "Microsoft Server Speech Text to Speech Voice (" + lang + "-" + region + ", " + name + ")";
    }
    
    // Validate final voice format
    std::regex final_voice_pattern(R"(^Microsoft Server Speech Text to Speech Voice \(.+,.+\)$)");
    if (!std::regex_match(voice, final_voice_pattern)) {
        throw EdgeTTSException("Invalid voice format: " + voice);
    }
    
    // Validate other parameters
    validate_string_param("rate", rate, R"(^[+-]\d+%$)");
    validate_string_param("volume", volume, R"(^[+-]\d+%$)");
    validate_string_param("pitch", pitch, R"(^[+-]\d+Hz$)");
}

void TTSConfig::validate_string_param(const std::string& param_name, 
                                     const std::string& param_value, 
                                     const std::string& pattern) {
    std::regex param_regex(pattern);
    if (!std::regex_match(param_value, param_regex)) {
        throw EdgeTTSException("Invalid " + param_name + ": " + param_value);
    }
}

} // namespace edge_tts