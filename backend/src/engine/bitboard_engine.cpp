#include "bitboard.cpp"
#include <cctype>
#include <iostream>

class BitBoardEngine {
    public:
        uint64_t perft(BitBoard& board, int depth) const {
            return count(board, depth, nullptr);
        }

        uint64_t divide(BitBoard& board, int depth, std::ostream& output = std::cout) const {
            uint64_t nodes = count(board, depth, &output);
            output << "TOTAL: " << nodes << '\n';
            return nodes;
        }

    private:
        // Restore the parent position even if a deeper call throws.
        struct MoveGuard {
            BitBoard& board;
            BitBoard::Undo undo;
            ~MoveGuard() { board.unmakeMove(undo); }
        };

        uint64_t count(BitBoard& board, int depth, std::ostream* breakdown) const {
            if (depth < 0) throw std::invalid_argument("Depth must be nonnegative");
            if (depth == 0) return 1;

            auto moves = board.getLegalMoves();
            if (depth == 1 && !breakdown) return moves.size();

            uint64_t nodes = 0;
            for (const auto& move : moves) {
                // Perft counts every legal continuation regardless of repetition or draw clocks.
                MoveGuard guard{board, board.makeMove(move, false)};
                uint64_t children = count(board, depth - 1, nullptr);
                nodes += children;
                if (breakdown) {
                    // UCI coordinates keep castling and all four promotion choices distinct.
                    *breakdown << char('a' + move.from % 8) << char('1' + move.from / 8)
                               << char('a' + move.to % 8) << char('1' + move.to / 8);
                    if (move.promotion) *breakdown << char(std::tolower(move.promotion));
                    *breakdown << ": " << children << '\n';
                }
            }
            return nodes;
        }
};
