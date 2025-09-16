#include "util.hpp"
#include "communicate.hpp"
#include "voices.hpp"
#include "submaker.hpp"
#include "exceptions.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <regex>

namespace edge_tts {

CliArgs parse_arguments(int argc, char* argv[]) {
    CliArgs args;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "-t" || arg == "--text") {
            if (i + 1 < argc) {
                args.text = argv[++i];
            }
        } else if (arg == "-f" || arg == "--file") {
            if (i + 1 < argc) {
                args.file = argv[++i];
            }
        } else if (arg == "-v" || arg == "--voice") {
            if (i + 1 < argc) {
                args.voice = argv[++i];
            }
        } else if (arg == "-l" || arg == "--list-voices") {
            args.list_voices = true;
        } else if (arg == "--rate") {
            if (i + 1 < argc) {
                args.rate = argv[++i];
            }
        } else if (arg == "--volume") {
            if (i + 1 < argc) {
                args.volume = argv[++i];
            }
        } else if (arg == "--pitch") {
            if (i + 1 < argc) {
                args.pitch = argv[++i];
            }
        } else if (arg == "--write-media") {
            if (i + 1 < argc) {
                args.write_media = argv[++i];
            }
        } else if (arg == "--write-subtitles") {
            if (i + 1 < argc) {
                args.write_subtitles = argv[++i];
            }
        } else if (arg == "--proxy") {
            if (i + 1 < argc) {
                args.proxy = argv[++i];
            }
        } else if (arg == "-h" || arg == "--help") {
            print_help();
            exit(0);
        }
    }
    
    return args;
}

void run_tts(const CliArgs& args) {
    if (args.list_voices) {
        VoicesManager manager;
        manager.fetch_voices();
        manager.print_voices();
        return;
    }
    
    std::string text = args.text;
    
    // Read from file if specified
    if (!args.file.empty()) {
        std::ifstream file(args.file);
        if (!file.is_open()) {
            throw EdgeTTSException("Cannot open file: " + args.file);
        }
        
        std::ostringstream oss;
        oss << file.rdbuf();
        text = oss.str();
    }
    
    if (text.empty()) {
        throw EdgeTTSException("No text provided");
    }
    
    // Create communicate object
    Communicate communicate(text, args.voice, args.rate, args.volume, args.pitch);
    
    if (!args.write_media.empty()) {
        // Save to file with subtitle support
        std::vector<uint8_t> audio_data;
        SubMaker submaker;
        
        communicate.stream_async([&](const TTSChunk& chunk) {
            if (std::holds_alternative<AudioChunk>(chunk)) {
                const auto& audio = std::get<AudioChunk>(chunk);
                audio_data.insert(audio_data.end(), audio.data.begin(), audio.data.end());
            } else if (std::holds_alternative<MetadataChunk>(chunk)) {
                const auto& meta = std::get<MetadataChunk>(chunk);
                if (!args.write_subtitles.empty()) {
                    submaker.feed(meta);
                }
            }
        });
        
        // Save audio
        write_file_binary(args.write_media, audio_data);
        std::cout << "Audio saved to: " << args.write_media << std::endl;
        
        // Save subtitles if requested
        if (!args.write_subtitles.empty()) {
            std::string srt_content = submaker.get_srt();
            std::ofstream srt_file(args.write_subtitles);
            if (srt_file.is_open()) {
                srt_file << srt_content;
                srt_file.close();
                std::cout << "Subtitles saved to: " << args.write_subtitles << std::endl;
            } else {
                std::cerr << "Warning: Could not save subtitles to " << args.write_subtitles << std::endl;
            }
        }
    } else {
        // Stream to stdout (simplified)
        auto chunks = communicate.stream_sync();
        
        for (const auto& chunk : chunks) {
            if (std::holds_alternative<AudioChunk>(chunk)) {
                const auto& audio = std::get<AudioChunk>(chunk);
                std::cout.write(reinterpret_cast<const char*>(audio.data.data()), audio.data.size());
            }
        }
    }
}

void print_help() {
    std::cout << "edge-tts-cpp - Text-to-speech using Microsoft Edge's online TTS service\n\n";
    std::cout << "Usage: edge-tts [OPTIONS]\n\n";
    std::cout << "Options:\n";
    std::cout << "  -t, --text TEXT          Text to convert to speech\n";
    std::cout << "  -f, --file FILE          Read text from file\n";
    std::cout << "  -v, --voice VOICE        Voice to use (default: en-US-EmmaMultilingualNeural)\n";
    std::cout << "  -l, --list-voices        List available voices\n";
    std::cout << "  --rate RATE              Speech rate (default: +0%)\n";
    std::cout << "  --volume VOLUME          Speech volume (default: +0%)\n";
    std::cout << "  --pitch PITCH            Speech pitch (default: +0Hz)\n";
    std::cout << "  --write-media FILE       Save audio to file\n";
    std::cout << "  --write-subtitles FILE   Save subtitles to file\n";
    std::cout << "  --proxy PROXY            Use proxy for requests\n";
    std::cout << "  -h, --help               Show this help message\n";
}

std::string escape_xml(const std::string& text) {
    std::string result = text;
    
    // Replace XML special characters
    std::regex amp_regex("&");
    result = std::regex_replace(result, amp_regex, "&amp;");
    
    std::regex lt_regex("<");
    result = std::regex_replace(result, lt_regex, "&lt;");
    
    std::regex gt_regex(">");
    result = std::regex_replace(result, gt_regex, "&gt;");
    
    std::regex quot_regex("\"");
    result = std::regex_replace(result, quot_regex, "&quot;");
    
    std::regex apos_regex("'");
    result = std::regex_replace(result, apos_regex, "&apos;");
    
    return result;
}

std::string unescape_xml(const std::string& text) {
    std::string result = text;
    
    // Replace XML entities back to characters
    std::regex amp_regex("&amp;");
    result = std::regex_replace(result, amp_regex, "&");
    
    std::regex lt_regex("&lt;");
    result = std::regex_replace(result, lt_regex, "<");
    
    std::regex gt_regex("&gt;");
    result = std::regex_replace(result, gt_regex, ">");
    
    std::regex quot_regex("&quot;");
    result = std::regex_replace(result, quot_regex, "\"");
    
    std::regex apos_regex("&apos;");
    result = std::regex_replace(result, apos_regex, "'");
    
    return result;
}

std::vector<uint8_t> read_file_binary(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throw EdgeTTSException("Cannot open file for reading: " + filename);
    }
    
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(file), 
                               std::istreambuf_iterator<char>());
}

void write_file_binary(const std::string& filename, const std::vector<uint8_t>& data) {
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throw EdgeTTSException("Cannot open file for writing: " + filename);
    }
    
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
}

} // namespace edge_tts