#pragma once

#include "data_classes.hpp"
#include <vector>
#include <string>
#include <chrono>
#include <optional>
#include <tuple>
namespace edge_tts {

struct Subtitle {
    int index;
    std::chrono::microseconds start;
    std::chrono::microseconds end;
    std::string content;
    
    Subtitle(int idx, std::chrono::microseconds start_time, 
             std::chrono::microseconds end_time, const std::string& text)
        : index(idx), start(start_time), end(end_time), content(text) {}
    
    // Convert to SRT format
    std::string to_srt() const;
    
    // Comparison operators for sorting
    bool operator<(const Subtitle& other) const {
        return std::tie(start, end, index) < std::tie(other.start, other.end, other.index);
    }
};

class SubMaker {
public:
    SubMaker() = default;
    
    // Feed a WordBoundary or SentenceBoundary message
    void feed(const MetadataChunk& chunk);
    
    // Get SRT formatted subtitles
    std::string get_srt() const;
    
    // Clear all subtitles
    void clear();
    
    // Get number of subtitles
    size_t size() const { return subtitles_.size(); }

private:
    std::vector<Subtitle> subtitles_;
    std::optional<std::string> expected_type_;
    
    // Helper functions
    std::string make_legal_content(const std::string& content) const;
    std::string timedelta_to_srt_timestamp(std::chrono::microseconds duration) const;
    bool should_skip_subtitle(const Subtitle& subtitle) const;
    std::vector<Subtitle> sort_and_reindex(std::vector<Subtitle> subs, int start_index = 1) const;
};

} // namespace edge_tts