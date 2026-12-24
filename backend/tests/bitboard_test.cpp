#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "../third_party/doctest.h"
#include "../src/engine/bitboard.cpp"

static void checkPosition(const BitBoard& board, const BitBoard& expected) {
    CHECK(board.whitePawns == expected.whitePawns);
    CHECK(board.blackPawns == expected.blackPawns);
    CHECK(board.whiteKnights == expected.whiteKnights);
    CHECK(board.blackKnights == expected.blackKnights);
    CHECK(board.whiteBishops == expected.whiteBishops);
    CHECK(board.blackBishops == expected.blackBishops);
    CHECK(board.whiteRooks == expected.whiteRooks);
    CHECK(board.blackRooks == expected.blackRooks);
    CHECK(board.whiteQueens == expected.whiteQueens);
    CHECK(board.blackQueens == expected.blackQueens);
    CHECK(board.whiteKing == expected.whiteKing);
    CHECK(board.blackKing == expected.blackKing);
    CHECK(board.isWhiteTurn == expected.isWhiteTurn);
    CHECK(board.castlelingRights == expected.castlelingRights);
    CHECK(board.enPassantSquare == expected.enPassantSquare);
    CHECK(board.half_move_count == expected.half_move_count);
    CHECK(board.full_move_count == expected.full_move_count);
}

TEST_CASE("Bitboard maps a1 to bit zero and expands empty squares") {
    BitBoard start("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    CHECK(start.whitePawns == 0x000000000000ff00ULL);
    CHECK(start.blackPawns == 0x00ff000000000000ULL);
    CHECK(start.whiteRooks == 0x81ULL);
    CHECK(start.blackKing == (1ULL << 60));

    BitBoard sparse("7k/8/8/8/4P3/8/8/K7 b - - 0 1");
    CHECK(sparse.whitePawns == (1ULL << 28));
    CHECK(sparse.whiteKing == 1ULL);
    CHECK(sparse.blackKing == (1ULL << 63));
    CHECK(sparse.blackPawns == 0ULL);
    CHECK_THROWS_AS(BitBoard("8/8/8/8/8/8/8/8P w - - 0 1"), std::invalid_argument);
}

TEST_CASE("BitBoard occupancy and starting moves") {
    BitBoard chessBoard("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    CHECK(chessBoard.occupancy(White) == 0x000000000000ffffULL);
    CHECK(chessBoard.occupancy(Black) == 0xffff000000000000ULL);
    CHECK(chessBoard.occupancy() == 0xffff00000000ffffULL);
    CHECK(chessBoard.emptySquares() == 0x0000ffffffff0000ULL);

    CHECK(chessBoard.knightMoves(White) == 0x0000000000a50000ULL);
    CHECK(chessBoard.knightMoves(Black) == 0x0000a50000000000ULL);
    CHECK(chessBoard.kingMoves(White) == 0ULL);
    CHECK(chessBoard.kingMoves(Black) == 0ULL);
    CHECK(chessBoard.pawnMoves(White) == 0x00000000ffff0000ULL);
    CHECK(chessBoard.pawnMoves(Black) == 0x0000ffff00000000ULL);

    //remove the white queen from d1
    chessBoard.whiteQueens = 0ULL;
    CHECK(chessBoard.occupancy(White) == 0xfff7ULL);
    CHECK(chessBoard.kingMoves(White) == (1ULL << 3));
}

TEST_CASE("BitBoard knight attacks and moves") {
    BitBoard chessBoard("7n/8/8/5p2/3N4/8/2P5/N7 w - - 0 1");

    //d4 knight defends c2 and can capture on f5
    uint64_t d4 = 1ULL << 27;
    uint64_t attacks = (1ULL << 10) | (1ULL << 12) | (1ULL << 17) | (1ULL << 21) |
                       (1ULL << 33) | (1ULL << 37) | (1ULL << 42) | (1ULL << 44);
    CHECK(chessBoard.knightAttacks(White, d4) == attacks);
    CHECK(chessBoard.knightMoves(White, d4) == (attacks & ~(1ULL << 10)));
    CHECK(chessBoard.knightMoves(Black, d4) == 0ULL);

    //a1 and h8 knights can't wrap around the board
    CHECK(chessBoard.knightMoves(White, 1ULL) == (1ULL << 17));
    CHECK(chessBoard.knightMoves(Black) == ((1ULL << 46) | (1ULL << 53)));
}

TEST_CASE("BitBoard sliding attacks for every blocker pattern") {
    CHECK(sliding::rookAttacks(-1, 0) == 0ULL);
    CHECK(sliding::bishopAttacks(64, 0) == 0ULL);
    for (int square = 0; square < 64; square++) {
        // Include the edge squares too, even though PEXT omits them from the index.
        uint64_t rookRay = sliding::scan(square, 0, sliding::orthogonal);
        uint64_t blockers = 0;
        do {
            CHECK(sliding::rookAttacks(square, blockers) == sliding::scan(square, blockers, sliding::orthogonal));
            blockers = (blockers - rookRay) & rookRay;
        } while (blockers);

        uint64_t bishopRay = sliding::scan(square, 0, sliding::diagonal);
        do {
            CHECK(sliding::bishopAttacks(square, blockers) == sliding::scan(square, blockers, sliding::diagonal));
            blockers = (blockers - bishopRay) & bishopRay;
        } while (blockers);
    }
}

TEST_CASE("BitBoard rook attacks and moves") {
    BitBoard chessBoard("7k/8/8/8/p7/8/8/R2N3R w - - 0 1");
    //a1 rook defends d1 and can capture on a4
    uint64_t attacks = (1ULL << 1) | (1ULL << 2) | (1ULL << 3) |
                       (1ULL << 8) | (1ULL << 16) | (1ULL << 24);
    CHECK(chessBoard.rookAttacks(White, 1ULL) == attacks);
    CHECK(chessBoard.rookMoves(White, 1ULL) == (attacks & ~(1ULL << 3)));
    CHECK(chessBoard.rookMoves(Black) == 0ULL);
    //h1 rook attacks the black king but can't capture it
    CHECK((chessBoard.rookAttacks(White) & chessBoard.blackKing) != 0ULL);
    CHECK((chessBoard.rookMoves(White) & chessBoard.blackKing) == 0ULL);
}

TEST_CASE("BitBoard bishop attacks and moves") {
    BitBoard chessBoard("7k/8/1P3p2/8/3B4/2p5/5P2/K7 w - - 0 1");
    //d4 bishop is blocked on b6, f6, c3 and f2
    uint64_t attacks = (1ULL << 34) | (1ULL << 41) | (1ULL << 36) | (1ULL << 45) |
                       (1ULL << 18) | (1ULL << 20) | (1ULL << 13);
    CHECK(chessBoard.bishopAttacks(White) == attacks);
    CHECK(chessBoard.bishopMoves(White) == (attacks & ~chessBoard.whitePawns));
    CHECK(chessBoard.bishopMoves(White, 1ULL << 26) == 0ULL);
}

TEST_CASE("BitBoard queen attacks and moves") {
    BitBoard chessBoard("7k/8/3R4/4p3/3q4/8/8/1K6 b - - 0 1");
    uint64_t occupied = chessBoard.occupancy();
    uint64_t attacks = sliding::rookAttacks(27, occupied) | sliding::bishopAttacks(27, occupied);
    CHECK(chessBoard.queenAttacks(Black) == attacks);
    CHECK(chessBoard.queenMoves(Black) == (attacks & ~chessBoard.blackPawns));
    CHECK((chessBoard.queenMoves(Black) & chessBoard.whiteRooks) != 0ULL);
    CHECK((chessBoard.queenMoves(Black) & (1ULL << 51)) == 0ULL);
}

TEST_CASE("BitBoard attackers and check detection") {
    BitBoard chessBoard("3r3k/8/8/2p1pn2/8/8/1b6/3q3K w - - 0 1");
    //d4 is attacked by the queen, bishop, two pawns, knight and rook
    uint64_t attacks = (1ULL << 3) | (1ULL << 9) | (1ULL << 34) |
                       (1ULL << 36) | (1ULL << 37) | (1ULL << 59);
    CHECK(chessBoard.attackersTo(27, Black) == attacks);
    CHECK(chessBoard.isSquareAttacked(27, White) == false);
    CHECK(chessBoard.isSquareAttacked(6, White) == true);
    CHECK(chessBoard.attackersTo(-1, White) == 0ULL);
    CHECK(chessBoard.attackersTo(64, Black) == 0ULL);
    CHECK(chessBoard.checkers(White) == (1ULL << 3));
    CHECK(chessBoard.isInCheck(White) == true);
    CHECK(chessBoard.isInCheck(Black) == false);
    chessBoard.whiteRooks = 1ULL << 5;
    CHECK(chessBoard.isInCheck(White) == false);

    BitBoard chessBoard2("8/8/8/4k3/3P4/8/8/K7 b - - 0 1");
    CHECK(chessBoard2.checkers(Black) == (1ULL << 27));
    CHECK(chessBoard2.isInCheck(Black) == true);
}

TEST_CASE("BitBoard pins on a file and a diagonal") {
    BitBoard chessBoard("4r2k/8/8/8/1b6/8/3NR3/4K3 w - - 0 1");
    //the d2 knight can't move, but the e2 rook can move along the file and capture on e8
    CHECK(chessBoard.isInCheck(White) == false);
    CHECK(chessBoard.pinnedPieces(White) == ((1ULL << 11) | (1ULL << 12)));
    CHECK(chessBoard.knightMoves(White) == 0ULL);
    CHECK(chessBoard.rookMoves(White) == ((1ULL << 20) | (1ULL << 28) | (1ULL << 36) |
                                          (1ULL << 44) | (1ULL << 52) | (1ULL << 60)));

    //a second blocker between the bishop and king frees the knight
    chessBoard.whitePawns = 1ULL << 18;
    CHECK(chessBoard.pinnedPieces(White) == (1ULL << 12));
    CHECK(chessBoard.knightMoves(White) != 0ULL);

    //the bishop and queen pin each other to opposite kings
    BitBoard chessBoard2("7k/8/5q2/8/3B4/8/8/K7 w - - 0 1");
    CHECK(chessBoard2.pinnedPieces(White) == (1ULL << 27));
    CHECK(chessBoard2.pinnedPieces(Black) == (1ULL << 45));
    CHECK(chessBoard2.bishopMoves(White) == ((1ULL << 9) | (1ULL << 18) | (1ULL << 36) | (1ULL << 45)));
    CHECK(chessBoard2.queenMoves(Black) == ((1ULL << 27) | (1ULL << 36) | (1ULL << 54)));
}

TEST_CASE("BitBoard pinned pieces still defend squares against the king") {
    BitBoard chessBoard("4k3/4n3/8/8/2K5/8/8/4R3 w - - 0 1");
    CHECK(chessBoard.knightMoves(Black) == 0ULL);
    CHECK(chessBoard.attackersTo(35, Black) == (1ULL << 52));
    CHECK((chessBoard.kingMoves(White) & (1ULL << 35)) == 0ULL);
}

TEST_CASE("BitBoard blocking or capturing a sliding checker") {
    BitBoard chessBoard("4r2k/8/8/1B6/8/8/R7/4K1N1 w - - 0 1");
    //all three pieces can block on e2, and the bishop can also take the rook on e8
    CHECK(chessBoard.checkers(White) == (1ULL << 60));
    CHECK(chessBoard.rookMoves(White) == (1ULL << 12));
    CHECK(chessBoard.knightMoves(White) == (1ULL << 12));
    CHECK(chessBoard.bishopMoves(White) == ((1ULL << 12) | (1ULL << 60)));

    //c2-c4 blocks the check even though c2-c3 doesn't
    BitBoard chessBoard2("7k/8/8/8/K6r/8/2P5/8 w - - 0 1");
    CHECK(chessBoard2.pawnPushes(White) == (1ULL << 26));
}

TEST_CASE("BitBoard knight check and double check") {
    BitBoard chessBoard("k7/8/8/8/8/5n1R/6P1/4K3 w - - 0 1");
    //the knight check can't be blocked
    CHECK(chessBoard.checkers(White) == (1ULL << 21));
    CHECK(chessBoard.pawnMoves(White) == (1ULL << 21));
    CHECK(chessBoard.rookMoves(White) == (1ULL << 21));

    //add a rook on e8 and only the king can move
    chessBoard.blackRooks = 1ULL << 60;
    CHECK(chessBoard.checkers(White) == ((1ULL << 21) | (1ULL << 60)));
    CHECK(chessBoard.pawnMoves(White) == 0ULL);
    CHECK(chessBoard.rookMoves(White) == 0ULL);
    CHECK(chessBoard.kingMoves(White) == ((1ULL << 3) | (1ULL << 5) | (1ULL << 13)));
}

TEST_CASE("BitBoard king moves against sliding pieces") {
    //leaving d4 opens the line to e4
    BitBoard chessBoard("7k/8/8/8/r2K4/8/8/8 w - - 0 1");
    CHECK((chessBoard.kingMoves(White) & (1ULL << 28)) == 0ULL);
    CHECK((chessBoard.kingMoves(White) & (1ULL << 35)) != 0ULL);

    //the bishop on h7 protects the pawn on e4
    BitBoard chessBoard2("7k/7b/8/8/3Kp3/8/8/8 w - - 0 1");
    CHECK((chessBoard2.kingMoves(White) & (1ULL << 28)) == 0ULL);
    chessBoard2.blackBishops = 0ULL;
    CHECK((chessBoard2.kingMoves(White) & (1ULL << 28)) != 0ULL);

    //the queen on a1 attacks through d4 to e5
    BitBoard chessBoard3("8/8/8/8/3k4/8/8/Q6K b - - 0 1");
    CHECK((chessBoard3.kingMoves(Black) & (1ULL << 36)) == 0ULL);
}

TEST_CASE("BitBoard king attacks and moves") {
    BitBoard chessBoard("7k/8/8/8/8/8/Pn6/K7 w - - 0 1");
    CHECK(chessBoard.kingAttacks(White) == ((1ULL << 1) | (1ULL << 8) | (1ULL << 9)));
    CHECK(chessBoard.kingMoves(White) == ((1ULL << 1) | (1ULL << 9)));
    CHECK(chessBoard.kingMoves(Black) == ((1ULL << 54) | (1ULL << 55) | (1ULL << 62)));

    //from d4, the knight covers c4 and d3, the pawn covers d5 and the king covers e5
    BitBoard chessBoard2("8/8/2p2k2/8/3K4/8/1n6/8 w - - 0 1");
    CHECK(chessBoard2.kingMoves(White) == ((1ULL << 18) | (1ULL << 20) | (1ULL << 28) | (1ULL << 34)));
}

TEST_CASE("BitBoard castling rights and clear paths") {
    BitBoard chessBoard("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    uint64_t whiteCastles = (1ULL << 2) | (1ULL << 6);
    uint64_t blackCastles = (1ULL << 58) | (1ULL << 62);
    CHECK(chessBoard.castlingMoves(White) == whiteCastles);
    CHECK(chessBoard.castlingMoves(Black) == blackCastles);
    CHECK(chessBoard.kingMoves(White) == (chessBoard.kingAttacks(White) | whiteCastles));
    CHECK(chessBoard.kingMoves(Black) == (chessBoard.kingAttacks(Black) | blackCastles));
    CHECK((chessBoard.kingAttacks(White) & whiteCastles) == 0ULL);

    chessBoard.castlelingRights = "Kq";
    CHECK(chessBoard.castlingMoves(White) == (1ULL << 6));
    CHECK(chessBoard.castlingMoves(Black) == (1ULL << 58));
    chessBoard.whiteRooks = 1ULL;
    chessBoard.blackKing = 1ULL << 59;
    CHECK(chessBoard.castlingMoves(White) == 0ULL);
    CHECK(chessBoard.castlingMoves(Black) == 0ULL);

    //b1 must be empty even though the king doesn't cross it
    BitBoard chessBoard2("r2bk1nr/8/8/8/8/8/8/RN2KB1R w KQkq - 0 1");
    CHECK(chessBoard2.castlingMoves(White) == 0ULL);
    CHECK(chessBoard2.castlingMoves(Black) == 0ULL);
}

TEST_CASE("BitBoard can't castle out of, through or into check") {
    BitBoard chessBoard("4k3/4r3/8/8/8/8/8/R3K2R w KQ - 0 1");
    CHECK(chessBoard.castlingMoves(White) == 0ULL);
    //f1 attacked
    chessBoard.blackRooks = 1ULL << 61;
    CHECK(chessBoard.castlingMoves(White) == (1ULL << 2));
    //c1 attacked
    chessBoard.blackRooks = 1ULL << 58;
    CHECK(chessBoard.castlingMoves(White) == (1ULL << 6));
    //b1 can be attacked
    chessBoard.blackRooks = 1ULL << 57;
    CHECK(chessBoard.castlingMoves(White) == ((1ULL << 2) | (1ULL << 6)));

    //a white pawn on e7 attacks both of black's transit squares
    BitBoard chessBoard2("r3k2r/4P3/8/8/8/8/8/4K3 b kq - 0 1");
    CHECK(chessBoard2.isInCheck(Black) == false);
    CHECK(chessBoard2.castlingMoves(Black) == 0ULL);
}

TEST_CASE("BitBoard pawn attacks on the edge files") {
    BitBoard chessBoard("7k/p6p/8/8/8/8/P6P/K7 w - - 0 1");
    CHECK(chessBoard.pawnAttacks(White) == ((1ULL << 17) | (1ULL << 22)));
    CHECK(chessBoard.pawnAttacks(Black) == ((1ULL << 41) | (1ULL << 46)));
    CHECK(chessBoard.pawnCaptures(White) == 0ULL);
    CHECK(chessBoard.pawnCaptures(Black) == 0ULL);
}

TEST_CASE("BitBoard pawn pushes and captures") {
    BitBoard chessBoard("7k/ppp5/p2P4/1P6/1p6/P2p4/PPP5/K7 w - - 0 1");

    //a pawns are blocked on the first step, b pawns on the second
    CHECK(chessBoard.pawnPushes(White, 1ULL << 8) == 0ULL);
    CHECK(chessBoard.pawnPushes(Black, 1ULL << 48) == 0ULL);
    CHECK(chessBoard.pawnMoves(White, 1ULL << 9) == (1ULL << 17));
    CHECK(chessBoard.pawnMoves(Black, 1ULL << 49) == (1ULL << 41));

    //c pawns can advance one or two squares, or capture on the d file
    CHECK(chessBoard.pawnCaptures(White, 1ULL << 10) == (1ULL << 19));
    CHECK(chessBoard.pawnCaptures(Black, 1ULL << 50) == (1ULL << 43));
    CHECK(chessBoard.pawnMoves(White, 1ULL << 10) == ((1ULL << 18) | (1ULL << 26) | (1ULL << 19)));
    CHECK(chessBoard.pawnMoves(Black, 1ULL << 50) == ((1ULL << 42) | (1ULL << 34) | (1ULL << 43)));

    //pawns off the starting rank can only push one square
    CHECK(chessBoard.pawnPushes(White, 1ULL << 16) == (1ULL << 24));
    CHECK(chessBoard.pawnPushes(Black, 1ULL << 40) == (1ULL << 32));
}

TEST_CASE("BitBoard pinned pawn pushes and captures") {
    BitBoard chessBoard("4r2k/8/8/8/8/3p4/2P1P3/4K3 w - - 0 1");
    //only the c2 pawn can capture on d3
    CHECK(chessBoard.pawnMoves(White, 1ULL << 12) == ((1ULL << 20) | (1ULL << 28)));
    CHECK(chessBoard.pawnCaptures(White, 1ULL << 12) == 0ULL);
    CHECK(chessBoard.pawnCaptures(White) == (1ULL << 19));

    //the d7 pawn can only take the bishop pinning it
    BitBoard chessBoard2("4k3/3p4/2B5/8/8/8/8/K7 b - - 0 1");
    CHECK(chessBoard2.pawnPushes(Black) == 0ULL);
    CHECK(chessBoard2.pawnCaptures(Black) == (1ULL << 42));
}

TEST_CASE("BitBoard en passant") {
    BitBoard chessBoard("7k/8/8/2PpP3/8/8/8/K7 w - d6 0 8");
    CHECK(chessBoard.pawnCaptures(White, 1ULL << 34) == (1ULL << 43));
    CHECK(chessBoard.pawnCaptures(White, 1ULL << 36) == (1ULL << 43));
    chessBoard.isWhiteTurn = false;
    CHECK(chessBoard.pawnCaptures(White) == 0ULL);

    BitBoard chessBoard2("7k/8/8/8/3Pp3/8/8/K7 b - d3 0 8");
    CHECK(chessBoard2.pawnCaptures(Black) == (1ULL << 19));
    chessBoard2.whitePawns = 0ULL;
    CHECK(chessBoard2.pawnCaptures(Black) == 0ULL);
}

TEST_CASE("BitBoard en passant can't expose the king") {
    //removing both pawns would open the rank from the rook to the king
    BitBoard chessBoard("7k/8/8/r4pPK/8/8/8/8 w - f6 0 1");
    CHECK(chessBoard.pinnedPieces(White) == 0ULL);
    CHECK(chessBoard.enPassantMoves(White) == 0ULL);
    CHECK(chessBoard.pawnCaptures(White) == 0ULL);
    BitBoard chessBoard2("8/8/8/8/R4Ppk/8/8/7K b - f3 0 1");
    CHECK(chessBoard2.enPassantMoves(Black) == 0ULL);
    CHECK(chessBoard2.pawnMoves(Black) == (1ULL << 22));

    //only the c5 pawn can take on d6 because the e5 pawn is pinned
    BitBoard chessBoard3("4r2k/8/8/2PpP3/8/8/8/4K3 w - d6 0 1");
    CHECK(chessBoard3.enPassantMoves(White, 1ULL << 36) == 0ULL);
    CHECK(chessBoard3.enPassantMoves(White, 1ULL << 34) == (1ULL << 43));
    CHECK(chessBoard3.pawnCaptures(White) == (1ULL << 43));
}

TEST_CASE("BitBoard en passant captures a checking pawn") {
    BitBoard chessBoard("7k/8/8/3pP3/4K3/8/8/8 w - d6 0 1");
    CHECK(chessBoard.checkers(White) == (1ULL << 35));
    CHECK(chessBoard.pawnMoves(White) == (1ULL << 43));
    CHECK(chessBoard.blackPawns == (1ULL << 35));
    CHECK(chessBoard.whitePawns == (1ULL << 36));
    CHECK(chessBoard.enPassantSquare == 43);

    BitBoard chessBoard2("8/8/8/4k3/3Pp3/8/8/7K b - d3 0 1");
    CHECK(chessBoard2.checkers(Black) == (1ULL << 27));
    CHECK(chessBoard2.pawnMoves(Black) == (1ULL << 19));
}

TEST_CASE("BitBoard pawn promotion squares") {
    BitBoard chessBoard("1r5k/P7/8/8/8/8/7p/K5R1 w - - 0 1");
    CHECK(chessBoard.pawnMoves(White) == ((1ULL << 56) | (1ULL << 57)));
    CHECK(chessBoard.pawnMoves(Black) == ((1ULL << 6) | (1ULL << 7)));

    std::string a8, b8, g1, h1;
    for (auto move : chessBoard.promotionMoves(White)) {
        CHECK(move.from == 48);
        if (move.to == 56) a8 += move.piece;
        if (move.to == 57) b8 += move.piece;
    }
    for (auto move : chessBoard.promotionMoves(Black)) {
        CHECK(move.from == 15);
        if (move.to == 6) g1 += move.piece;
        if (move.to == 7) h1 += move.piece;
    }
    CHECK(a8 == "QRBN");
    CHECK(b8 == "QRBN");
    CHECK(g1 == "QRBN");
    CHECK(h1 == "QRBN");
}

TEST_CASE("BitBoard promotions respect pins and check evasion") {
    //both a7 and c7 can promote by capturing the checking rook on b8
    BitBoard chessBoard("1r5k/P1P5/8/8/8/8/8/1K6 w - - 0 1");
    CHECK(chessBoard.pawnMoves(White) == (1ULL << 57));
    CHECK(chessBoard.promotionMoves(White).size() == 8);
    CHECK(chessBoard.promotionMoves(White, 1ULL << 48).size() == 4);
    CHECK(chessBoard.promotionMoves(White, 1ULL << 50).size() == 4);
    CHECK(chessBoard.promotionMoves(Black).empty() == true);

    //a7 can't capture the knight on b8 and expose its king
    BitBoard chessBoard2("rn5k/P7/8/8/8/8/8/K7 w - - 0 1");
    CHECK(chessBoard2.pawnMoves(White) == 0ULL);
    CHECK(chessBoard2.promotionMoves(White).empty() == true);
}

TEST_CASE("BitBoard FEN") {
    BitBoard chessBoard("r3k2r/8/8/8/3pP3/8/8/R3K2R b Kq e3 0 17");
    CHECK(chessBoard.isWhiteTurn == false);
    CHECK(chessBoard.castlelingRights == "Kq");
    CHECK(chessBoard.enPassantSquare == 20);
    CHECK(chessBoard.half_move_count == 0);
    CHECK(chessBoard.full_move_count == 17);

    BitBoard chessBoard2("7k/8/8/8/8/8/8/K7 w - - 12 23");
    CHECK(chessBoard2.isWhiteTurn == true);
    CHECK(chessBoard2.castlelingRights == "");
    CHECK(chessBoard2.enPassantSquare == -1);
    CHECK(chessBoard2.half_move_count == 12);
    CHECK(chessBoard2.full_move_count == 23);

    //white has no kingside rook
    CHECK_THROWS_AS(BitBoard("r3k2r/8/8/8/8/8/8/R3K3 w K - 0 1"), std::invalid_argument);
}

TEST_CASE("BitBoard make and unmake a double push and a quiet reply") {
    BitBoard chessBoard("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    const BitBoard start = chessBoard;
    auto e4 = chessBoard.makeMove({12, 28});
    const BitBoard afterE4("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    checkPosition(chessBoard, afterE4);

    //g8-f6 clears the en passant target and advances both counters
    auto nf6 = chessBoard.makeMove({62, 45});
    checkPosition(chessBoard, BitBoard("rnbqkb1r/pppppppp/5n2/8/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 1 2"));
    chessBoard.unmakeMove(nf6);
    checkPosition(chessBoard, afterE4);
    chessBoard.unmakeMove(e4);
    checkPosition(chessBoard, start);
}

TEST_CASE("BitBoard make and unmake both castles") {
    BitBoard chessBoard("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 7 23");
    const BitBoard start = chessBoard;
    auto whiteCastle = chessBoard.makeMove({4, 6});
    const BitBoard afterWhite("r3k2r/8/8/8/8/8/8/R4RK1 b kq - 8 23");
    checkPosition(chessBoard, afterWhite);

    auto blackCastle = chessBoard.makeMove({60, 58});
    checkPosition(chessBoard, BitBoard("2kr3r/8/8/8/8/8/8/R4RK1 w - - 9 24"));
    chessBoard.unmakeMove(blackCastle);
    checkPosition(chessBoard, afterWhite);
    chessBoard.unmakeMove(whiteCastle);
    checkPosition(chessBoard, start);
}

TEST_CASE("BitBoard moving and capturing home rooks removes both castling rights on that file") {
    BitBoard chessBoard("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 9 8");
    const BitBoard start = chessBoard;
    auto capture = chessBoard.makeMove({0, 56});
    const BitBoard afterCapture("R3k2r/8/8/8/8/8/8/4K2R b Kk - 0 8");
    checkPosition(chessBoard, afterCapture);
    CHECK(chessBoard.isInCheck(Black) == true);

    //an ordinary king move also loses the remaining right
    auto kingMove = chessBoard.makeMove({60, 51});
    checkPosition(chessBoard, BitBoard("R6r/3k4/8/8/8/8/8/4K2R w K - 1 9"));
    chessBoard.unmakeMove(kingMove);
    checkPosition(chessBoard, afterCapture);
    chessBoard.unmakeMove(capture);
    checkPosition(chessBoard, start);
}

TEST_CASE("BitBoard make and unmake en passant for both colors") {
    BitBoard chessBoard("7k/3p4/8/4P3/8/8/8/K7 b - - 9 4");
    const BitBoard start = chessBoard;
    auto d5 = chessBoard.makeMove({51, 35});
    const BitBoard afterD5("7k/8/8/3pP3/8/8/8/K7 w - d6 0 5");
    checkPosition(chessBoard, afterD5);
    auto whiteCapture = chessBoard.makeMove({36, 43});
    checkPosition(chessBoard, BitBoard("7k/8/3P4/8/8/8/8/K7 b - - 0 5"));
    chessBoard.unmakeMove(whiteCapture);
    checkPosition(chessBoard, afterD5);
    chessBoard.unmakeMove(d5);
    checkPosition(chessBoard, start);

    BitBoard chessBoard2("7k/8/8/8/3Pp3/8/8/K7 b - d3 0 12");
    const BitBoard beforeCapture = chessBoard2;
    auto blackCapture = chessBoard2.makeMove({28, 19});
    checkPosition(chessBoard2, BitBoard("7k/8/8/8/8/3p4/8/K7 w - - 0 13"));
    chessBoard2.unmakeMove(blackCapture);
    checkPosition(chessBoard2, beforeCapture);
}

TEST_CASE("BitBoard make and unmake promotions with and without capture") {
    BitBoard chessBoard("r3k3/1P6/8/8/8/8/8/4K3 w q - 18 23");
    const BitBoard start = chessBoard;
    for (char piece : {'Q', 'R', 'B', 'N'}) {
        //b7xa8 also removes black's queenside castling right
        auto promotion = chessBoard.makeMove({49, 56, piece});
        checkPosition(chessBoard, BitBoard(std::string(1, piece) + "3k3/8/8/8/8/8/8/4K3 b - - 0 23"));
        chessBoard.unmakeMove(promotion);
        checkPosition(chessBoard, start);
    }

    BitBoard chessBoard2("7k/8/8/8/8/8/p7/4K3 b - - 1 12");
    const BitBoard beforePromotion = chessBoard2;
    auto blackPromotion = chessBoard2.makeMove({8, 0, 'N'});
    checkPosition(chessBoard2, BitBoard("7k/8/8/8/8/8/8/n3K3 w - - 0 13"));
    chessBoard2.unmakeMove(blackPromotion);
    checkPosition(chessBoard2, beforePromotion);
}

TEST_CASE("BitBoard rejects illegal moves without changing the position") {
    BitBoard chessBoard("4r2k/P7/8/8/8/8/4R3/4K3 w - - 3 15");
    const BitBoard start = chessBoard;
    CHECK_THROWS_AS(chessBoard.makeMove({-1, 4}), std::invalid_argument);
    CHECK_THROWS_AS(chessBoard.makeMove({4, 64}), std::invalid_argument);
    CHECK_THROWS_AS(chessBoard.makeMove({60, 52}), std::invalid_argument);
    CHECK_THROWS_AS(chessBoard.makeMove({12, 13}), std::invalid_argument);
    CHECK_THROWS_AS(chessBoard.makeMove({12, 20, 'Q'}), std::invalid_argument);
    CHECK_THROWS_AS(chessBoard.makeMove({48, 56}), std::invalid_argument);
    CHECK_THROWS_AS(chessBoard.makeMove({48, 56, 'K'}), std::invalid_argument);
    checkPosition(chessBoard, start);
}

TEST_CASE("BitBoard checkmate and stalemate take precedence over the move clock") {
    BitBoard chessBoard("7k/8/5KQ1/8/8/8/8/8 w - - 99 50");
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);

    //Qg7 is mate, while Qf7 takes away every escape without giving check
    auto mate = chessBoard.makeMove({46, 54});
    CHECK(chessBoard.half_move_count == 100);
    CHECK(chessBoard.hasLegalMoves() == false);
    CHECK(chessBoard.isInCheck(Black) == true);
    CHECK(chessBoard.getGameResult() == GameResult::WhiteWinsCheckmate);
    chessBoard.unmakeMove(mate);
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);

    auto stalemate = chessBoard.makeMove({46, 53});
    CHECK(chessBoard.hasLegalMoves() == false);
    CHECK(chessBoard.isInCheck(Black) == false);
    CHECK(chessBoard.getGameResult() == GameResult::Stalemate);
    chessBoard.unmakeMove(stalemate);
    CHECK(chessBoard.hasLegalMoves() == true);

    BitBoard chessBoard2("8/8/8/8/8/5k2/6q1/7K w - - 0 1");
    CHECK(chessBoard2.getGameResult() == GameResult::BlackWinsCheckmate);

    BitBoard chessBoard3("7k/8/5K1Q/8/8/8/8/8 b - - 0 1");
    CHECK(chessBoard3.isInCheck(Black) == true);
    CHECK(chessBoard3.hasLegalMoves() == true);
    CHECK(chessBoard3.getGameResult() == GameResult::Ongoing);
}

TEST_CASE("BitBoard en passant can be the only legal move preventing stalemate") {
    BitBoard chessBoard("8/8/4p3/3pP3/8/1b6/2k5/K7 w - d6 0 20");
    CHECK(chessBoard.kingMoves(White) == 0);
    CHECK(chessBoard.pawnMoves(White) == (1ULL << 43));
    CHECK(chessBoard.hasLegalMoves() == true);
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);
    chessBoard.enPassantSquare = -1;
    CHECK(chessBoard.getGameResult() == GameResult::Stalemate);
}

TEST_CASE("BitBoard promotion choice decides the result") {
    BitBoard chessBoard("7k/5P2/6K1/8/8/8/8/8 w - - 0 1");
    auto queen = chessBoard.makeMove({53, 61, 'Q'});
    CHECK(chessBoard.getGameResult() == GameResult::WhiteWinsCheckmate);
    chessBoard.unmakeMove(queen);
    auto knight = chessBoard.makeMove({53, 61, 'N'});
    CHECK(chessBoard.getGameResult() == GameResult::InsufficientMaterial);
    chessBoard.unmakeMove(knight);
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);
}

TEST_CASE("BitBoard insufficient material") {
    BitBoard chessBoard("7k/8/8/8/8/8/8/K7 w - - 0 1");
    CHECK(chessBoard.getGameResult() == GameResult::InsufficientMaterial);
    chessBoard.whiteKnights = 1ULL << 1;
    CHECK(chessBoard.isInsufficientMaterial() == true);
    //two knights can give mate even though they can't force it
    chessBoard.whiteKnights |= 1ULL << 6;
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);
    chessBoard.whiteKnights = 1ULL << 1;
    chessBoard.blackKnights = 1ULL << 62;
    CHECK(chessBoard.isInsufficientMaterial() == false);

    BitBoard chessBoard2("7k/8/8/8/8/8/8/K1B5 w - - 0 1");
    CHECK(chessBoard2.isInsufficientMaterial() == true);
    //c1, e3 and g5 are all dark squares
    chessBoard2.whiteBishops |= 1ULL << 20;
    chessBoard2.blackBishops = 1ULL << 38;
    CHECK(chessBoard2.getGameResult() == GameResult::InsufficientMaterial);
    chessBoard2.blackBishops = 1ULL << 37;
    CHECK(chessBoard2.isInsufficientMaterial() == false);
    chessBoard2.blackBishops = 0;
    chessBoard2.whiteKnights = 1ULL << 1;
    CHECK(chessBoard2.isInsufficientMaterial() == false);
}

TEST_CASE("BitBoard fifty-move rule and clock resets") {
    BitBoard chessBoard("7k/8/8/8/8/1n6/P7/1R2K3 w - - 99 71");
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);
    auto quiet = chessBoard.makeMove({1, 2});
    CHECK(chessBoard.getGameResult() == GameResult::FiftyMoveRule);
    chessBoard.unmakeMove(quiet);
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);
    auto capture = chessBoard.makeMove({1, 17});
    CHECK(chessBoard.half_move_count == 0);
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);
    chessBoard.unmakeMove(capture);
    chessBoard.makeMove({8, 16});
    CHECK(chessBoard.half_move_count == 0);
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);
}

static BitBoard::Undo knightCycle(BitBoard& chessBoard) {
    chessBoard.makeMove({6, 21});
    chessBoard.makeMove({62, 45});
    chessBoard.makeMove({21, 6});
    return chessBoard.makeMove({45, 62});
}

TEST_CASE("BitBoard threefold repetition counts the initial position and undoes branches") {
    BitBoard chessBoard("4k1n1/8/8/8/8/8/8/4K1N1 w - - 12 32");
    knightCycle(chessBoard);
    CHECK(chessBoard.isThreefoldRepetition() == false);
    auto last = knightCycle(chessBoard);
    CHECK(chessBoard.getGameResult() == GameResult::ThreefoldRepetition);
    chessBoard.unmakeMove(last);
    CHECK(chessBoard.getGameResult() == GameResult::Ongoing);
    auto alternate = chessBoard.makeMove({45, 39});
    CHECK(chessBoard.isThreefoldRepetition() == false);
    chessBoard.unmakeMove(alternate);
    chessBoard.makeMove({45, 62});
    CHECK(chessBoard.isThreefoldRepetition() == true);
}

TEST_CASE("BitBoard repetition distinguishes lost castling rights") {
    BitBoard chessBoard("4k1n1/8/8/8/8/8/8/4K2R w K - 0 1");
    for (int i = 1; i <= 3; ++i) {
        chessBoard.makeMove({7, 15});
        chessBoard.makeMove({62, 45});
        chessBoard.makeMove({15, 7});
        chessBoard.makeMove({45, 62});
        CHECK(chessBoard.isThreefoldRepetition() == (i == 3));
    }
}

TEST_CASE("BitBoard repetition only distinguishes legal en passant targets") {
    BitBoard chessBoard("4k1n1/8/8/3pP3/8/8/8/4K1N1 w - d6 0 8");
    CHECK(chessBoard.enPassantMoves(White) != 0);
    knightCycle(chessBoard);
    knightCycle(chessBoard);
    CHECK(chessBoard.isThreefoldRepetition() == false);

    //the rook pins e5, so the initial d6 target never changed the legal moves
    BitBoard pinned("k3r1n1/8/8/3pP3/8/8/8/4K1N1 w - d6 0 8");
    CHECK(pinned.enPassantMoves(White) == 0);
    knightCycle(pinned);
    knightCycle(pinned);
    CHECK(pinned.getGameResult() == GameResult::ThreefoldRepetition);
}
