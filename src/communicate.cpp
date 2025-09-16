#include "communicate.hpp"
#include "constants.hpp"
#include "exceptions.hpp"
#include "util.hpp"
#include "drm.hpp"
#include "submaker.hpp"
#include <boost/json.hpp>
#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/beast/websocket/ssl.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/url.hpp>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <regex>
#include <algorithm>
#include <openssl/ssl.h>
#include <fstream>
#include <string>
namespace edge_tts {

    Communicate::Communicate(const std::string& text,
                             const std::string& voice,
                             const std::string& rate,
                             const std::string& volume,
                             const std::string& pitch,
                             BoundaryType boundary)
            : config_(voice, rate, volume, pitch, boundary) {

        std::string cleaned_text = remove_incompatible_characters(text);
        std::string escaped_text = escape_xml(cleaned_text);
        text_chunks_ = split_text_by_byte_length(escaped_text, 4096);
    }

    std::vector<TTSChunk> Communicate::stream_sync() {
        std::vector<TTSChunk> chunks;

        stream_async([&chunks](const TTSChunk& chunk) {
            chunks.push_back(chunk);
        });

        return chunks;
    }

    void Communicate::save_to_file(const std::string& audio_filename,
                                   const std::string& subtitle_filename) {
        std::vector<uint8_t> audio_data;
        SubMaker submaker;

        stream_async([&](const TTSChunk& chunk) {
            if (std::holds_alternative<AudioChunk>(chunk)) {
                const auto& audio = std::get<AudioChunk>(chunk);
                audio_data.insert(audio_data.end(), audio.data.begin(), audio.data.end());
            } else if (std::holds_alternative<MetadataChunk>(chunk) && !subtitle_filename.empty()) {
                const auto& meta = std::get<MetadataChunk>(chunk);
                submaker.feed(meta);
            }
        });

        write_file_binary(audio_filename, audio_data);

        if (!subtitle_filename.empty()) {
            std::string srt_content = submaker.get_srt();
            std::ofstream file(subtitle_filename);
            if (file.is_open()) {
                file << srt_content;
            }
        }
    }

    std::string Communicate::remove_incompatible_characters(const std::string& text) {
        std::string result = text;

        for (char& c : result) {
            int code = static_cast<unsigned char>(c);
            if ((code >= 0 && code <= 8) || (code >= 11 && code <= 12) || (code >= 14 && code <= 31)) {
                c = ' ';
            }
        }

        return result;
    }

    std::vector<std::string> Communicate::split_text_by_byte_length(const std::string& text, size_t max_length) {
        std::vector<std::string> chunks;
        std::string remaining = text;

        while (remaining.length() > max_length) {
            size_t split_pos = max_length;

            // Find last newline or space within limit
            size_t newline_pos = remaining.rfind('\n', split_pos);
            size_t space_pos = remaining.rfind(' ', split_pos);

            if (newline_pos != std::string::npos) {
                split_pos = newline_pos;
            } else if (space_pos != std::string::npos) {
                split_pos = space_pos;
            }

            // Avoid splitting XML entities
            while (split_pos > 0) {
                size_t amp_pos = remaining.rfind('&', split_pos);
                if (amp_pos != std::string::npos) {
                    size_t semicolon_pos = remaining.find(';', amp_pos);
                    if (semicolon_pos == std::string::npos || semicolon_pos >= split_pos) {
                        split_pos = amp_pos;
                        continue;
                    }
                }
                break;
            }

            if (split_pos == 0) split_pos = 1; // Avoid infinite loop

            std::string chunk = remaining.substr(0, split_pos);
            // Trim whitespace
            chunk.erase(0, chunk.find_first_not_of(" \t\n\r"));
            chunk.erase(chunk.find_last_not_of(" \t\n\r") + 1);

            if (!chunk.empty()) {
                chunks.push_back(chunk);
            }

            remaining = remaining.substr(split_pos);
        }

        // Add remaining text
        remaining.erase(0, remaining.find_first_not_of(" \t\n\r"));
        remaining.erase(remaining.find_last_not_of(" \t\n\r") + 1);
        if (!remaining.empty()) {
            chunks.push_back(remaining);
        }

        return chunks;
    }

    std::string Communicate::create_ssml(const std::string& text) {
        std::ostringstream oss;
        oss << "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='en-US'>"
            << "<voice name='" << config_.voice << "'>"
            << "<prosody pitch='" << config_.pitch << "' rate='" << config_.rate << "' volume='" << config_.volume << "'>"
            << text
            << "</prosody>"
            << "</voice>"
            << "</speak>";
        return oss.str();
    }

    std::string Communicate::generate_connect_id() {
        boost::uuids::uuid uuid = boost::uuids::random_generator()();
        std::string uuid_str = boost::uuids::to_string(uuid);
        uuid_str.erase(std::remove(uuid_str.begin(), uuid_str.end(), '-'), uuid_str.end());
        return uuid_str;
    }

    std::string Communicate::get_current_timestamp() {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        std::ostringstream oss;
        oss << std::put_time(std::gmtime(&time_t), "%a %b %d %Y %H:%M:%S GMT+0000 (Coordinated Universal Time)");
        return oss.str();
    }

    void Communicate::stream_async(ChunkCallback callback) {
        if (state_.stream_was_called) {
            throw EdgeTTSException("stream can only be called once");
        }
        state_.stream_was_called = true;

        for (const auto& text_chunk : text_chunks_) {
            state_.partial_text = text_chunk;
            perform_websocket_communication(callback);
        }
    }

    void Communicate::perform_websocket_communication(ChunkCallback callback) {
        namespace beast = boost::beast;
        namespace http = beast::http;
        namespace websocket = beast::websocket;
        namespace net = boost::asio;
        namespace ssl = net::ssl;
        using tcp = net::ip::tcp;

        try {
            // Parse WebSocket URL
            boost::url ws_url(get_wss_url());
            std::string host = ws_url.host();
            std::string port = ws_url.port().empty() ? "443" : std::string(ws_url.port());

            // Build full WebSocket path with connection ID and DRM parameters
            std::string connect_id = generate_connect_id();
            std::ostringstream path_stream;
            path_stream << ws_url.path() << "?" << ws_url.query()
                        << "&ConnectionId=" << connect_id
                        << "&Sec-MS-GEC=" << DRM::generate_sec_ms_gec()
                        << "&Sec-MS-GEC-Version=" << get_sec_ms_gec_version();
            std::string target = path_stream.str();

            // IO context
            net::io_context ioc;

            // SSL context
            ssl::context ctx(ssl::context::tlsv12_client);
            ctx.set_default_verify_paths();
            ctx.set_verify_mode(ssl::verify_peer);

            // WebSocket stream
            websocket::stream<beast::ssl_stream<beast::tcp_stream>> ws(ioc, ctx);

            // Set SNI hostname
            if (!SSL_set_tlsext_host_name(ws.next_layer().native_handle(), host.c_str())) {
                beast::error_code ec{static_cast<int>(::ERR_get_error()), net::error::get_ssl_category()};
                throw beast::system_error{ec};
            }

            // Resolve and connect
            tcp::resolver resolver(ioc);
            auto const results = resolver.resolve(host, port);
            beast::get_lowest_layer(ws).connect(results);

            // SSL handshake
            ws.next_layer().handshake(ssl::stream_base::client);

            // Set WebSocket options
            ws.set_option(websocket::stream_base::timeout::suggested(beast::role_type::client));

            // Enable compression (deflate)
            websocket::permessage_deflate pmd;
            pmd.client_enable = true;
            pmd.server_max_window_bits = 15;
            pmd.client_max_window_bits = 15;
            ws.set_option(pmd);

            ws.set_option(websocket::stream_base::decorator(
                    [](websocket::request_type& req) {
                        const auto& headers = get_wss_headers();
                        for (const auto& [key, value] : headers) {
                            req.set(key, value);
                        }
                    }));

            // WebSocket handshake
            ws.handshake(host, target);

            // Send speech config request
            std::string word_boundary = (config_.boundary == BoundaryType::WordBoundary) ? "true" : "false";
            std::string sentence_boundary = (config_.boundary == BoundaryType::SentenceBoundary) ? "true" : "false";

            std::ostringstream config_request;
            config_request << "X-Timestamp:" << get_current_timestamp() << "\r\n"
                           << "Content-Type:application/json; charset=utf-8\r\n"
                           << "Path:speech.config\r\n\r\n"
                           << "{\"context\":{\"synthesis\":{\"audio\":{\"metadataoptions\":{"
                           << "\"sentenceBoundaryEnabled\":\"" << sentence_boundary << "\","
                           << "\"wordBoundaryEnabled\":\"" << word_boundary << "\"},"
                           << "\"outputFormat\":\"audio-24khz-48kbitrate-mono-mp3\"}}}}\r\n";

            ws.write(net::buffer(config_request.str()));

            // Send SSML request
            std::string ssml = create_ssml(state_.partial_text);
            std::ostringstream ssml_request;
            ssml_request << "X-RequestId:" << generate_connect_id() << "\r\n"
                         << "Content-Type:application/ssml+xml\r\n"
                         << "X-Timestamp:" << get_current_timestamp() << "Z\r\n"
                         << "Path:ssml\r\n\r\n"
                         << ssml;

            ws.write(net::buffer(ssml_request.str()));

            // Read responses
            bool audio_received = false;
            beast::flat_buffer buffer;

            while (true) {
                beast::error_code ec;
                ws.read(buffer, ec);

                if (ec) {
                    if (ec == websocket::error::closed) {
                        break;
                    }
                    throw WebSocketError("WebSocket read error: " + ec.message());
                }

                // Check if it's a text or binary message
                if (ws.got_text()) {
                    // Text message - contains headers and possibly metadata
                    std::string message = beast::buffers_to_string(buffer.data());
                    buffer.consume(buffer.size());

                    if (message.empty()) continue;

                    // Parse headers
                    size_t header_end = message.find("\r\n\r\n");
                    if (header_end != std::string::npos) {
                        std::string headers = message.substr(0, header_end);
                        std::string data = message.substr(header_end + 4);

                        // Extract Path header
                        std::string path;
                        std::istringstream header_stream(headers);
                        std::string line;
                        while (std::getline(header_stream, line)) {
                            if (line.find("Path:") == 0) {
                                path = line.substr(5);
                                // Remove carriage return
                                if (!path.empty() && path.back() == '\r') {
                                    path.pop_back();
                                }
                                break;
                            }
                        }

                        if (path == "audio.metadata") {
                            // Parse and yield metadata
                            try {
                                MetadataChunk meta = parse_metadata(data);
                                callback(meta);

                                state_.last_duration_offset = meta.offset + meta.duration;
                            } catch (const std::exception& e) {
                                // Continue on metadata parse errors
                            }
                        } else if (path == "turn.end") {
                            // Update offset compensation and break
                            state_.offset_compensation = state_.last_duration_offset + 8750000;
                            break;
                        } else if (path == "response" || path == "turn.start") {
                            // Ignore these paths
                            continue;
                        }
                    }
                } else {
                    // Binary message - contains audio data
                    auto data = buffer.data();
                    std::vector<uint8_t> message_bytes;
                    message_bytes.reserve(beast::buffer_bytes(data));

                    for (auto const& buf : beast::buffers_range(data)) {
                        message_bytes.insert(message_bytes.end(),
                                             static_cast<const uint8_t*>(buf.data()),
                                             static_cast<const uint8_t*>(buf.data()) + buf.size());
                    }
                    buffer.consume(buffer.size());

                    if (message_bytes.size() >= 2) {
                        // First two bytes contain header length
                        uint16_t header_length = (message_bytes[0] << 8) | message_bytes[1];

                        if (header_length + 2 <= message_bytes.size()) {
                            // Parse binary headers
                            std::string headers(message_bytes.begin() + 2,
                                                message_bytes.begin() + 2 + header_length);

                            // Check if this is audio data
                            if (headers.find("Path:audio") != std::string::npos) {
                                // Check content type
                                bool is_audio_mpeg = headers.find("Content-Type:audio/mpeg") != std::string::npos;
                                bool no_content_type = headers.find("Content-Type:") == std::string::npos;

                                if (is_audio_mpeg || no_content_type) {
                                    // Extract audio data
                                    size_t audio_start = 2 + header_length;
                                    if (audio_start < message_bytes.size()) {
                                        std::vector<uint8_t> audio_data(message_bytes.begin() + audio_start,
                                                                        message_bytes.end());

                                        if (!audio_data.empty() && is_audio_mpeg) {
                                            AudioChunk audio;
                                            audio.data = std::move(audio_data);
                                            callback(audio);
                                            audio_received = true;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (!audio_received) {
                throw NoAudioReceived("No audio data received from the service");
            }

            // Close WebSocket
            beast::error_code close_ec;
            ws.close(websocket::close_code::normal, close_ec);

        } catch (const beast::system_error& e) {
            if (e.code() == websocket::error::closed ||
                e.code() == http::error::end_of_stream ||
                e.code() == net::error::eof) {
                // Connection closed normally
                return;
            }

            // Check for 403 error and retry with clock skew adjustment
            if (e.code().value() == 403) {
                try {
                    DRM::handle_client_response_error(403, "");
                    // Retry once
                    perform_websocket_communication(callback);
                    return;
                } catch (...) {
                    // If retry fails, throw original error
                }
            }

            throw WebSocketError(std::string("WebSocket communication failed: ") + e.what());
        } catch (const std::exception& e) {
            throw WebSocketError("WebSocket communication failed: " + std::string(e.what()));
        }
    }

    MetadataChunk Communicate::parse_metadata(const std::string& data) {
        boost::json::value json_val = boost::json::parse(data);
        auto& metadata_array = json_val.at("Metadata").as_array();

        for (const auto& meta_obj : metadata_array) {
            std::string type = meta_obj.at("Type").as_string().c_str();

            if (type == "WordBoundary" || type == "SentenceBoundary") {
                MetadataChunk chunk;
                chunk.type = type;

                auto& data_obj = meta_obj.at("Data").as_object();
                chunk.offset = data_obj.at("Offset").as_int64() + state_.offset_compensation;
                chunk.duration = data_obj.at("Duration").as_int64();
                chunk.text = unescape_xml(data_obj.at("text").at("Text").as_string().c_str());

                return chunk;
            }
        }

        throw UnexpectedResponse("No WordBoundary metadata found");
    }

} // namespace edge_tts