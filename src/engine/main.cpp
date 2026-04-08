#include "uci.h"

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;
    // Ensure unbuffered I/O for UCI compliance
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    UCIEngine engine;
    engine.loop();
    return 0;
}
