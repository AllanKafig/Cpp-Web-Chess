#include "sliding.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#ifndef CHESS_COLOR_DEFINED
#define CHESS_COLOR_DEFINED
enum Color { White, Black, None };
#endif

enum class GameResult {
    Ongoing,
    WhiteWinsCheckmate,
    BlackWinsCheckmate,
    Stalemate,
    InsufficientMaterial,
    ThreefoldRepetition,
    FiftyMoveRule
};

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

        bool isWhiteTurn = true;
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
        // Attacks include defended friendly pieces, even when the attacker is pinned.
        uint64_t knightAttacks(Color side, uint64_t sources = ~0ULL) const {
            return knightTargets(byColor(side, whiteKnights, blackKnights) & sources);
        }

        uint64_t kingAttacks(Color side) const {
            return kingTargets(byColor(side, whiteKing, blackKing));
        }

        uint64_t pawnAttacks(Color side, uint64_t sources = ~0ULL) const {
            return pawnTargets(byColor(side, whitePawns, blackPawns) & sources, side);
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

        // Return the source squares of all pieces of the given color attacking square.
        uint64_t attackersTo(int square, Color side) const {
            return attackersTo(square, side, occupancy());
        }

        bool isSquareAttacked(int square, Color side) const {
            return attackersTo(square, side) != 0ULL;
        }

        uint64_t checkers(Color side) const {
            uint64_t king = byColor(side, whiteKing, blackKing);
            return king ? attackersTo(sliding::firstSquare(king), opposite(side)) : 0ULL;
        }

        bool isInCheck(Color side) const {
            return checkers(side) != 0ULL;
        }

        uint64_t pinnedPieces(Color side) const {
            return kingSafety(side).pinned;
        }

        uint64_t rookMoves(Color side, uint64_t sources = ~0ULL) const {
            return regularMoves(side, 'R', sources, kingSafety(side));
        }

        uint64_t bishopMoves(Color side, uint64_t sources = ~0ULL) const {
            return regularMoves(side, 'B', sources, kingSafety(side));
        }

        uint64_t queenMoves(Color side, uint64_t sources = ~0ULL) const {
            return regularMoves(side, 'Q', sources, kingSafety(side));
        }

        uint64_t knightMoves(Color side, uint64_t sources = ~0ULL) const {
            return regularMoves(side, 'N', sources, kingSafety(side));
        }

        uint64_t kingMoves(Color side) const {
            uint64_t danger = kingDanger(side);
            uint64_t steps = kingAttacks(side) & ~(occupancy(side) | whiteKing | blackKing | danger);
            return steps | castlingMoves(side, danger);
        }

        uint64_t castlingMoves(Color side) const {
            return castlingMoves(side, kingDanger(side));
        }

        uint64_t pawnPushes(Color side, uint64_t sources = ~0ULL) const {
            return regularMoves(side, 'P', sources, kingSafety(side)) & emptySquares();
        }

        uint64_t pawnCaptures(Color side, uint64_t sources = ~0ULL) const {
            uint64_t captures = regularMoves(side, 'P', sources, kingSafety(side)) & occupancy(opposite(side));
            return captures | enPassantMoves(side, sources);
        }

        uint64_t enPassantMoves(Color side, uint64_t sources = ~0ULL) const {
            if (enPassantSquare < 0 || enPassantSquare >= 64 || isWhiteTurn != (side == White)) return 0ULL;
            uint64_t target = 1ULL << enPassantSquare;
            if (!(target & (side == White ? rank6 : rank3) & emptySquares())) return 0ULL;

            Color enemy = opposite(side);
            uint64_t captured = forward(target, enemy);
            if (!(captured & byColor(enemy, whitePawns, blackPawns))) return 0ULL;

            // The captured pawn can be the checker. Removing both pawns can also expose a slider.
            uint64_t king = byColor(side, whiteKing, blackKing);
            uint64_t pawns = pawnTargets(target, enemy) & byColor(side, whitePawns, blackPawns) & sources;
            while (pawns) {
                uint64_t source = 1ULL << sliding::firstSquare(pawns);
                uint64_t occupied = (occupancy() & ~(source | captured)) | target;
                if (!king || !attackersTo(sliding::firstSquare(king), enemy, occupied)) return target;
                pawns &= pawns - 1;
            }
            return 0ULL;
        }

        uint64_t pawnMoves(Color side, uint64_t sources = ~0ULL) const {
            return destinations(side, 'P', sources, kingSafety(side));
        }

        struct Promotion {
            int from;
            int to;
            char piece;
        };

        // The destination mask alone cannot distinguish underpromotions or two pawns
        // capturing on the same promotion square.
        std::vector<Promotion> promotionMoves(Color side, uint64_t sources = ~0ULL) const {
            std::vector<Promotion> moves;
            uint64_t pawns = byColor(side, whitePawns, blackPawns) & sources & (side == White ? rank7 : rank2);
            while (pawns) {
                int from = sliding::firstSquare(pawns);
                uint64_t targets = pawnMoves(side, 1ULL << from);
                while (targets) {
                    int to = sliding::firstSquare(targets);
                    for (char piece : promotionPieces) moves.push_back({from, to, piece});
                    targets &= targets - 1;
                }
                pawns &= pawns - 1;
            }
            return moves;
        }

        struct Move {
            int from;
            int to;
            char promotion = '\0';
        };

        struct Undo {
            Move move;
            Color side;
            char piece;
            char captured;
            int captureSquare;
            int enPassantSquare;
            int halfMoveCount;
            int fullMoveCount;
            std::string castlingRights;
            bool recordedHistory;
        };

        // Stop at the first legal destination without building a move list.
        bool hasLegalMoves() const {
            Color side = isWhiteTurn ? White : Black;
            const KingSafety safety = kingSafety(side);
            uint64_t sources = occupancy(side);
            while (sources) {
                int from = sliding::firstSquare(sources);
                if (destinations(side, pieceAt(side, from), 1ULL << from, safety)) return true;
                sources &= sources - 1;
            }
            return false;
        }

        bool isInsufficientMaterial() const {
            if (whitePawns | blackPawns | whiteRooks | blackRooks | whiteQueens | blackQueens) return false;
            uint64_t knights = whiteKnights | blackKnights;
            uint64_t bishops = whiteBishops | blackBishops;
            if (knights) return !bishops && !(knights & (knights - 1));

            // Bare kings, or every bishop on the same color, including promoted bishops.
            constexpr uint64_t darkSquares = 0xaa55aa55aa55aa55ULL;
            return !(bishops & darkSquares) || !(bishops & ~darkSquares);
        }

        bool isThreefoldRepetition() const {
            // A pawn move or capture prevents a match with any earlier position.
            const size_t limit = std::min(history.size(), static_cast<size_t>(half_move_count));
            if (limit < 4) return false;
            const auto current = repetitionPosition();
            int occurrences = 1;
            for (size_t back = 2; back <= limit; back += 2) {
                if (history[history.size() - back] == current && ++occurrences == 3) return true;
            }
            return false;
        }

        GameResult getGameResult() const {
            Color side = isWhiteTurn ? White : Black;
            if (!hasLegalMoves()) {
                if (!isInCheck(side)) return GameResult::Stalemate;
                return side == White ? GameResult::BlackWinsCheckmate : GameResult::WhiteWinsCheckmate;
            }
            if (isInsufficientMaterial()) return GameResult::InsufficientMaterial;
            // As in Board, automatically claim these draws for the side to move.
            if (isThreefoldRepetition()) return GameResult::ThreefoldRepetition;
            if (half_move_count >= 100) return GameResult::FiftyMoveRule;
            return GameResult::Ongoing;
        }

        // Keep each source separate, even if two pieces can reach the same square.
        std::vector<Move> getLegalMoves() const {
            Color side = isWhiteTurn ? White : Black;
            // Every source in this position shares the same pins and check evasion mask.
            const KingSafety safety = kingSafety(side);
            std::vector<Move> moves;
            moves.reserve(48);
            uint64_t sources = occupancy(side);
            while (sources) {
                int from = sliding::firstSquare(sources);
                char piece = pieceAt(side, from);
                uint64_t targets = destinations(side, piece, 1ULL << from, safety);
                while (targets) {
                    int to = sliding::firstSquare(targets);
                    if (isPromotion(piece, to)) {
                        for (char choice : promotionPieces) moves.push_back({from, to, choice});
                    } else {
                        moves.push_back({from, to});
                    }
                    targets &= targets - 1;
                }
                sources &= sources - 1;
            }
            return moves;
        }

        Undo makeMove(Move move) {
            return makeMove(move, true);
        }

        // Undo records belong to this position and must be used in reverse move order.
        void unmakeMove(const Undo& undo) {
            togglePieces(undo);
            isWhiteTurn = undo.side == White;
            castlelingRights = undo.castlingRights;
            enPassantSquare = undo.enPassantSquare;
            half_move_count = undo.halfMoveCount;
            full_move_count = undo.fullMoveCount;
            if (undo.recordedHistory) history.pop_back();
        }

    private:
        friend class BitBoardEngine;

        // Exact position identity. The clocks and the spelling order of FEN rights are irrelevant.
        using RepetitionPosition = std::tuple<std::array<uint64_t, 12>, Color, std::array<bool, 4>, uint64_t>;
        std::vector<RepetitionPosition> history;

        RepetitionPosition repetitionPosition() const {
            Color side = isWhiteTurn ? White : Black;
            auto hasRight = [&](char right) { return castlelingRights.find(right) != std::string::npos; };
            return {{whitePawns, blackPawns, whiteKnights, blackKnights, whiteBishops, blackBishops,
                     whiteRooks, blackRooks, whiteQueens, blackQueens, whiteKing, blackKing},
                    side, {hasRight('K'), hasRight('Q'), hasRight('k'), hasRight('q')},
                    enPassantMoves(side)};
        }

        Undo makeMove(Move move, bool recordHistory) {
            if (move.from < 0 || move.from >= 64 || move.to < 0 || move.to >= 64) {
                throw std::invalid_argument("Invalid move square");
            }
            Color side = isWhiteTurn ? White : Black;
            Color enemy = opposite(side);
            char piece = pieceAt(side, move.from);
            uint64_t targets = destinations(side, piece, 1ULL << move.from, kingSafety(side));
            if (!(targets & (1ULL << move.to))) {
                throw std::invalid_argument("Illegal move");
            }
            if (isPromotion(piece, move.to) ? promotionPieces.find(move.promotion) == std::string_view::npos
                                            : move.promotion != '\0') {
                throw std::invalid_argument("Invalid promotion");
            }

            int captureSquare = move.to;
            if (piece == 'P' && move.to == enPassantSquare && move.from % 8 != move.to % 8 &&
                !(occupancy() & (1ULL << move.to))) {
                captureSquare += side == White ? -8 : 8;
            }
            char captured = pieceAt(enemy, captureSquare);
            bool resetClock = piece == 'P' || captured;
            if ((!resetClock && half_move_count == std::numeric_limits<int>::max()) ||
                (side == Black && full_move_count == std::numeric_limits<int>::max())) {
                throw std::overflow_error("Move counter overflow");
            }
            Undo undo{move, side, piece, captured, captureSquare, enPassantSquare,
                      half_move_count, full_move_count, castlelingRights, recordHistory};
            if (recordHistory) history.push_back(repetitionPosition());
            togglePieces(undo);
            if (!castlelingRights.empty()) {
                // A home rook can lose its right by moving or by being captured.
                removeCastlingRights(move.from);
                removeCastlingRights(move.to);
            }
            enPassantSquare = -1;
            if (piece == 'P' && std::abs(move.to - move.from) == 16) {
                enPassantSquare = (move.from + move.to) / 2;
            }
            half_move_count = resetClock ? 0 : half_move_count + 1;
            if (side == Black) full_move_count++;
            isWhiteTurn = !isWhiteTurn;
            return undo;
        }

        static constexpr std::string_view promotionPieces = "QRBN";
        static constexpr uint64_t fileA = 0x0101010101010101ULL;
        static constexpr uint64_t fileH = 0x8080808080808080ULL;
        static constexpr uint64_t rank2 = 0x000000000000ff00ULL;
        static constexpr uint64_t rank3 = 0x0000000000ff0000ULL;
        static constexpr uint64_t rank6 = 0x0000ff0000000000ULL;
        static constexpr uint64_t rank7 = 0x00ff000000000000ULL;

        static Color opposite(Color side) {
            if (side == White) return Black;
            if (side == Black) return White;
            return None;
        }

        static uint64_t byColor(Color side, uint64_t white, uint64_t black) {
            if (side == White) return white;
            if (side == Black) return black;
            return 0ULL;
        }

        static bool isPromotion(char piece, int to) {
            return piece == 'P' && (to < 8 || to >= 56);
        }

        char pieceAt(Color side, int square) const {
            uint64_t bit = 1ULL << square;
            if (byColor(side, whitePawns, blackPawns) & bit) return 'P';
            if (byColor(side, whiteKnights, blackKnights) & bit) return 'N';
            if (byColor(side, whiteBishops, blackBishops) & bit) return 'B';
            if (byColor(side, whiteRooks, blackRooks) & bit) return 'R';
            if (byColor(side, whiteQueens, blackQueens) & bit) return 'Q';
            if (byColor(side, whiteKing, blackKing) & bit) return 'K';
            return '\0';
        }

        uint64_t& pieceMask(Color side, char piece) {
            switch (piece) {
                case 'P': return side == White ? whitePawns : blackPawns;
                case 'N': return side == White ? whiteKnights : blackKnights;
                case 'B': return side == White ? whiteBishops : blackBishops;
                case 'R': return side == White ? whiteRooks : blackRooks;
                case 'Q': return side == White ? whiteQueens : blackQueens;
                case 'K': return side == White ? whiteKing : blackKing;
                default: throw std::invalid_argument("Invalid piece");
            }
        }

        // XOR changes exactly the same squares in both directions.
        void togglePieces(const Undo& undo) {
            const Move& move = undo.move;
            pieceMask(undo.side, undo.piece) ^= 1ULL << move.from;
            pieceMask(undo.side, move.promotion ? move.promotion : undo.piece) ^= 1ULL << move.to;
            if (undo.captured) {
                pieceMask(opposite(undo.side), undo.captured) ^= 1ULL << undo.captureSquare;
            }
            if (undo.piece == 'K' && std::abs(move.to - move.from) == 2) {
                int rookFrom = move.to > move.from ? move.from + 3 : move.from - 4;
                int rookTo = (move.from + move.to) / 2;
                pieceMask(undo.side, 'R') ^= (1ULL << rookFrom) | (1ULL << rookTo);
            }
        }

        void removeCastlingRights(int square) {
            auto remove = [&](char right) {
                auto index = castlelingRights.find(right);
                if (index != std::string::npos) castlelingRights.erase(index, 1);
            };
            switch (square) {
                case 0:  remove('Q'); break;
                case 4:  remove('K'); remove('Q'); break;
                case 7:  remove('K'); break;
                case 56: remove('q'); break;
                case 60: remove('k'); remove('q'); break;
                case 63: remove('k'); break;
            }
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

        static uint64_t knightTargets(uint64_t knights) {
            uint64_t oneFile = east(knights) | west(knights);
            uint64_t twoFiles = east(east(knights)) | west(west(knights));
            return (oneFile << 16) | (oneFile >> 16) | (twoFiles << 8) | (twoFiles >> 8);
        }

        static uint64_t kingTargets(uint64_t king) {
            uint64_t adjacent = east(king) | west(king);
            uint64_t row = adjacent | king;
            return adjacent | (row << 8) | (row >> 8);
        }

        static uint64_t pawnTargets(uint64_t pawns, Color side) {
            return forward(east(pawns) | west(pawns), side);
        }

        // Trace attacks backwards from the target. The occupancy can omit captured pieces.
        uint64_t attackersTo(int square, Color side, uint64_t occupied) const {
            if (square < 0 || square >= 64) return 0ULL;
            uint64_t target = 1ULL << square;
            uint64_t queens = byColor(side, whiteQueens, blackQueens);
            uint64_t rooks = byColor(side, whiteRooks, blackRooks) | queens;
            uint64_t bishops = byColor(side, whiteBishops, blackBishops) | queens;
            uint64_t attackers = pawnTargets(target, opposite(side)) & byColor(side, whitePawns, blackPawns);
            attackers |= knightTargets(target) & byColor(side, whiteKnights, blackKnights);
            attackers |= kingTargets(target) & byColor(side, whiteKing, blackKing);
            attackers |= sliding::rookAttacks(square, occupied) & rooks;
            attackers |= sliding::bishopAttacks(square, occupied) & bishops;
            return attackers & occupied;
        }

        static uint64_t between(int from, int to) {
            int ranks = to / 8 - from / 8;
            int files = to % 8 - from % 8;
            if (ranks && files && std::abs(ranks) != std::abs(files)) return 0ULL;
            int rankStep = (ranks > 0) - (ranks < 0);
            int fileStep = (files > 0) - (files < 0);
            int step = rankStep * 8 + fileStep;
            uint64_t squares = 0ULL;
            for (int square = from + step; square != to; square += step) {
                squares |= 1ULL << square;
            }
            return squares;
        }

        struct KingSafety {
            uint64_t evasion = ~0ULL;
            uint64_t pinned = 0ULL;
            // At most one absolute pin in each direction from the king.
            std::array<uint64_t, 8> pinLines = {};
            int pinCount = 0;
        };

        KingSafety kingSafety(Color side) const {
            KingSafety safety;
            uint64_t king = byColor(side, whiteKing, blackKing);
            if (!king) return safety;

            // Look through friendly pieces to find both checkers and potential pinners.
            int square = sliding::firstSquare(king);
            Color enemy = opposite(side);
            uint64_t friendly = occupancy(side);
            uint64_t candidates = attackersTo(square, enemy, occupancy(enemy));
            while (candidates) {
                int attacker = sliding::firstSquare(candidates);
                uint64_t path = between(square, attacker);
                uint64_t blockers = path & friendly;
                uint64_t line = path | (1ULL << attacker);
                if (!blockers) {
                    // Capture the checker or interpose. Two check lines have no shared destination.
                    safety.evasion &= line;
                } else if (!(blockers & (blockers - 1))) {
                    safety.pinned |= blockers;
                    safety.pinLines[safety.pinCount++] = line;
                }
                candidates &= candidates - 1;
            }
            return safety;
        }

        uint64_t destinations(Color side, char piece, uint64_t sources, const KingSafety& safety) const {
            if (piece == 'K') return kingMoves(side);
            uint64_t moves = regularMoves(side, piece, sources, safety);
            if (piece == 'P') moves |= enPassantMoves(side, sources);
            return moves;
        }

        uint64_t regularMoves(Color side, char piece, uint64_t sources, const KingSafety& safety) const {
            if (!safety.evasion) return 0ULL;
            auto targets = [&](uint64_t pieces) -> uint64_t {
                switch (piece) {
                    case 'P': return regularPawnTargets(side, pieces);
                    case 'N': return knightAttacks(side, pieces);
                    case 'B': return bishopAttacks(side, pieces);
                    case 'R': return rookAttacks(side, pieces);
                    case 'Q': return queenAttacks(side, pieces);
                    default: return 0ULL;
                }
            };

            // Keep pinned sources separate until each has been restricted to its own line.
            uint64_t moves = targets(sources & ~safety.pinned);
            for (int i = 0; i < safety.pinCount; i++) {
                uint64_t line = safety.pinLines[i];
                if (sources & line) moves |= targets(sources & line) & line;
            }
            return moves & safety.evasion & ~(occupancy(side) | whiteKing | blackKing);
        }

        // En passant needs its own king safety check because it removes a different square.
        uint64_t regularPawnTargets(Color side, uint64_t sources) const {
            uint64_t pawns = byColor(side, whitePawns, blackPawns) & sources;
            uint64_t empty = emptySquares();
            uint64_t single = forward(pawns, side) & empty;
            // Only the final square of a double push has to block a check.
            uint64_t intermediate = single & (side == White ? rank3 : rank6);
            uint64_t captures = pawnTargets(pawns, side) & occupancy(opposite(side));
            return single | (forward(intermediate, side) & empty) | captures;
        }

        // Remove the king so it cannot shield its destination from a sliding attack.
        uint64_t kingDanger(Color side) const {
            Color enemy = opposite(side);
            uint64_t occupied = occupancy() & ~byColor(side, whiteKing, blackKing);
            uint64_t queens = byColor(enemy, whiteQueens, blackQueens);
            uint64_t rooks = byColor(enemy, whiteRooks, blackRooks);
            uint64_t bishops = byColor(enemy, whiteBishops, blackBishops);
            uint64_t danger = kingAttacks(enemy) | knightAttacks(enemy) | pawnAttacks(enemy);
            danger |= sliding::fromMask(rooks | queens, occupied, sliding::rookAttacks);
            danger |= sliding::fromMask(bishops | queens, occupied, sliding::bishopAttacks);
            return danger;
        }

        uint64_t castlingMoves(Color side, uint64_t danger) const {
            int offset = side == White ? 0 : 56;
            auto home = [offset](char file) { return 1ULL << (offset + file - 'a'); };
            if (!(byColor(side, whiteKing, blackKing) & home('e')) || (danger & home('e'))) return 0ULL;

            uint64_t rooks = byColor(side, whiteRooks, blackRooks);
            uint64_t blocked = occupancy() | danger;
            uint64_t moves = 0ULL;
            if (castlelingRights.find(side == White ? 'K' : 'k') != std::string::npos &&
                (rooks & home('h')) && !(blocked & (home('f') | home('g')))) {
                moves |= home('g');
            }
            // The rook crosses b1/b8, so that square only needs to be empty.
            if (castlelingRights.find(side == White ? 'Q' : 'q') != std::string::npos &&
                (rooks & home('a')) && !(blocked & (home('c') | home('d'))) && !(occupancy() & home('b'))) {
                moves |= home('c');
            }
            return moves;
        }
};
