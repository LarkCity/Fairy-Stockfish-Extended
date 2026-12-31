/*
  Stockfish, a UCI chess playing engine derived from Glaurung 2.1
  Copyright (C) 2004-2022 The Stockfish developers (see AUTHORS file)

  Stockfish is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  Stockfish is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <algorithm>
#include <bitset>

#include "bitboard.h"
#include "magic.h"
#include "misc.h"
#include "piece.h"

namespace Stockfish {

uint8_t PopCnt16[1 << 16];
uint8_t SquareDistance[SQUARE_NB][SQUARE_NB];

Bitboard  SquareBB[SQUARE_NB];
Bitboard  LineBB[SQUARE_NB][SQUARE_NB];
Bitboard  BetweenBB[SQUARE_NB][SQUARE_NB];
Bitboard  PseudoAttacks[COLOR_NB][PIECE_TYPE_NB][SQUARE_NB];
Bitboard  PseudoMoves[2][COLOR_NB][PIECE_TYPE_NB][SQUARE_NB];
Bitboard  LeaperAttacks[COLOR_NB][PIECE_TYPE_NB][SQUARE_NB];
Bitboard  LeaperMoves[2][COLOR_NB][PIECE_TYPE_NB][SQUARE_NB];
Bitboard  BoardSizeBB[FILE_NB][RANK_NB];
RiderType AttackRiderTypes[PIECE_TYPE_NB];
PieceSet  PinUnsafeTypes;
PieceSet  SniperTypes;
PieceSet  ExtendedTypes;
RiderType MoveRiderTypes[2][PIECE_TYPE_NB];

Magic RookMagicsH[SQUARE_NB];
Magic RookMagicsV[SQUARE_NB];
Magic BishopMagics[SQUARE_NB];
Magic CannonMagicsH[SQUARE_NB];
Magic CannonMagicsV[SQUARE_NB];
Magic LameDabbabaMagics[SQUARE_NB];
Magic HorseMagics[SQUARE_NB];
Magic ElephantMagics[SQUARE_NB];
Magic JanggiElephantMagics[SQUARE_NB];
Magic CannonDiagMagics[SQUARE_NB];
Magic NightriderMagics[SQUARE_NB];
Magic GrasshopperMagicsH[SQUARE_NB];
Magic GrasshopperMagicsV[SQUARE_NB];
Magic GrasshopperMagicsD[SQUARE_NB];

Magic* magics[] = {BishopMagics,         RookMagicsH,       RookMagicsV,      CannonMagicsH,
                   CannonMagicsV,        LameDabbabaMagics, HorseMagics,      ElephantMagics,
                   JanggiElephantMagics, CannonDiagMagics,  NightriderMagics, GrasshopperMagicsH,
                   GrasshopperMagicsV,   GrasshopperMagicsD};

namespace {

// Some magics need to be split in order to reduce memory consumption.
// Otherwise on a 12x10 board they can be >100 MB.
#ifdef LARGEBOARDS
Bitboard RookTableH[0x11800];           // To store horizontal rook attacks
Bitboard RookTableV[0x4800];            // To store vertical rook attacks
Bitboard BishopTable[0x33C00];          // To store bishop attacks
Bitboard CannonTableH[0x11800];         // To store horizontal cannon attacks
Bitboard CannonTableV[0x4800];          // To store vertical cannon attacks
Bitboard LameDabbabaTable[0x500];       // To store lame dabbaba attacks
Bitboard HorseTable[0x500];             // To store horse attacks
Bitboard ElephantTable[0x400];          // To store elephant attacks
Bitboard JanggiElephantTable[0x1C000];  // To store janggi elephant attacks
Bitboard CannonDiagTable[0x33C00];      // To store diagonal cannon attacks
Bitboard NightriderTable[0x70200];      // To store nightrider attacks
Bitboard GrasshopperTableH[0x11800];    // To store horizontal grasshopper attacks
Bitboard GrasshopperTableV[0x4800];     // To store vertical grasshopper attacks
Bitboard GrasshopperTableD[0x33C00];    // To store diagonal grasshopper attacks
#else
Bitboard RookTableH[0xA00];            // To store horizontal rook attacks
Bitboard RookTableV[0xA00];            // To store vertical rook attacks
Bitboard BishopTable[0x1480];          // To store bishop attacks
Bitboard CannonTableH[0xA00];          // To store horizontal cannon attacks
Bitboard CannonTableV[0xA00];          // To store vertical cannon attacks
Bitboard LameDabbabaTable[0x240];      // To store lame dabbaba attacks
Bitboard HorseTable[0x240];            // To store horse attacks
Bitboard ElephantTable[0x1A0];         // To store elephant attacks
Bitboard JanggiElephantTable[0x5C00];  // To store janggi elephant attacks
Bitboard CannonDiagTable[0x1480];      // To store diagonal cannon attacks
Bitboard NightriderTable[0x1840];      // To store nightrider attacks
Bitboard GrasshopperTableH[0xA00];     // To store horizontal grasshopper attacks
Bitboard GrasshopperTableV[0xA00];     // To store vertical grasshopper attacks
Bitboard GrasshopperTableD[0x1480];    // To store diagonal grasshopper attacks
#endif

// Rider directions
const std::map<Direction, int> RookDirectionsV{{NORTH, 0}, {SOUTH, 0}};
const std::map<Direction, int> RookDirectionsH{{EAST, 0}, {WEST, 0}};
const std::map<Direction, int> BishopDirections{
  {NORTH_EAST, 0}, {SOUTH_EAST, 0}, {SOUTH_WEST, 0}, {NORTH_WEST, 0}};
const std::map<Direction, int> LameDabbabaDirections{
  {2 * NORTH, 0}, {2 * EAST, 0}, {2 * SOUTH, 0}, {2 * WEST, 0}};
const std::map<Direction, int> HorseDirections{
  {2 * SOUTH + WEST, 0}, {2 * SOUTH + EAST, 0}, {SOUTH + 2 * WEST, 0}, {SOUTH + 2 * EAST, 0},
  {NORTH + 2 * WEST, 0}, {NORTH + 2 * EAST, 0}, {2 * NORTH + WEST, 0}, {2 * NORTH + EAST, 0}};
const std::map<Direction, int> ElephantDirections{
  {2 * NORTH_EAST, 0}, {2 * SOUTH_EAST, 0}, {2 * SOUTH_WEST, 0}, {2 * NORTH_WEST, 0}};
const std::map<Direction, int> JanggiElephantDirections{
  {NORTH + 2 * NORTH_EAST, 0}, {EAST + 2 * NORTH_EAST, 0},  {EAST + 2 * SOUTH_EAST, 0},
  {SOUTH + 2 * SOUTH_EAST, 0}, {SOUTH + 2 * SOUTH_WEST, 0}, {WEST + 2 * SOUTH_WEST, 0},
  {WEST + 2 * NORTH_WEST, 0},  {NORTH + 2 * NORTH_WEST, 0}};
const std::map<Direction, int> GrasshopperDirectionsV{{NORTH, 1}, {SOUTH, 1}};
const std::map<Direction, int> GrasshopperDirectionsH{{EAST, 1}, {WEST, 1}};
const std::map<Direction, int> GrasshopperDirectionsD{
  {NORTH_EAST, 1}, {SOUTH_EAST, 1}, {SOUTH_WEST, 1}, {NORTH_WEST, 1}};

enum MovementType {
    RIDER,
    HOPPER,
    LAME_LEAPER,
    HOPPER_RANGE
};

template<MovementType MT>
#ifdef PRECOMPUTED_MAGICS
void init_magics(Bitboard                        table[],
                 Magic                           magics[],
                 const std::map<Direction, int>& directions,
                 const Bitboard                  magicsInit[]);
#else
void init_magics(Bitboard table[], Magic magics[], const std::map<Direction, int>& directions);
#endif

template<MovementType MT>
Bitboard sliding_attack(const std::map<Direction, int>& directions,
                        Square                          sq,
                        Bitboard                        occupied,
                        Color                           c = WHITE) {
    assert(MT != LAME_LEAPER);

    Bitboard attack = 0;

    for (auto const& [d, limit] : directions)
    {
        int  count  = 0;
        bool hurdle = false;
        for (Square s = sq + (c == WHITE ? d : -d);
             is_ok(s) && distance(s, s - (c == WHITE ? d : -d)) <= 2; s += (c == WHITE ? d : -d))
        {
            if (MT != HOPPER || hurdle)
            {
                attack |= s;
                // For hoppers we consider limit == 1 as a grasshopper,
                // but limit > 1 as a limited distance hopper
                if (limit && !(MT == HOPPER_RANGE && limit == 1) && ++count >= limit)
                    break;
            }

            if (occupied & s)
            {
                if (MT == HOPPER && !hurdle)
                    hurdle = true;
                else
                    break;
            }
        }
    }

    return attack;
}

Bitboard lame_leaper_path(Direction d, Square s) {
    Direction dr = d > 0 ? NORTH : SOUTH;
    Direction df = (std::abs(d % NORTH) < NORTH / 2 ? d % NORTH : -(d % NORTH)) < 0 ? WEST : EAST;
    Square    to = s + d;
    Bitboard  b  = 0;
    if (!is_ok(to) || distance(s, to) >= 4)
        return b;
    while (s != to)
    {
        int diff = std::abs(file_of(to) - file_of(s)) - std::abs(rank_of(to) - rank_of(s));
        if (diff > 0)
            s += df;
        else if (diff < 0)
            s += dr;
        else
            s += df + dr;

        if (s != to)
            b |= s;
    }
    return b;
}

Bitboard lame_leaper_path(const std::map<Direction, int>& directions, Square s) {
    Bitboard b = 0;
    for (const auto& i : directions)
        b |= lame_leaper_path(i.first, s);
    return b;
}

Bitboard
lame_leaper_attack(const std::map<Direction, int>& directions, Square s, Bitboard occupied) {
    Bitboard b = 0;
    for (const auto& i : directions)
    {
        Square to = s + i.first;
        if (is_ok(to) && distance(s, to) < 4 && !(lame_leaper_path(i.first, s) & occupied))
            b |= to;
    }
    return b;
}

}

/// safe_destination() returns the bitboard of target square for the given step
/// from the given square. If the step is off the board, returns empty bitboard.

inline Bitboard safe_destination(Square s, int step) {
    // Around the edge, only pawns are here, which step to the next file
    if (pieceMap.wrapFiles && std::abs(step) != NORTH)
    {
        const int    up   = step > 0 ? NORTH : SOUTH;
        const int    file = file_of(s) + step - up;
        const Square to =
          Square(s - file_of(s) + up + (file + pieceMap.maxFile + 1) % (pieceMap.maxFile + 1));
        return is_ok(to) && std::abs(step - up) == 1 ? square_bb(to) : Bitboard(0);
    }
    Square to = Square(s + step);
    return is_ok(to) && distance(s, to) <= 3 ? square_bb(to) : Bitboard(0);
}


/// Bitboards::pretty() returns an ASCII representation of a bitboard suitable
/// to be printed to standard output. Useful for debugging.

std::string Bitboards::pretty(Bitboard b) {

    std::string s = "+---+---+---+---+---+---+---+---+---+---+---+---+\n";

    for (Rank r = RANK_MAX; r >= RANK_1; --r)
    {
        for (File f = FILE_A; f <= FILE_MAX; ++f)
            s += b & make_square(f, r) ? "| X " : "|   ";

        s += "| " + std::to_string(1 + r) + "\n+---+---+---+---+---+---+---+---+---+---+---+---+\n";
    }
    s += "  a   b   c   d   e   f   g   h   i   j   k   l\n";

    return s;
}

namespace {

const std::vector<MovePattern>* extendedPatterns[PIECE_TYPE_NB];
int                             extendedMaxFile, extendedMaxRank;
bool                            wrapFiles, wrapRanks;
Bitboard                        removedSquares;

int wrapped(int n, int size) { return ((n % size) + size) % size; }

// ExtendedTracer follows the moves of a pattern. If the occupancy is ignored, it finds
// the squares that can be reached with any occupancy.
struct ExtendedTracer {
    const std::vector<MoveLeg>& legs;
    ExtendedMoves&              moves;
    const Bitboard              occupied;
    const Bitboard              own;
    const int                   sign;
    const bool                  anyOccupancy;
    // The squares where legs ended already, to skip other ways to the same square
    std::vector<Bitboard> visited = {};

    static bool advance(int& file, int& rank, const Step& s, int sign) {
        file += sign * s.first;
        rank += sign * s.second;
        if (wrapFiles)
            file = wrapped(file, extendedMaxFile + 1);
        if (wrapRanks)
            rank = wrapped(rank, extendedMaxRank + 1);
        return file >= 0 && file <= extendedMaxFile && rank >= 0 && rank <= extendedMaxRank;
    }

    // Is a leap possible with the pieces on the way?
    bool can_leap(const MoveLeg& leg, Square from, const Step& s) const {
        int  x = std::abs(s.first), y = std::abs(s.second);
        Step diagonal(s.first > 0   ? 1
                      : s.first < 0 ? -1
                                    : 0,
                      s.second > 0   ? 1
                      : s.second < 0 ? -1
                                     : 0);
        Step     straight = x > y ? Step(diagonal.first, 0) : Step(0, diagonal.second);
        int      file = file_of(from), rank = rank_of(from);
        Bitboard path = 0;
        // First straight, then diagonally
        for (int i = 1; i < std::max(x, y); i++)
        {
            advance(file, rank, i <= std::abs(x - y) ? straight : diagonal, sign);
            path |= make_square(File(file), Rank(rank));
        }
        return leg.lame ? !(path & (occupied | removedSquares))
                        : bool(path & occupied & ~removedSquares);
    }

    void finish(const MoveLeg& leg, Square to) {
        if (leg.shot)
        {
            moves.shots |= to;
            return;
        }
        if (leg.targets & TARGET_EMPTY)
            moves.quiets |= to;
        if (leg.targets & TARGET_ENEMY)
            moves.captures |= to;
        if (leg.targets & TARGET_FRIEND)
            moves.friends |= to;
        if (leg.targets & TARGET_SWAP)
            moves.swaps |= to;
        if (leg.targets & TARGET_ENEMY_SWAP)
            moves.enemySwaps |= to;
    }

    void follow(std::size_t index, int prev, Square from) {
        const MoveLeg& leg = legs[index];
        if (leg.anywhere)
        {
            for (int f = 0; f <= extendedMaxFile; f++)
                for (int r = 0; r <= extendedMaxRank; r++)
                    finish(leg, make_square(File(f), Rank(r)));
            return;
        }
        const std::size_t count = index ? leg.turns[prev].size() : leg.steps.size();
        for (std::size_t i = 0; i < count; i++)
        {
            const int   dir  = index ? leg.turns[prev][i] : int(i);
            const Step& step = leg.steps[dir];
            int         file = file_of(from), rank = rank_of(from);
            if ((leg.lame || leg.leapHurdle) && !anyOccupancy)
            {
                int f = file, r = rank;
                if (!advance(f, r, step, sign) || !can_leap(leg, from, step))
                    continue;
            }
            bool jumped = !leg.hopper;
            for (int n = 1; !leg.max || n <= leg.max; n++)
            {
                if (!advance(file, rank,
                             leg.cycle.empty() ? step : leg.cycle[(n - 1) % leg.cycle.size()],
                             sign))
                    break;
                const Square to = make_square(File(file), Rank(rank));
                // Lines end at missing squares, and where they began
                if (((wrapFiles || wrapRanks) && to == from) || (removedSquares & to))
                    break;
                const bool blocked = !anyOccupancy && (occupied & to);
                // Shots can also hit what they pass
                if (leg.shot)
                {
                    if (jumped && n >= leg.min)
                        finish(leg, to);
                    if (anyOccupancy)
                        jumped = true;
                    else if (blocked)
                    {
                        if ((own & to) && (leg.ride == RIDE_ALL || (leg.ride && n == 1)))
                            continue;
                        if (jumped && !leg.shotOverAll)
                            break;
                        jumped = true;
                    }
                    continue;
                }
                if (!jumped)
                {
                    jumped = blocked || anyOccupancy;
                    continue;
                }
                if (blocked && (own & to) && (leg.ride == RIDE_ALL || (leg.ride && n == 1)))
                    continue;
                if (leg.skipFirst && n == 1)
                    continue;
                if (n >= leg.min)
                {
                    if (index + 1 == legs.size())
                        finish(leg, to);
                    else if (anyOccupancy
                             || (leg.targets & (blocked ? TARGET_HURDLE : TARGET_EMPTY)))
                    {
                        // With only two legs, every way is different
                        bool seen = false;
                        if (legs.size() > 2)
                        {
                            Bitboard& b = visited[index * MAX_LEG_STEPS + dir];
                            seen        = b & to;
                            b |= to;
                        }
                        if (!seen)
                            follow(index + 1, dir, to);
                    }
                }
                if (blocked || (leg.grasshopper && !anyOccupancy))
                    break;
            }
        }
    }
};

ExtendedMoves trace_moves(Color     c,
                          PieceType pt,
                          Square    s,
                          Bitboard  occupied,
                          Bitboard  own,
                          bool      initial,
                          bool      anyOccupancy) {
    ExtendedMoves moves;
    for (const MovePattern& pattern : *extendedPatterns[pt])
    {
        if (pattern.initial != initial)
            continue;
        // The starting square is empty during the move
        ExtendedTracer tracer{
          pattern.legs,        moves,       occupied & ~square_bb(s), own & ~square_bb(s),
          c == WHITE ? 1 : -1, anyOccupancy};
        if (pattern.legs.size() > 2)
            tracer.visited.resize(pattern.legs.size() * MAX_LEG_STEPS);
        tracer.follow(0, 0, s);
    }
    const Bitboard others = ~square_bb(s);
    moves.quiets &= others;
    moves.captures &= others;
    moves.shots &= others;
    moves.friends &= others;
    moves.swaps &= others;
    moves.enemySwaps &= others;
    return moves;
}

}  // namespace

/// extended_moves() returns the target squares of a piece with extended Betza notation.
/// The squares of own pieces are only relevant for pieces that can pass over them.
/// Initial moves are separate and do not include the other ones.

ExtendedMoves
extended_moves(Color c, PieceType pt, Square s, Bitboard occupied, Bitboard own, bool initial) {
    assert(is_extended(pt));
    return trace_moves(c, pt, s, occupied, own, initial, false);
}

/// Bitboards::init_pieces() initializes piece move/attack bitboards and rider types

void Bitboards::init_pieces() {

    PinUnsafeTypes = NO_PIECE_SET;
    SniperTypes    = NO_PIECE_SET;
    ExtendedTypes  = NO_PIECE_SET;

    extendedMaxFile = pieceMap.maxFile;
    extendedMaxRank = pieceMap.maxRank;
    wrapFiles       = pieceMap.wrapFiles;
    wrapRanks       = pieceMap.wrapRanks;
    removedSquares  = pieceMap.removedSquares;

    for (PieceType pt = PAWN; pt <= KING; ++pt)
    {
        const PieceInfo* pi = pieceMap.find(pt)->second;

        // Detect rider types
        for (auto modality : {MODALITY_QUIET, MODALITY_CAPTURE})
        {
            for (bool initial : {false, true})
            {
                // We do not support initial captures
                if (modality == MODALITY_CAPTURE && initial)
                    continue;
                auto& riderTypes =
                  modality == MODALITY_CAPTURE ? AttackRiderTypes[pt] : MoveRiderTypes[initial][pt];
                riderTypes = NO_RIDER;
                for (auto const& [d, limit] : pi->steps[initial][modality])
                {
                    if (limit && LameDabbabaDirections.find(d) != LameDabbabaDirections.end())
                        riderTypes |= RIDER_LAME_DABBABA;
                    if (limit && HorseDirections.find(d) != HorseDirections.end())
                        riderTypes |= RIDER_HORSE;
                    if (limit && ElephantDirections.find(d) != ElephantDirections.end())
                        riderTypes |= RIDER_ELEPHANT;
                    if (limit && JanggiElephantDirections.find(d) != JanggiElephantDirections.end())
                        riderTypes |= RIDER_JANGGI_ELEPHANT;
                }
                for (auto const& [d, limit] : pi->slider[initial][modality])
                {
                    if (BishopDirections.find(d) != BishopDirections.end())
                        riderTypes |= RIDER_BISHOP;
                    if (RookDirectionsH.find(d) != RookDirectionsH.end())
                        riderTypes |= RIDER_ROOK_H;
                    if (RookDirectionsV.find(d) != RookDirectionsV.end())
                        riderTypes |= RIDER_ROOK_V;
                    if (HorseDirections.find(d) != HorseDirections.end())
                        riderTypes |= RIDER_NIGHTRIDER;
                }
                for (auto const& [d, limit] : pi->hopper[initial][modality])
                {
                    if (RookDirectionsH.find(d) != RookDirectionsH.end())
                        riderTypes |= limit == 1 ? RIDER_GRASSHOPPER_H : RIDER_CANNON_H;
                    if (RookDirectionsV.find(d) != RookDirectionsV.end())
                        riderTypes |= limit == 1 ? RIDER_GRASSHOPPER_V : RIDER_CANNON_V;
                    if (BishopDirections.find(d) != BishopDirections.end())
                        riderTypes |= limit == 1 ? RIDER_GRASSHOPPER_D : RIDER_CANNON_DIAG;
                }
            }
        }

        // Pieces with extended notation do not use any tables
        extendedPatterns[pt] = &pi->patterns;
        if (!pi->patterns.empty())
        {
            AttackRiderTypes[pt] = MoveRiderTypes[0][pt] = MoveRiderTypes[1][pt] = RIDER_EXTENDED;
            ExtendedTypes |= pt;
            PinUnsafeTypes |= pt;
            for (Color c : {WHITE, BLACK})
                for (Square s = SQ_A1; s <= SQ_MAX; ++s)
                {
                    LeaperAttacks[c][pt][s] = LeaperMoves[0][c][pt][s] = LeaperMoves[1][c][pt][s] =
                      0;
                    PseudoAttacks[c][pt][s]  = 0;
                    PseudoMoves[0][c][pt][s] = PseudoMoves[1][c][pt][s] = 0;
                }
            for (Color c : {WHITE, BLACK})
                for (Square s = SQ_A1; s <= SQ_MAX; ++s)
                {
                    if (file_of(s) > extendedMaxFile || rank_of(s) > extendedMaxRank)
                        continue;
                    for (bool initial : {false, true})
                        PseudoMoves[initial][c][pt][s] =
                          trace_moves(c, pt, s, 0, 0, initial, true).quiets;
                    const ExtendedMoves moves = trace_moves(c, pt, s, 0, 0, false, true)
                                              | trace_moves(c, pt, s, 0, 0, true, true);
                    // Pseudo attacks are also used in reverse to find attackers. The edge of
                    // the board can make a difference between both, so include both of them.
                    PseudoAttacks[c][pt][s] |= moves.captures | moves.shots;
                    for (Bitboard b = moves.captures | moves.shots; b;)
                        PseudoAttacks[~c][pt][pop_lsb(b)] |= s;
                }
            continue;
        }

        // Pieces whose attacks are not fully covered by slider_blockers()
        if (AttackRiderTypes[pt] & NON_SLIDING_RIDERS)
            PinUnsafeTypes |= pt;

        // Initialize move/attack bitboards
        for (Color c : {WHITE, BLACK})
        {
            for (Square s = SQ_A1; s <= SQ_MAX; ++s)
            {
                for (auto modality : {MODALITY_QUIET, MODALITY_CAPTURE})
                {
                    for (bool initial : {false, true})
                    {
                        // We do not support initial captures
                        if (modality == MODALITY_CAPTURE && initial)
                            continue;
                        auto& pseudo = modality == MODALITY_CAPTURE
                                       ? PseudoAttacks[c][pt][s]
                                       : PseudoMoves[initial][c][pt][s];
                        auto& leaper = modality == MODALITY_CAPTURE
                                       ? LeaperAttacks[c][pt][s]
                                       : LeaperMoves[initial][c][pt][s];
                        pseudo       = 0;
                        leaper       = 0;
                        for (auto const& [d, limit] : pi->steps[initial][modality])
                        {
                            pseudo |= safe_destination(s, c == WHITE ? d : -d);
                            if (!limit)
                                leaper |= safe_destination(s, c == WHITE ? d : -d);
                        }
                        Bitboard sliding =
                          sliding_attack<RIDER>(pi->slider[initial][modality], s, 0, c);
                        // Leaps overlapping slides beyond adjacent squares hide pins from slider_blockers()
                        if (modality == MODALITY_CAPTURE)
                            for (Bitboard overlap = sliding & leaper; overlap;)
                                if (distance(s, pop_lsb(overlap)) > 1)
                                    PinUnsafeTypes |= pt;
                        pseudo |= sliding;
                        pseudo |=
                          sliding_attack<HOPPER_RANGE>(pi->hopper[initial][modality], s, 0, c);
                    }
                }
                // Pieces with attacks that can be blocked
                if (PseudoAttacks[c][pt][s] != LeaperAttacks[c][pt][s])
                    SniperTypes |= pt;
            }
        }
    }
}


/// Bitboards::init() initializes various bitboard tables. It is called at
/// startup and relies on global objects to be already zero-initialized.

void Bitboards::init() {

    for (unsigned i = 0; i < (1 << 16); ++i)
        PopCnt16[i] = uint8_t(std::bitset<16>(i).count());

    for (Square s = SQ_A1; s <= SQ_MAX; ++s)
        SquareBB[s] = make_bitboard(s);

    for (File f = FILE_A; f <= FILE_MAX; ++f)
        for (Rank r = RANK_1; r <= RANK_MAX; ++r)
            BoardSizeBB[f][r] = forward_file_bb(BLACK, make_square(f, r))
                              | SquareBB[make_square(f, r)]
                              | (f > FILE_A ? BoardSizeBB[f - 1][r] : Bitboard(0));

    for (Square s1 = SQ_A1; s1 <= SQ_MAX; ++s1)
        for (Square s2 = SQ_A1; s2 <= SQ_MAX; ++s2)
            SquareDistance[s1][s2] = std::max(distance<File>(s1, s2), distance<Rank>(s1, s2));

#ifdef PRECOMPUTED_MAGICS
    init_magics<RIDER>(RookTableH, RookMagicsH, RookDirectionsH, RookMagicHInit);
    init_magics<RIDER>(RookTableV, RookMagicsV, RookDirectionsV, RookMagicVInit);
    init_magics<RIDER>(BishopTable, BishopMagics, BishopDirections, BishopMagicInit);
    init_magics<HOPPER>(CannonTableH, CannonMagicsH, RookDirectionsH, CannonMagicHInit);
    init_magics<HOPPER>(CannonTableV, CannonMagicsV, RookDirectionsV, CannonMagicVInit);
    init_magics<LAME_LEAPER>(LameDabbabaTable, LameDabbabaMagics, LameDabbabaDirections,
                             LameDabbabaMagicInit);
    init_magics<LAME_LEAPER>(HorseTable, HorseMagics, HorseDirections, HorseMagicInit);
    init_magics<LAME_LEAPER>(ElephantTable, ElephantMagics, ElephantDirections, ElephantMagicInit);
    init_magics<LAME_LEAPER>(JanggiElephantTable, JanggiElephantMagics, JanggiElephantDirections,
                             JanggiElephantMagicInit);
    init_magics<HOPPER>(CannonDiagTable, CannonDiagMagics, BishopDirections, CannonDiagMagicInit);
    init_magics<RIDER>(NightriderTable, NightriderMagics, HorseDirections, NightriderMagicInit);
    init_magics<HOPPER>(GrasshopperTableH, GrasshopperMagicsH, GrasshopperDirectionsH,
                        GrasshopperMagicHInit);
    init_magics<HOPPER>(GrasshopperTableV, GrasshopperMagicsV, GrasshopperDirectionsV,
                        GrasshopperMagicVInit);
    init_magics<HOPPER>(GrasshopperTableD, GrasshopperMagicsD, GrasshopperDirectionsD,
                        GrasshopperMagicDInit);
#else
    init_magics<RIDER>(RookTableH, RookMagicsH, RookDirectionsH);
    init_magics<RIDER>(RookTableV, RookMagicsV, RookDirectionsV);
    init_magics<RIDER>(BishopTable, BishopMagics, BishopDirections);
    init_magics<HOPPER>(CannonTableH, CannonMagicsH, RookDirectionsH);
    init_magics<HOPPER>(CannonTableV, CannonMagicsV, RookDirectionsV);
    init_magics<LAME_LEAPER>(LameDabbabaTable, LameDabbabaMagics, LameDabbabaDirections);
    init_magics<LAME_LEAPER>(HorseTable, HorseMagics, HorseDirections);
    init_magics<LAME_LEAPER>(ElephantTable, ElephantMagics, ElephantDirections);
    init_magics<LAME_LEAPER>(JanggiElephantTable, JanggiElephantMagics, JanggiElephantDirections);
    init_magics<HOPPER>(CannonDiagTable, CannonDiagMagics, BishopDirections);
    init_magics<RIDER>(NightriderTable, NightriderMagics, HorseDirections);
    init_magics<HOPPER>(GrasshopperTableH, GrasshopperMagicsH, GrasshopperDirectionsH);
    init_magics<HOPPER>(GrasshopperTableV, GrasshopperMagicsV, GrasshopperDirectionsV);
    init_magics<HOPPER>(GrasshopperTableD, GrasshopperMagicsD, GrasshopperDirectionsD);
#endif

    init_pieces();

    for (Square s1 = SQ_A1; s1 <= SQ_MAX; ++s1)
    {
        for (PieceType pt : {BISHOP, ROOK})
            for (Square s2 = SQ_A1; s2 <= SQ_MAX; ++s2)
            {
                if (PseudoAttacks[WHITE][pt][s1] & s2)
                {
                    LineBB[s1][s2] =
                      (attacks_bb(WHITE, pt, s1, 0) & attacks_bb(WHITE, pt, s2, 0)) | s1 | s2;
                    BetweenBB[s1][s2] = (attacks_bb(WHITE, pt, s1, square_bb(s2))
                                         & attacks_bb(WHITE, pt, s2, square_bb(s1)));
                }
                BetweenBB[s1][s2] |= s2;
            }
    }
}

namespace {

// init_magics() computes all rook and bishop attacks at startup. Magic
// bitboards are used to look up attacks of sliding pieces. As a reference see
// www.chessprogramming.org/Magic_Bitboards. In particular, here we use the so
// called "fancy" approach.

template<MovementType MT>
#ifdef PRECOMPUTED_MAGICS
void init_magics(Bitboard                        table[],
                 Magic                           magics[],
                 const std::map<Direction, int>& directions,
                 const Bitboard                  magicsInit[]) {
#else
void init_magics(Bitboard table[], Magic magics[], const std::map<Direction, int>& directions) {
#endif

    // Optimal PRNG seeds to pick the correct magics in the shortest time
#ifndef PRECOMPUTED_MAGICS
    #ifdef LARGEBOARDS
    int seeds[][RANK_NB] = {{734, 10316, 55013, 32803, 12281, 15100, 16645, 255, 346, 89123},
                            {734, 10316, 55013, 32803, 12281, 15100, 16645, 255, 346, 89123}};
    #else
    int seeds[][RANK_NB] = {{8977, 44560, 54343, 38998, 5731, 95205, 104912, 17020},
                            {728, 10316, 55013, 32803, 12281, 15100, 16645, 255}};
    #endif
#endif

    Bitboard* occupancy = new Bitboard[1 << (FILE_NB + RANK_NB - 4)];
    Bitboard* reference = new Bitboard[1 << (FILE_NB + RANK_NB - 4)];
    Bitboard  edges, b;
    int*      epoch = new int[1 << (FILE_NB + RANK_NB - 4)]();
    int       cnt = 0, size = 0;

    for (Square s = SQ_A1; s <= SQ_MAX; ++s)
    {
        // Board edges are not considered in the relevant occupancies
        edges = ((Rank1BB | rank_bb(RANK_MAX)) & ~rank_bb(s))
              | ((FileABB | file_bb(FILE_MAX)) & ~file_bb(s));

        // Given a square 's', the mask is the bitboard of sliding attacks from
        // 's' computed on an empty board. The index must be big enough to contain
        // all the attacks for each possible subset of the mask and so is 2 power
        // the number of 1s of the mask. Hence we deduce the size of the shift to
        // apply to the 64 or 32 bits word to get the index.
        Magic& m = magics[s];
        // The mask for hoppers is unlimited distance, even if the hopper is limited distance (e.g., grasshopper)
        m.mask = (MT == LAME_LEAPER               ? lame_leaper_path(directions, s)
                  : sliding_attack < MT == HOPPER ? HOPPER_RANGE
                                                  : MT > (directions, s, 0))
               & ~edges;
#ifdef LARGEBOARDS
        m.shift = 128 - popcount(m.mask);
#else
        m.shift = (Is64Bit ? 64 : 32) - popcount(m.mask);
#endif

        // Set the offset for the attacks table of the square. We have individual
        // table sizes for each square with "Fancy Magic Bitboards".
        m.attacks = s == SQ_A1 ? table : magics[s - 1].attacks + size;

        // Use Carry-Rippler trick to enumerate all subsets of masks[s] and
        // store the corresponding sliding attack bitboard in reference[].
        b = size = 0;
        do
        {
            occupancy[size] = b;
            reference[size] = MT == LAME_LEAPER ? lame_leaper_attack(directions, s, b)
                                                : sliding_attack<MT>(directions, s, b);

            if (HasPext)
                m.attacks[pext(b, m.mask)] = reference[size];

            size++;
            b = (b - m.mask) & m.mask;
        } while (b);

        if (HasPext)
            continue;

#ifndef PRECOMPUTED_MAGICS
        PRNG rng(seeds[Is64Bit][rank_of(s)]);
#endif

        // Find a magic for square 's' picking up an (almost) random number
        // until we find the one that passes the verification test.
        for (int i = 0; i < size;)
        {
            for (m.magic = 0; popcount((m.magic * m.mask) >> (SQUARE_NB - FILE_NB)) < FILE_NB - 2;)
            {
#ifdef LARGEBOARDS
    #ifdef PRECOMPUTED_MAGICS
                m.magic = magicsInit[s];
    #else
                m.magic = (rng.sparse_rand<Bitboard>() << 64) ^ rng.sparse_rand<Bitboard>();
    #endif
#else
                m.magic = rng.sparse_rand<Bitboard>();
#endif
            }

            // A good magic must map every possible occupancy to an index that
            // looks up the correct sliding attack in the attacks[s] database.
            // Note that we build up the database for square 's' as a side
            // effect of verifying the magic. Keep track of the attempt count
            // and save it in epoch[], little speed-up trick to avoid resetting
            // m.attacks[] after every failed attempt.
            for (++cnt, i = 0; i < size; ++i)
            {
                unsigned idx = m.index(occupancy[i]);

                if (epoch[idx] < cnt)
                {
                    epoch[idx]     = cnt;
                    m.attacks[idx] = reference[i];
                }
                else if (m.attacks[idx] != reference[i])
                    break;
            }
        }
    }

    delete[] occupancy;
    delete[] reference;
    delete[] epoch;
}
}

}  // namespace Stockfish
