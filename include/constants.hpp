#pragma once

#include <string>
#include <unordered_map>

namespace edge_tts {

constexpr const char* BASE_URL = "api.msedgeservices.com/tts/cognitiveservices";
constexpr const char* TRUSTED_CLIENT_TOKEN = "6A5AA1D4EAFF4E9FB37E23D68491D6F4";
constexpr const char* DEFAULT_VOICE = "en-US-EmmaMultilingualNeural";
constexpr const char* CHROMIUM_FULL_VERSION = "140.0.3485.14";
constexpr const char* CHROMIUM_MAJOR_VERSION = "140";

std::string get_wss_url();
std::string get_voice_list_url();
std::string get_sec_ms_gec_version();

const std::unordered_map<std::string, std::string>& get_base_headers();
const std::unordered_map<std::string, std::string>& get_wss_headers();
const std::unordered_map<std::string, std::string>& get_voice_headers();

} // namespace edge_tts