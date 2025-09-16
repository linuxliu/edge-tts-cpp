#pragma once

#include <stdexcept>
#include <string>

namespace edge_tts {

class EdgeTTSException : public std::runtime_error {
public:
    explicit EdgeTTSException(const std::string& message) 
        : std::runtime_error(message) {}
};

class UnknownResponse : public EdgeTTSException {
public:
    explicit UnknownResponse(const std::string& message) 
        : EdgeTTSException("Unknown response: " + message) {}
};

class UnexpectedResponse : public EdgeTTSException {
public:
    explicit UnexpectedResponse(const std::string& message) 
        : EdgeTTSException("Unexpected response: " + message) {}
};

class NoAudioReceived : public EdgeTTSException {
public:
    explicit NoAudioReceived(const std::string& message) 
        : EdgeTTSException("No audio received: " + message) {}
};

class WebSocketError : public EdgeTTSException {
public:
    explicit WebSocketError(const std::string& message) 
        : EdgeTTSException("WebSocket error: " + message) {}
};

} // namespace edge_tts