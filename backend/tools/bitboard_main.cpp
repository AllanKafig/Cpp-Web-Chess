#include "../src/engine/bitboard.cpp"
#include <iomanip>
#include <iostream>

int main(int argc, char* argv[]) try {
    if (argc > 2) {
        std::cerr << "Usage: bitboard [\"FEN\"]\n";
        return 1;
    }
    const BitBoard bits(argc == 2 ? argv[1] : "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    std::cout << "Sliding attacks use " << (sliding::usesPext() ? "hardware PEXT" : "ray scans") << '\n'
              << "a1 = bit 0, h8 = bit 63\n"
              << "Mask             White               Black\n";
    auto print = [](const char* name, uint64_t white, uint64_t black) {
        std::cout << std::left << std::setfill(' ') << std::setw(17) << name
                  << std::right << std::hex << std::setfill('0')
                  << "0x" << std::setw(16) << white
                  << "  0x" << std::setw(16) << black << '\n';
    };
    print("Pawns", bits.whitePawns, bits.blackPawns);
    print("Knights", bits.whiteKnights, bits.blackKnights);
    print("Bishops", bits.whiteBishops, bits.blackBishops);
    print("Rooks", bits.whiteRooks, bits.blackRooks);
    print("Queens", bits.whiteQueens, bits.blackQueens);
    print("King", bits.whiteKing, bits.blackKing);
    print("Occupied", bits.occupancy(White), bits.occupancy(Black));
    print("Knight attacks", bits.knightAttacks(White), bits.knightAttacks(Black));
    print("Bishop attacks", bits.bishopAttacks(White), bits.bishopAttacks(Black));
    print("Rook attacks", bits.rookAttacks(White), bits.rookAttacks(Black));
    print("Queen attacks", bits.queenAttacks(White), bits.queenAttacks(Black));
    print("King attacks", bits.kingAttacks(White), bits.kingAttacks(Black));
    print("Pawn attacks", bits.pawnAttacks(White), bits.pawnAttacks(Black));
    std::cout << "\nKing safety\n";
    print("Checkers", bits.checkers(White), bits.checkers(Black));
    print("Pinned pieces", bits.pinnedPieces(White), bits.pinnedPieces(Black));
    std::cout << "\nLegal destinations\n";
    print("Knight moves", bits.knightMoves(White), bits.knightMoves(Black));
    print("Bishop moves", bits.bishopMoves(White), bits.bishopMoves(Black));
    print("Rook moves", bits.rookMoves(White), bits.rookMoves(Black));
    print("Queen moves", bits.queenMoves(White), bits.queenMoves(Black));
    print("King moves", bits.kingMoves(White), bits.kingMoves(Black));
    print("Castling", bits.castlingMoves(White), bits.castlingMoves(Black));
    print("Pawn pushes", bits.pawnPushes(White), bits.pawnPushes(Black));
    print("Pawn captures", bits.pawnCaptures(White), bits.pawnCaptures(Black));
    print("En passant", bits.enPassantMoves(White), bits.enPassantMoves(Black));
    print("Pawn moves", bits.pawnMoves(White), bits.pawnMoves(Black));

    for (Color side : {White, Black}) {
        auto promotions = bits.promotionMoves(side);
        if (promotions.empty()) continue;
        std::cout << (side == White ? "White" : "Black") << " promotions";
        for (const auto& move : promotions) {
            std::cout << ' ' << char('a' + move.from % 8) << char('1' + move.from / 8)
                      << char('a' + move.to % 8) << char('1' + move.to / 8) << '=' << move.piece;
        }
        std::cout << '\n';
    }
} catch (const std::invalid_argument& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
