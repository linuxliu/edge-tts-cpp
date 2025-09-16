#include "submaker.hpp"
#include "exceptions.hpp"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <regex>

namespace edge_tts {

// Helper function to format SRT timestamp
std::string format_srt_timestamp(std::chrono::milliseconds duration) {
    auto total_seconds = std::chrono::duration_cast<std::chrono::seconds>(duration);
    
    int hours = static_cast<int>(total_seconds.count() / 3600);
    int minutes = static_cast<int>((total_seconds.count() % 3600) / 60);
    int seconds = static_cast<int>(total_seconds.count() % 60);
    int milliseconds = static_cast<int>(duration.count() % 1000);
    
    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << hours << ":"
        << std::setfill('0') << std::setw(2) << minutes << ":"
        << std::setfill('0') << std::setw(2) << seconds << ","
        << std::setfill('0') << std::setw(3) << milliseconds;
    
    return oss.str();
}

std::string Subtitle::to_srt() const {
    std::ostringstream oss;
    
    // Index
    oss << index << "\n";
    
    // Time range
    auto start_ms = std::chrono::duration_cast<std::chrono::milliseconds>(start);
    auto end_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end);
    
    oss << format_srt_timestamp(start_ms) << " --> " << format_srt_timestamp(end_ms) << "\n";
    
    // Content
    oss << content << "\n\n";
    
    return oss.str();
}

void SubMaker::feed(const MetadataChunk& chunk) {
    if (chunk.type != "WordBoundary" && chunk.type != "SentenceBoundary") {
        throw EdgeTTSException("Invalid message type, expected 'WordBoundary' or 'SentenceBoundary'");
    }
    
    // Check type consistency
    if (!expected_type_.has_value()) {
        expected_type_ = chunk.type;
    } else if (expected_type_.value() != chunk.type) {
        throw EdgeTTSException("Expected message type '" + expected_type_.value() + 
                              "', but got '" + chunk.type + "'");
    }
    
    // Convert offset and duration from 100ns units to microseconds
    auto start_time = std::chrono::microseconds(chunk.offset / 10);
    auto end_time = std::chrono::microseconds((chunk.offset + chunk.duration) / 10);
    
    subtitles_.emplace_back(
        static_cast<int>(subtitles_.size() + 1),
        start_time,
        end_time,
        chunk.text
    );
}

std::string SubMaker::get_srt() const {
    if (subtitles_.empty()) {
        return "";
    }
    
    // Sort and reindex subtitles
    auto sorted_subs = sort_and_reindex(subtitles_);
    
    std::ostringstream result;
    for (const auto& subtitle : sorted_subs) {
        result << subtitle.to_srt();
    }
    
    return result.str();
}

void SubMaker::clear() {
    subtitles_.clear();
    expected_type_.reset();
}

std::string SubMaker::make_legal_content(const std::string& content) const {
    if (content.empty()) {
        return content;
    }
    
    // Quick check for optimization
    if (content[0] != '\n' && content.find("\n\n") == std::string::npos) {
        return content;
    }
    
    // Remove multiple consecutive newlines and trim
    std::regex multi_ws_regex(R"(\n\n+)");
    std::string legal_content = std::regex_replace(content, multi_ws_regex, "\n");
    
    // Trim leading and trailing newlines
    size_t start = legal_content.find_first_not_of('\n');
    if (start == std::string::npos) {
        return "";
    }
    
    size_t end = legal_content.find_last_not_of('\n');
    return legal_content.substr(start, end - start + 1);
}

std::string SubMaker::timedelta_to_srt_timestamp(std::chrono::microseconds duration) const {
    auto total_ms = std::chrono::duration_cast<std::chrono::milliseconds>(duration);
    auto total_seconds = std::chrono::duration_cast<std::chrono::seconds>(duration);
    
    int hours = static_cast<int>(total_seconds.count() / 3600);
    int minutes = static_cast<int>((total_seconds.count() % 3600) / 60);
    int seconds = static_cast<int>(total_seconds.count() % 60);
    int milliseconds = static_cast<int>(total_ms.count() % 1000);
    
    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << hours << ":"
        << std::setfill('0') << std::setw(2) << minutes << ":"
        << std::setfill('0') << std::setw(2) << seconds << ","
        << std::setfill('0') << std::setw(3) << milliseconds;
    
    return oss.str();
}

bool SubMaker::should_skip_subtitle(const Subtitle& subtitle) const {
    // Check if content is empty or only whitespace
    std::string trimmed_content = subtitle.content;
    trimmed_content.erase(0, trimmed_content.find_first_not_of(" \t\n\r"));
    trimmed_content.erase(trimmed_content.find_last_not_of(" \t\n\r") + 1);
    
    if (trimmed_content.empty()) {
        return true;
    }
    
    // Check if start time is negative
    if (subtitle.start < std::chrono::microseconds::zero()) {
        return true;
    }
    
    // Check if start time >= end time
    if (subtitle.start >= subtitle.end) {
        return true;
    }
    
    return false;
}

std::vector<Subtitle> SubMaker::sort_and_reindex(std::vector<Subtitle> subs, int start_index) const {
    // Sort by start time
    std::sort(subs.begin(), subs.end());
    
    // Filter out subtitles that should be skipped and reindex
    std::vector<Subtitle> result;
    int current_index = start_index;
    
    for (auto& subtitle : subs) {
        if (!should_skip_subtitle(subtitle)) {
            subtitle.index = current_index++;
            result.push_back(subtitle);
        }
    }
    
    return result;
}

} // namespace edge_tts