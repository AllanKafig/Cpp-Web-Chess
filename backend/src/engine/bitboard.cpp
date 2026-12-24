#include "color.h"
#include "sliding.h"
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>

class BitBoard {
    public:
        uint64_t whitePawns;
        uint64_t blackPawns;
        uint64_t whiteKnights;
        uint64_t blackKnights;
        uint64_t whiteBishops;
        uint64_t blackBishops;
        uint64_t whiteRooks;
        uint64_t blackRooks;
        uint64_t whiteQueens;
        uint64_t blackQueens;
        uint64_t whiteKing;
        uint64_t blackKing;

        bool isGameOver = false;
        bool isGameDraw = false;
        bool isWhiteTurn = true;
        bool whiteKingisCheckmated = false;
        bool blackKingisCheckmated = false;
        bool isStalemate = false;
        int half_move_count = 0;
        int full_move_count = 1;
        std::string castlelingRights = "";
        int enPassantSquare = -1;


        BitBoard() {
            whitePawns = 0ULL;
            blackPawns = 0ULL;
            whiteKnights = 0ULL;
            blackKnights = 0ULL;
            whiteBishops = 0ULL;
            blackBishops = 0ULL;
            whiteRooks = 0ULL;
            blackRooks = 0ULL;
            whiteQueens = 0ULL;
            blackQueens = 0ULL;
            whiteKing = 0ULL;
            blackKing = 0ULL;
        }

        BitBoard(const std::string& fen) : BitBoard() {
            std::stringstream ss(fen);
            std::string placement, turn, target, halfmove, fullmove, extra;
            if (!(ss >> placement >> turn >> castlelingRights >> target >> halfmove >> fullmove) || ss >> extra) {
                throw std::invalid_argument("Invalid FEN fields");
            }
            if (turn != "w" && turn != "b") throw std::invalid_argument("Invalid FEN turn");
            isWhiteTurn = turn == "w";

            if (halfmove.find_first_not_of("0123456789") != std::string::npos ||
                fullmove.find_first_not_of("0123456789") != std::string::npos ||
                !(std::istringstream(halfmove) >> half_move_count) ||
                !(std::istringstream(fullmove) >> full_move_count) || full_move_count < 1) {
                throw std::invalid_argument("Invalid FEN move counters");
            }

            if (target != "-") {
                if (target.size() != 2 || target[0] < 'a' || target[0] > 'h' ||
                    target[1] != (isWhiteTurn ? '6' : '3')) {
                    throw std::invalid_argument("Invalid FEN en passant square");
                }
                enPassantSquare = (target[1] - '1') * 8 + (target[0] - 'a');
            }

            std::stringstream ranks(placement);
            // FEN starts at rank 8. Bit zero is a1.
            for (int row = 7; row >= 0; --row) {
                std::string rank;
                std::getline(ranks, rank, '/');
                int col = 0;
                for (char piece : rank) {
                    if (piece >= '1' && piece <= '8') {
                        col += piece - '0';
                        continue;
                    }
                    if (col >= 8) throw std::invalid_argument("FEN rank too wide");
                    uint64_t bit = 1ULL << (row * 8 + col++);
                    switch (piece) {
                        case 'P':
                            whitePawns |= bit;
                            break;
                        case 'p':
                            blackPawns |= bit;
                            break;
                        case 'N':
                            whiteKnights |= bit;
                            break;
                        case 'n':
                            blackKnights |= bit;
                            break;
                        case 'B':
                            whiteBishops |= bit;
                            break;
                        case 'b':
                            blackBishops |= bit;
                            break;
                        case 'R':
                            whiteRooks |= bit;
                            break;
                        case 'r':
                            blackRooks |= bit;
                            break;
                        case 'Q':
                            whiteQueens |= bit;
                            break;
                        case 'q':
                            blackQueens |= bit;
                            break;
                        case 'K':
                            whiteKing |= bit;
                            break;
                        case 'k':
                            blackKing |= bit;
                            break;
                        default:
                            throw std::invalid_argument("Unknown FEN piece");
                    }
                }
                if (col != 8) throw std::invalid_argument("Invalid FEN rank");
            }
            if (!ranks.eof()) throw std::invalid_argument("Too many FEN ranks");

            if (castlelingRights == "-") castlelingRights.clear();
            const std::string validRights = "KQkq";
            for (std::size_t i = 0; i < castlelingRights.size(); i++) {
                char right = castlelingRights[i];
                if (castlelingRights.find(right) != i || validRights.find(right) == std::string::npos) {
                    throw std::invalid_argument("Invalid FEN castling rights");
                }
                const bool white = right == 'K' || right == 'Q';
                const int home = white ? 0 : 56;
                const int rook = home + ((right == 'K' || right == 'k') ? 7 : 0);
                const uint64_t kingMask = white ? whiteKing : blackKing;
                const uint64_t rookMask = white ? whiteRooks : blackRooks;
                if (!(kingMask & (1ULL << (home + 4))) || !(rookMask & (1ULL << rook))) {
                    throw std::invalid_argument("Missing castling king or rook");
                }
            }
        }

        // Derive occupancy from the piece masks so edits to a position are visible immediately.
        uint64_t occupancy(Color side) const {
            if (side == White) {
                return whitePawns | whiteKnights | whiteBishops | whiteRooks | whiteQueens | whiteKing;
            }
            if (side == Black) {
                return blackPawns | blackKnights | blackBishops | blackRooks | blackQueens | blackKing;
            }
            return 0ULL;
        }

        uint64_t occupancy() const {
            return occupancy(White) | occupancy(Black);
        }

        uint64_t emptySquares() const {
            return ~occupancy();
        }

        // Sources is a bit mask. Leave it out for all pieces of this type and color.
        // Attacks include defended friendly pieces and empty squares.
        uint64_t knightAttacks(Color side, uint64_t sources = ~0ULL) const {
            uint64_t knights = byColor(side, whiteKnights, blackKnights) & sources;
            uint64_t oneFile = east(knights) | west(knights);
            uint64_t twoFiles = east(east(knights)) | west(west(knights));
            return (oneFile << 16) | (oneFile >> 16) | (twoFiles << 8) | (twoFiles >> 8);
        }

        uint64_t kingAttacks(Color side) const {
            uint64_t king = byColor(side, whiteKing, blackKing);
            uint64_t adjacent = east(king) | west(king);
            uint64_t row = adjacent | king;
            return adjacent | (row << 8) | (row >> 8);
        }

        uint64_t pawnAttacks(Color side, uint64_t sources = ~0ULL) const {
            uint64_t pawns = byColor(side, whitePawns, blackPawns) & sources;
            return forward(east(pawns) | west(pawns), side);
        }

        uint64_t rookAttacks(Color side, uint64_t sources = ~0ULL) const {
            uint64_t rooks = byColor(side, whiteRooks, blackRooks) & sources;
            return sliding::fromMask(rooks, occupancy(), sliding::rookAttacks);
        }

        uint64_t bishopAttacks(Color side, uint64_t sources = ~0ULL) const {
            uint64_t bishops = byColor(side, whiteBishops, blackBishops) & sources;
            return sliding::fromMask(bishops, occupancy(), sliding::bishopAttacks);
        }

        uint64_t queenAttacks(Color side, uint64_t sources = ~0ULL) const {
            uint64_t queens = byColor(side, whiteQueens, blackQueens) & sources;
            return sliding::fromMask(queens, occupancy(), sliding::queenAttacks);
        }

        // Pseudo-legal destinations. Pins and check evasion still need a legality pass.
        uint64_t rookMoves(Color side, uint64_t sources = ~0ULL) const {
            return rookAttacks(side, sources) & ~(occupancy(side) | whiteKing | blackKing);
        }

        uint64_t bishopMoves(Color side, uint64_t sources = ~0ULL) const {
            return bishopAttacks(side, sources) & ~(occupancy(side) | whiteKing | blackKing);
        }

        uint64_t queenMoves(Color side, uint64_t sources = ~0ULL) const {
            return queenAttacks(side, sources) & ~(occupancy(side) | whiteKing | blackKing);
        }

        uint64_t knightMoves(Color side, uint64_t sources = ~0ULL) const {
            return knightAttacks(side, sources) & ~(occupancy(side) | whiteKing | blackKing);
        }

        // One-square moves only. Remove the king so it cannot shield its destination.
        uint64_t kingMoves(Color side) const {
            Color enemy = side == White ? Black : White;
            uint64_t occupied = occupancy() & ~byColor(side, whiteKing, blackKing);
            uint64_t queens = byColor(enemy, whiteQueens, blackQueens);
            uint64_t rooks = byColor(enemy, whiteRooks, blackRooks);
            uint64_t bishops = byColor(enemy, whiteBishops, blackBishops);
            uint64_t danger = kingAttacks(enemy) | knightAttacks(enemy) | pawnAttacks(enemy);
            danger |= sliding::fromMask(rooks | queens, occupied, sliding::rookAttacks);
            danger |= sliding::fromMask(bishops | queens, occupied, sliding::bishopAttacks);
            return kingAttacks(side) & ~(occupancy(side) | whiteKing | blackKing | danger);
        }

        uint64_t pawnPushes(Color side, uint64_t sources = ~0ULL) const {
            uint64_t pawns = byColor(side, whitePawns, blackPawns) & sources;
            uint64_t empty = emptySquares();
            uint64_t single = forward(pawns, side) & empty;
            // A double push must first land on an empty square on rank 3 or 6.
            uint64_t intermediate = single & (side == White ? rank3 : rank6);
            return single | (forward(intermediate, side) & empty);
        }

        uint64_t pawnCaptures(Color side, uint64_t sources = ~0ULL) const {
            Color enemy = side == White ? Black : White;
            uint64_t targets = occupancy(enemy) & ~(whiteKing | blackKing);

            // The en passant target must be empty, with an enemy pawn directly behind it.
            if (isWhiteTurn == (side == White) && enPassantSquare >= 0 && enPassantSquare < 64) {
                uint64_t target = 1ULL << enPassantSquare;
                uint64_t enemyPawns = byColor(enemy, whitePawns, blackPawns);
                targets |= target & (side == White ? rank6 : rank3) & emptySquares() & forward(enemyPawns, side);
            }
            return pawnAttacks(side, sources) & targets;
        }

        // Promotion destinations are included once. Piece choice happens when making a move.
        uint64_t pawnMoves(Color side, uint64_t sources = ~0ULL) const {
            return pawnPushes(side, sources) | pawnCaptures(side, sources);
        }

    private:
        static constexpr uint64_t fileA = 0x0101010101010101ULL;
        static constexpr uint64_t fileH = 0x8080808080808080ULL;
        static constexpr uint64_t rank3 = 0x0000000000ff0000ULL;
        static constexpr uint64_t rank6 = 0x0000ff0000000000ULL;

        static uint64_t byColor(Color side, uint64_t white, uint64_t black) {
            if (side == White) return white;
            if (side == Black) return black;
            return 0ULL;
        }

        // Mask before shifting so a move across the board edge cannot wrap to the next rank.
        static uint64_t east(uint64_t squares) {
            return (squares & ~fileH) << 1;
        }

        static uint64_t west(uint64_t squares) {
            return (squares & ~fileA) >> 1;
        }

        static uint64_t forward(uint64_t squares, Color side) {
            return side == White ? squares << 8 : squares >> 8;
        }
};
