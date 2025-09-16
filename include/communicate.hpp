#pragma once

#include "data_classes.hpp"
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <boost/beast/ssl.hpp>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace edge_tts {

class Communicate {
public:
    using ChunkCallback = std::function<void(const TTSChunk&)>;

    Communicate(const std::string& text,
                const std::string& voice = "en-US-EmmaMultilingualNeural",
                const std::string& rate = "+0%",
                const std::string& volume = "+0%",
                const std::string& pitch = "+0Hz",
                BoundaryType boundary = BoundaryType::SentenceBoundary);

    // Async streaming interface
    void stream_async(ChunkCallback callback);
    
    // Sync interface
    std::vector<TTSChunk> stream_sync();
    
    // Save to file
    void save_to_file(const std::string& audio_filename, 
                     const std::string& subtitle_filename = "");

private:
    TTSConfig config_;
    std::vector<std::string> text_chunks_;
    
    struct CommunicateState {
        std::string partial_text;
        uint64_t offset_compensation = 0;
        uint64_t last_duration_offset = 0;
        bool stream_was_called = false;
    } state_;

    // Helper methods
    std::vector<std::string> split_text_by_byte_length(const std::string& text, size_t max_length);
    std::string remove_incompatible_characters(const std::string& text);
    std::string create_ssml(const std::string& text);
    std::string generate_connect_id();
    std::string get_current_timestamp();
    
    // WebSocket communication
    void perform_websocket_communication(ChunkCallback callback);
    MetadataChunk parse_metadata(const std::string& data);
};

} // namespace edge_tts