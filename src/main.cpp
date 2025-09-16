#include "util.hpp"
#include "exceptions.hpp"
#include <iostream>

int main(int argc, char* argv[]) {
    try {
        auto args = edge_tts::parse_arguments(argc, argv);
        edge_tts::run_tts(args);
        return 0;
    } catch (const edge_tts::EdgeTTSException& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Unexpected error: " << e.what() << std::endl;
        return 1;
    }
}