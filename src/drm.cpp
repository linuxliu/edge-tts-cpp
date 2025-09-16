#include "drm.hpp"
#include "constants.hpp"
#include "exceptions.hpp"
#include <chrono>
#include <iomanip>
#include <sstream>
#include <cmath>
#include <openssl/sha.h>

namespace edge_tts {

double DRM::clock_skew_seconds_ = 0.0;

void DRM::adjust_clock_skew_seconds(double skew_seconds) {
    clock_skew_seconds_ += skew_seconds;
}

double DRM::get_unix_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    auto seconds = std::chrono::duration_cast<std::chrono::duration<double>>(duration);
    return seconds.count() + clock_skew_seconds_;
}

double DRM::parse_rfc2616_date(const std::string& date) {
    std::tm tm = {};
    std::istringstream ss(date);
    
    // Parse RFC 2616 format: "Wed, 21 Oct 2015 07:28:00 GMT"
    ss >> std::get_time(&tm, "%a, %d %b %Y %H:%M:%S");
    
    if (ss.fail()) {
        return 0.0; // Return 0 on parse failure
    }
    
    // Convert to Unix timestamp (UTC)
    auto time_point = std::chrono::system_clock::from_time_t(std::mktime(&tm));
    auto duration = time_point.time_since_epoch();
    auto seconds = std::chrono::duration_cast<std::chrono::duration<double>>(duration);
    
    // Adjust for timezone difference (mktime assumes local time, we want UTC)
    return seconds.count() - timezone;
}

std::string DRM::generate_sec_ms_gec() {
    // Get current timestamp with clock skew correction
    double ticks = get_unix_timestamp();
    
    // Switch to Windows file time epoch (1601-01-01 00:00:00 UTC)
    ticks += WIN_EPOCH;
    
    // Round down to nearest 5 minutes (300 seconds)
    ticks = std::floor(ticks / 300.0) * 300.0;
    
    // Convert to 100-nanosecond intervals (Windows file time format)
    ticks *= S_TO_NS / 100.0;
    
    // Create string to hash
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(0) << ticks << TRUSTED_CLIENT_TOKEN;
    std::string str_to_hash = oss.str();
    
    // Compute SHA256 hash
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(str_to_hash.c_str()), 
           str_to_hash.length(), hash);
    
    // Convert to uppercase hex string
    std::ostringstream hex_stream;
    hex_stream << std::hex << std::uppercase;
    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
        hex_stream << std::setw(2) << std::setfill('0') << static_cast<int>(hash[i]);
    }
    
    return hex_stream.str();
}

void DRM::handle_client_response_error(int status_code, const std::string& date_header) {
    if (status_code != 403) {
        return; // Only handle 403 errors
    }
    
    if (date_header.empty()) {
        throw EdgeTTSException("No server date in headers for clock skew adjustment");
    }
    
    double server_timestamp = parse_rfc2616_date(date_header);
    if (server_timestamp == 0.0) {
        throw EdgeTTSException("Failed to parse server date: " + date_header);
    }
    
    double client_timestamp = get_unix_timestamp();
    adjust_clock_skew_seconds(server_timestamp - client_timestamp);
}

} // namespace edge_tts