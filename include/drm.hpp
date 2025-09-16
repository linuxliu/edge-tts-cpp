#pragma once

#include <string>
#include <chrono>

namespace edge_tts {

class DRM {
public:
    // Adjust clock skew in seconds
    static void adjust_clock_skew_seconds(double skew_seconds);
    
    // Get current Unix timestamp with clock skew correction
    static double get_unix_timestamp();
    
    // Parse RFC 2616 date string to Unix timestamp
    static double parse_rfc2616_date(const std::string& date);
    
    // Generate Sec-MS-GEC token
    static std::string generate_sec_ms_gec();
    
    // Handle client response error for clock skew adjustment
    static void handle_client_response_error(int status_code, const std::string& date_header);

private:
    static double clock_skew_seconds_;
    static constexpr double WIN_EPOCH = 11644473600.0;
    static constexpr double S_TO_NS = 1e9;
};

} // namespace edge_tts