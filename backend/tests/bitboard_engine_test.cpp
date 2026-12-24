#define DOCTEST_CONFIG_IMPLEMENT
#include "../third_party/doctest.h"
#include "../src/engine/bitboard_engine.cpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

struct PerftResult {
    int position;
    int depth;
    uint64_t nodes;
    double seconds;
};

static std::vector<PerftResult> results;

int main(int argc, char** argv) {
    doctest::Context context(argc, argv);
    const int status = context.run();
    if (results.empty()) return status;

    uint64_t totalNodes = 0;
    double totalSeconds = 0;
    auto printRow = [](const std::string& position, const std::string& depth, uint64_t nodes, double seconds) {
        const double mnps = seconds > 0 ? nodes / seconds / 1e6 : 0;
        std::cout << std::setw(8) << position << std::setw(7) << depth << std::setw(15) << nodes
                  << std::fixed << std::setprecision(4) << std::setw(12) << seconds
                  << std::setprecision(2) << std::setw(10) << mnps << '\n';
    };

    std::cout << "\nPosition  Depth          Nodes     Seconds      MNPS\n";
    for (const auto& result : results) {
        printRow(std::to_string(result.position), std::to_string(result.depth), result.nodes, result.seconds);
        totalNodes += result.nodes;
        totalSeconds += result.seconds;
    }
    printRow("Total", "", totalNodes, totalSeconds);
    return status;
}

// Same positions as engine_test.cpp.
// https://www.chessprogramming.org/Perft_Results
// Position 5 at depth 6 is also listed in the StockNemo PERFT results.
// Print the count under each root move when a reference total doesn't match.
static void checkPerft(BitBoard& chessBoard, int position, int depth, uint64_t expected) {
    BitBoardEngine engine;
    const auto begin = std::chrono::steady_clock::now();
    const uint64_t got = engine.perft(chessBoard, depth);
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - begin;
    const double seconds = elapsed.count();
    std::cout << "Position " << position << "  depth " << depth
              << (got == expected ? "  PASS  " : "  FAIL  ")
              << got << " nodes  " << seconds << " s  ";
    if (seconds > 0) std::cout << got / seconds / 1e6 << " MNPS";
    else std::cout << "MNPS unavailable";
    std::cout << std::endl;

    if (depth >= 5) results.push_back({position, depth, got, seconds});
    CAPTURE(depth);
    CHECK(got == expected);
    if (got != expected) engine.divide(chessBoard, depth);
}

TEST_CASE("BitBoard perft Position 1") {
    BitBoard chessBoard("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    checkPerft(chessBoard, 1, 0, 1);
    checkPerft(chessBoard, 1, 1, 20);
    checkPerft(chessBoard, 1, 2, 400);
    checkPerft(chessBoard, 1, 3, 8902);
    checkPerft(chessBoard, 1, 4, 197281);
    checkPerft(chessBoard, 1, 5, 4865609);
    checkPerft(chessBoard, 1, 6, 119060324);
}

TEST_CASE("BitBoard perft Position 2") {
    BitBoard chessBoard("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    checkPerft(chessBoard, 2, 1, 48);
    checkPerft(chessBoard, 2, 2, 2039);
    checkPerft(chessBoard, 2, 3, 97862);
    checkPerft(chessBoard, 2, 4, 4085603);
    checkPerft(chessBoard, 2, 5, 193690690);
    checkPerft(chessBoard, 2, 6, 8031647685);
}

TEST_CASE("BitBoard perft Position 3") {
    BitBoard chessBoard("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    checkPerft(chessBoard, 3, 1, 14);
    checkPerft(chessBoard, 3, 2, 191);
    checkPerft(chessBoard, 3, 3, 2812);
    checkPerft(chessBoard, 3, 4, 43238);
    checkPerft(chessBoard, 3, 5, 674624);
    checkPerft(chessBoard, 3, 6, 11030083);
}

TEST_CASE("BitBoard perft Position 4") {
    BitBoard chessBoard("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");
    checkPerft(chessBoard, 4, 1, 6);
    checkPerft(chessBoard, 4, 2, 264);
    checkPerft(chessBoard, 4, 3, 9467);
    checkPerft(chessBoard, 4, 4, 422333);
    checkPerft(chessBoard, 4, 5, 15833292);
    checkPerft(chessBoard, 4, 6, 706045033);
}

TEST_CASE("BitBoard perft Position 5") {
    BitBoard chessBoard("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8");
    checkPerft(chessBoard, 5, 1, 44);
    checkPerft(chessBoard, 5, 2, 1486);
    checkPerft(chessBoard, 5, 3, 62379);
    checkPerft(chessBoard, 5, 4, 2103487);
    checkPerft(chessBoard, 5, 5, 89941194);
    checkPerft(chessBoard, 5, 6, 3048196529);
}

TEST_CASE("BitBoard perft Position 6") {
    BitBoard chessBoard("r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10");
    checkPerft(chessBoard, 6, 1, 46);
    checkPerft(chessBoard, 6, 2, 2079);
    checkPerft(chessBoard, 6, 3, 89890);
    checkPerft(chessBoard, 6, 4, 3894594);
    checkPerft(chessBoard, 6, 5, 164075551);
    checkPerft(chessBoard, 6, 6, 6923051137);
}

TEST_CASE("BitBoard divide lists special moves and restores the root position") {
    BitBoard chessBoard("r3k3/1P6/8/2PpP3/8/8/8/4K2R w Kq d6 0 8");
    BitBoardEngine engine;
    const uint64_t depth1 = engine.perft(chessBoard, 1);
    const uint64_t depth3 = engine.perft(chessBoard, 3);
    std::ostringstream output;
    CHECK(engine.divide(chessBoard, 1, output) == depth1);
    const std::string moves = output.str();
    CHECK(moves.find("e1g1: 1\n") != std::string::npos);
    CHECK(moves.find("c5d6: 1\n") != std::string::npos);
    CHECK(moves.find("e5d6: 1\n") != std::string::npos);
    CHECK(moves.find("b7a8q: 1\n") != std::string::npos);
    CHECK(moves.find("b7a8r: 1\n") != std::string::npos);
    CHECK(moves.find("b7a8b: 1\n") != std::string::npos);
    CHECK(moves.find("b7a8n: 1\n") != std::string::npos);
    CHECK(engine.divide(chessBoard, 3, output) == depth3);
    CHECK(chessBoard.isWhiteTurn == true);
    CHECK(chessBoard.castlelingRights == "Kq");
    CHECK(chessBoard.enPassantSquare == 43);
    CHECK(chessBoard.half_move_count == 0);
    CHECK(chessBoard.full_move_count == 8);
    CHECK(engine.perft(chessBoard, 3) == depth3);
}

TEST_CASE("BitBoard perft with no legal moves") {
    BitBoard chessBoard("7k/6Q1/5K2/8/8/8/8/8 b - - 0 1");
    BitBoardEngine engine;
    CHECK(engine.perft(chessBoard, 0) == 1);
    CHECK(engine.perft(chessBoard, 1) == 0);
    CHECK(engine.perft(chessBoard, 2) == 0);
    CHECK_THROWS_AS(engine.perft(chessBoard, -1), std::invalid_argument);
}

TEST_CASE("BitBoard perft counts legal moves through draws and preserves game history") {
    BitBoardEngine engine;
    BitBoard kings("7k/8/8/8/8/8/8/K7 w - - 0 1");
    CHECK(kings.getGameResult() == GameResult::InsufficientMaterial);
    CHECK(engine.perft(kings, 2) == 9);

    BitBoard chessBoard("4k1n1/8/8/8/8/8/8/4K1N1 w - - 0 1");
    const auto expected = engine.perft(chessBoard, 3);
    for (int i = 0; i < 2; ++i) {
        chessBoard.makeMove({6, 21});
        chessBoard.makeMove({62, 45});
        chessBoard.makeMove({21, 6});
        chessBoard.makeMove({45, 62});
    }
    CHECK(chessBoard.getGameResult() == GameResult::ThreefoldRepetition);
    CHECK(engine.perft(chessBoard, 3) == expected);
    CHECK(chessBoard.getGameResult() == GameResult::ThreefoldRepetition);
}
