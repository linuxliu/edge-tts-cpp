#include "voices.hpp"
#include "constants.hpp"
#include "exceptions.hpp"
#include "drm.hpp"
#include <boost/json.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/beast/version.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl/error.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/url.hpp>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <openssl/ssl.h>

namespace edge_tts {

void VoicesManager::fetch_voices() {
    if (voices_fetched_) return;
    
    voices_ = fetch_voices_from_service();
    voices_fetched_ = true;
}

std::vector<Voice> VoicesManager::find_voices(const std::unordered_map<std::string, std::string>& criteria) const {
    std::vector<Voice> matching_voices;
    
    for (const auto& voice : voices_) {
        bool matches = true;
        
        for (const auto& [key, value] : criteria) {
            if (key == "Gender" && voice.gender != value) {
                matches = false;
                break;
            } else if (key == "Locale" && voice.locale != value) {
                matches = false;
                break;
            } else if (key == "Name" && voice.name != value) {
                matches = false;
                break;
            }
        }
        
        if (matches) {
            matching_voices.push_back(voice);
        }
    }
    
    return matching_voices;
}

void VoicesManager::print_voices() const {
    std::cout << std::left 
              << std::setw(35) << "Name"
              << std::setw(10) << "Gender"
              << std::setw(25) << "ContentCategories"
              << std::setw(40) << "VoicePersonalities"
              << std::endl;
    
    std::cout << std::string(110, '-') << std::endl;
    
    for (const auto& voice : voices_) {
        std::string categories;
        for (size_t i = 0; i < voice.content_categories.size(); ++i) {
            if (i > 0) categories += ", ";
            categories += voice.content_categories[i];
        }
        
        std::string personalities;
        for (size_t i = 0; i < voice.voice_personalities.size(); ++i) {
            if (i > 0) personalities += ", ";
            personalities += voice.voice_personalities[i];
        }
        
        std::cout << std::left
                  << std::setw(35) << voice.short_name
                  << std::setw(10) << voice.gender
                  << std::setw(25) << categories
                  << std::setw(40) << personalities
                  << std::endl;
    }
}

std::vector<Voice> VoicesManager::fetch_voices_from_service() {
    namespace beast = boost::beast;
    namespace http = beast::http;
    namespace net = boost::asio;
    namespace ssl = net::ssl;
    using tcp = net::ip::tcp;
    
    try {
        // Parse the voice list URL
        boost::url voice_url(get_voice_list_url());
        std::string host = voice_url.host();
        std::string port = voice_url.port().empty() ? "443" : std::string(voice_url.port());
        
        // Build the full request path with DRM parameters
        std::ostringstream path_stream;
        path_stream << voice_url.path() << "?" << voice_url.query()
                   << "&Sec-MS-GEC=" << DRM::generate_sec_ms_gec()
                   << "&Sec-MS-GEC-Version=" << get_sec_ms_gec_version();
        std::string target = path_stream.str();
        
        // IO context
        net::io_context ioc;
        
        // SSL context
        ssl::context ctx(ssl::context::tlsv12_client);
        ctx.set_default_verify_paths();
        ctx.set_verify_mode(ssl::verify_peer);
        
        // Resolver and stream
        tcp::resolver resolver(ioc);
        beast::ssl_stream<beast::tcp_stream> stream(ioc, ctx);
        
        // Set SNI hostname
        if (!SSL_set_tlsext_host_name(stream.native_handle(), host.c_str())) {
            beast::error_code ec{static_cast<int>(::ERR_get_error()), net::error::get_ssl_category()};
            throw beast::system_error{ec};
        }
        
        // Resolve and connect
        auto const results = resolver.resolve(host, port);
        beast::get_lowest_layer(stream).connect(results);
        
        // Perform SSL handshake
        stream.handshake(ssl::stream_base::client);
        
        // Set up HTTP request
        http::request<http::string_body> req{http::verb::get, target, 11};
        req.set(http::field::host, host);
        
        // Add headers from constants
        const auto& headers = get_voice_headers();
        for (const auto& [key, value] : headers) {
            req.set(key, value);
        }
        
        // Send the request
        http::write(stream, req);
        
        // Receive the response
        beast::flat_buffer buffer;
        http::response<http::string_body> res;
        http::read(stream, buffer, res);
        
        // Check for HTTP errors
        if (res.result() == http::status::forbidden) {
            // Handle 403 error with clock skew adjustment
            std::string date_header;
            auto date_it = res.find(http::field::date);
            if (date_it != res.end()) {
                date_header = std::string(date_it->value());
            }
            
            DRM::handle_client_response_error(403, date_header);
            
            // Retry the request with adjusted clock skew
            return fetch_voices_from_service();
        }
        
        if (res.result() != http::status::ok) {
            throw EdgeTTSException("HTTP request failed with status: " + std::to_string(static_cast<int>(res.result())));
        }
        
        // Parse JSON response
        boost::json::value json_response = boost::json::parse(res.body());
        if (!json_response.is_array()) {
            throw EdgeTTSException("Invalid JSON response: expected array");
        }
        
        std::vector<Voice> voices;
        const auto& json_array = json_response.as_array();
        
        for (const auto& voice_json : json_array) {
            if (!voice_json.is_object()) continue;
            
            const auto& voice_obj = voice_json.as_object();
            Voice voice;
            
            // Extract basic voice information
            if (voice_obj.contains("Name") && voice_obj.at("Name").is_string()) {
                voice.name = voice_obj.at("Name").as_string().c_str();
            }
            
            if (voice_obj.contains("ShortName") && voice_obj.at("ShortName").is_string()) {
                voice.short_name = voice_obj.at("ShortName").as_string().c_str();
            }
            
            if (voice_obj.contains("Gender") && voice_obj.at("Gender").is_string()) {
                voice.gender = voice_obj.at("Gender").as_string().c_str();
            }
            
            if (voice_obj.contains("Locale") && voice_obj.at("Locale").is_string()) {
                voice.locale = voice_obj.at("Locale").as_string().c_str();
            }
            
            // Extract VoiceTag information
            if (voice_obj.contains("VoiceTag") && voice_obj.at("VoiceTag").is_object()) {
                const auto& voice_tag = voice_obj.at("VoiceTag").as_object();
                
                // Content categories
                if (voice_tag.contains("ContentCategories") && voice_tag.at("ContentCategories").is_array()) {
                    const auto& categories = voice_tag.at("ContentCategories").as_array();
                    for (const auto& category : categories) {
                        if (category.is_string()) {
                            voice.content_categories.push_back(category.as_string().c_str());
                        }
                    }
                }
                
                // Voice personalities
                if (voice_tag.contains("VoicePersonalities") && voice_tag.at("VoicePersonalities").is_array()) {
                    const auto& personalities = voice_tag.at("VoicePersonalities").as_array();
                    for (const auto& personality : personalities) {
                        if (personality.is_string()) {
                            voice.voice_personalities.push_back(personality.as_string().c_str());
                        }
                    }
                }
            }
            
            // Ensure VoiceTag arrays exist even if empty
            if (voice.content_categories.empty()) {
                voice.content_categories.push_back("General");
            }
            if (voice.voice_personalities.empty()) {
                voice.voice_personalities.push_back("Friendly");
            }
            
            voices.push_back(voice);
        }
        
        // Graceful shutdown
        beast::error_code ec;
        stream.shutdown(ec);
        
        return voices;
        
    } catch (const std::exception& e) {
        throw EdgeTTSException("Failed to fetch voices from service: " + std::string(e.what()));
    }
}

std::vector<Voice> list_voices() {
    VoicesManager manager;
    manager.fetch_voices();
    return manager.get_voices();
}

} // namespace edge_tts