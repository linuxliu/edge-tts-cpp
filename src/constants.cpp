#include "constants.hpp"
#include <sstream>

namespace edge_tts {

std::string get_wss_url() {
    std::ostringstream oss;
    oss << "wss://" << BASE_URL << "/websocket/v1?Ocp-Apim-Subscription-Key=" << TRUSTED_CLIENT_TOKEN;
    return oss.str();
}

std::string get_voice_list_url() {
    std::ostringstream oss;
    oss << "https://" << BASE_URL << "/voices/list?Ocp-Apim-Subscription-Key=" << TRUSTED_CLIENT_TOKEN;
    return oss.str();
}

std::string get_sec_ms_gec_version() {
    return std::string("1-") + CHROMIUM_FULL_VERSION;
}

const std::unordered_map<std::string, std::string>& get_base_headers() {
    static const std::unordered_map<std::string, std::string> headers = {
        {"User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/" + std::string(CHROMIUM_MAJOR_VERSION) + ".0.0.0 Safari/537.36 Edg/" + std::string(CHROMIUM_MAJOR_VERSION) + ".0.0.0"},
        {"Accept-Encoding", "gzip, deflate, br"},
        {"Accept-Language", "en-US,en;q=0.9"}
    };
    return headers;
}

const std::unordered_map<std::string, std::string>& get_wss_headers() {
    static std::unordered_map<std::string, std::string> headers;
    if (headers.empty()) {
        headers = get_base_headers();
        headers["Pragma"] = "no-cache";
        headers["Cache-Control"] = "no-cache";
        headers["Origin"] = "chrome-extension://jdiccldimpdaibmpdkjnbmckianbfold";
        headers["Sec-WebSocket-Protocol"] = "synthesize";
        headers["Sec-WebSocket-Version"] = "13";
    }
    return headers;
}

const std::unordered_map<std::string, std::string>& get_voice_headers() {
    static std::unordered_map<std::string, std::string> headers;
    if (headers.empty()) {
        headers = get_base_headers();
        headers["Authority"] = "speech.platform.bing.com";
        headers["Sec-CH-UA"] = "\" Not;A Brand\";v=\"99\", \"Microsoft Edge\";v=\"" + std::string(CHROMIUM_MAJOR_VERSION) + "\", \"Chromium\";v=\"" + std::string(CHROMIUM_MAJOR_VERSION) + "\"";
        headers["Sec-CH-UA-Mobile"] = "?0";
        headers["Accept"] = "*/*";
        headers["Sec-Fetch-Site"] = "none";
        headers["Sec-Fetch-Mode"] = "cors";
        headers["Sec-Fetch-Dest"] = "empty";
    }
    return headers;
}

} // namespace edge_tts