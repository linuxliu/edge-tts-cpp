#pragma once

#include "data_classes.hpp"
#include <vector>
#include <string>
#include <unordered_map>

namespace edge_tts {

class VoicesManager {
public:
    VoicesManager() = default;
    
    // Fetch voices from Microsoft service
    void fetch_voices();
    
    // Get all available voices
    const std::vector<Voice>& get_voices() const { return voices_; }
    
    // Find voices by criteria
    std::vector<Voice> find_voices(const std::unordered_map<std::string, std::string>& criteria) const;
    
    // Print voices in table format
    void print_voices() const;

private:
    std::vector<Voice> voices_;
    bool voices_fetched_ = false;
    
    std::vector<Voice> fetch_voices_from_service();
};

// Standalone function to list voices
std::vector<Voice> list_voices();

} // namespace edge_tts