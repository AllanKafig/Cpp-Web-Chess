#include "../src/engine/bitboard_engine.cpp"
#include <charconv>
#include <string_view>

int main(int argc, char* argv[]) try {
    bool divide = argc > 1 && std::string_view(argv[1]) == "--divide";
    int first = divide ? 2 : 1;
    if (argc <= first || argc > first + 2) {
        std::cerr << "Usage: bitboard_engine [--divide] depth [\"FEN\"]\n";
        return 1;
    }

    std::string_view value = argv[first];
    int depth;
    auto end = value.data() + value.size();
    auto result = std::from_chars(value.data(), end, depth);
    if (result.ec != std::errc{} || result.ptr != end || depth < 0) {
        throw std::invalid_argument("Depth must be a nonnegative integer");
    }

    BitBoard board(argc == first + 2 ? argv[first + 1] :
                   "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    BitBoardEngine engine;
    if (divide) {
        engine.divide(board, depth);
    } else {
        std::cout << engine.perft(board, depth) << '\n';
    }
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
