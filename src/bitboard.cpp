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
#include <array>
#include <bitset>
#include <map>
#include <memory>
#include <tuple>

#include "bitboard.h"
#ifndef HUGEBOARDS
    #include "magic.h"
#endif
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

bool JoinedBoard;

#ifdef HUGEBOARDS
Bitboard  RayBB[RAY_NB][SQUARE_NB];
bool      RayUp[RAY_NB];
LameLeaps LameLeapsOf[4][SQUARE_NB];
#else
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
#endif

namespace {

#ifndef HUGEBOARDS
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

#ifndef HUGEBOARDS
template<MovementType MT>
    #ifdef PRECOMPUTED_MAGICS
void init_magics(Bitboard                        table[],
                 Magic                           magics[],
                 const std::map<Direction, int>& directions,
                 const Bitboard                  magicsInit[]);
    #else
void init_magics(Bitboard table[], Magic magics[], const std::map<Direction, int>& directions);
    #endif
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

#ifdef HUGEBOARDS
// init_rays() finds where the pieces look on boards that are too large for magics
void init_rays() {
    const std::map<Direction, int>* groups[] = {&RookDirectionsV, &RookDirectionsH,
                                                &BishopDirections, &HorseDirections};
    int                             ray      = 0;
    for (const auto* group : groups)
        for (const auto& [d, _] : *group)
        {
            RayUp[ray] = d > 0;
            for (Square s = SQ_A1; s <= SQ_MAX; ++s)
                RayBB[ray][s] = sliding_attack<RIDER>({{d, 0}}, s, 0);
            ray++;
        }
    assert(ray == RAY_NB);

    const std::map<Direction, int>* leaps[] = {&LameDabbabaDirections, &HorseDirections,
                                               &ElephantDirections, &JanggiElephantDirections};
    for (int kind = 0; kind < 4; kind++)
        for (Square s = SQ_A1; s <= SQ_MAX; ++s)
            for (const auto& [d, _] : *leaps[kind])
            {
                const Square to = s + d;
                if (!is_ok(to) || distance(s, to) >= 4)
                    continue;
                LameLeaps& l   = LameLeapsOf[kind][s];
                l.to[l.size]   = square_bb(to);
                l.path[l.size] = lame_leaper_path(d, s);
                l.size++;
            }
}
#else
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
#endif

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

    std::string edge = "+";
    for (File f = FILE_A; f <= FILE_MAX; ++f)
        edge += "---+";
    std::string s = edge + "\n";

    for (Rank r = RANK_MAX; r >= RANK_1; --r)
    {
        for (File f = FILE_A; f <= FILE_MAX; ++f)
            s += b & make_square(f, r) ? "| X " : "|   ";

        s += "| " + std::to_string(1 + r) + "\n" + edge + "\n";
    }
    for (File f = FILE_A; f <= FILE_MAX; ++f)
        s += std::string(f ? "   " : "  ") + char('a' + f);
    s += "\n";

    return s;
}

namespace {

const std::vector<MovePattern>* extendedPatterns[PIECE_TYPE_NB];
int                             extendedMaxFile, extendedMaxRank;
bool                            wrapFiles, wrapRanks, globe;
Bitboard                        removedSquares;

void init_distances() {
    for (Square s1 = SQ_A1; s1 <= SQ_MAX; ++s1)
        for (Square s2 = SQ_A1; s2 <= SQ_MAX; ++s2)
            SquareDistance[s1][s2] = std::max(distance<File>(s1, s2), distance<Rank>(s1, s2));
}

int wrapped(int n, int size) { return ((n % size) + size) % size; }

// Globe has the squares of a board around a ball: the six sides of a cube with n x n squares each.
// They are numbered like those of its net in LarkCity, without the gaps. The net has 4n files
// for the four sides of a belt and, above and below each of these, a quarter of the upper and
// lower side. Where a line passes a corner of the cube, it ends, as it would lead to
// different squares to the left and to the right of that.
struct Globe {
    struct Cell {
        std::array<int, 4> corners;  // counterclockwise, from the lower right one
        std::array<int, 4> next;     // the squares to the right, above, to the left and below
        std::array<int, 4> entry;    // which of their sides that is
    };
    struct Steps {
        std::vector<Square> line[SQUARE_NB];  // where the same step leads again and again
        Bitboard            path[SQUARE_NB];  // what is on the way of a leap
        bool                open[SQUARE_NB];  // whether all of that exists
    };
    std::vector<Cell>     cells;
    std::map<Step, Steps> steps;

    void init(int n) {
        cells.clear();
        steps.clear();
        const int cap = (n + 1) / 2;
        using Vector  = std::array<int, 3>;
        // Coordinates are doubled, so that the cube goes from -n to n
        auto add = [&](const Vector& middle, const Vector& right, const Vector& up) {
            constexpr int ways[4][2] = {{1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
            Cell          c;
            for (int i = 0; i < 4; i++)
            {
                int key = 0;
                for (int axis = 0; axis < 3; axis++)
                    key = key * 64 + middle[axis] + ways[i][0] * right[axis] + ways[i][1] * up[axis]
                        + 32;
                c.corners[i] = key;
            }
            cells.push_back(c);
        };
        constexpr int outs[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
        for (int y = 0; y < n + 2 * cap; y++)
            for (int x = 0; x < 4 * n; x++)
            {
                const int    side = x / n, i = x % n;
                const int    ox = outs[side][0], oz = outs[side][1];
                const Vector right = {oz, 0, -ox};
                auto         at    = [&](int far, int height) {
                    return Vector{right[0] * (2 * i + 1 - n) + ox * far, height,
                                  right[2] * (2 * i + 1 - n) + oz * far};
                };
                const bool belt = y >= cap && y < cap + n;
                const int  r    = y < cap ? cap - 1 - y : y - cap - n;
                // The square in the middle of a side belongs to the files next to the middle
                const bool middle = n % 2 == 1 && r == cap - 1 && i == r;
                if (belt)
                    add(at(n, 2 * (y - cap) + 1 - n), right, {0, 1, 0});
                else if (y < cap && ((r < i && i <= n - 1 - r) || (middle && side == 2)))
                    add(at(n - 1 - 2 * r, -n), right, {ox, 0, oz});
                else if (y > cap && ((r <= i && i <= n - 2 - r) || (middle && side == 1)))
                    add(at(n - 1 - 2 * r, n), right, {-ox, 0, -oz});
            }
        std::map<std::pair<int, int>, std::pair<int, int>> sides;
        for (int s = 0; s < int(cells.size()); s++)
            for (int i = 0; i < 4; i++)
                sides[{cells[s].corners[i], cells[s].corners[(i + 1) % 4]}] = {s, i};
        for (Cell& c : cells)
            for (int i = 0; i < 4; i++)
                std::tie(c.next[i], c.entry[i]) = sides[{c.corners[(i + 1) % 4], c.corners[i]}];
    }

    static Square square(int cell) {
        const int files = pieceMap.maxFile + 1;
        return make_square(File(cell % files), Rank(cell / files));
    }

    static int cell(Square s) { return rank_of(s) * (pieceMap.maxFile + 1) + file_of(s); }

    // follow() crosses the sides that a straight line would cross on an endless board. Through
    // corners, it goes sideways or up first.
    int follow(int from, int dx, int dy, bool sidewaysFirst) const {
        const int x = std::abs(dx), y = std::abs(dy);
        int       at = from, last = 0, side = 0;
        for (int i = 0, j = 0; i < x || j < y;)
        {
            const int  a = (2 * i + 1) * y, b = (2 * j + 1) * x;
            const bool sideways = j == y || (i < x && (a < b || (a == b && sidewaysFirst)));
            const int  way      = sideways ? (dx > 0 ? 0 : 2) : (dy > 0 ? 1 : 3);
            side                = i + j ? (side + way - last + 6) % 4 : way;
            sideways ? i++ : j++;
            last          = way;
            const Cell& c = cells[at];
            at            = c.next[side];
            side          = c.entry[side];
        }
        return at;
    }

    Square to(Square from, int dx, int dy) const {
        const int at = follow(cell(from), dx, dy, true);
        return at == follow(cell(from), dx, dy, false) ? square(at) : SQ_NONE;
    }

    // prepare() finds where a step leads. Threads only read that.
    void prepare(const Step& s) {
        if (steps.count(s) || s == Step(0, 0))
            return;
        Steps&    all = steps[s];
        const int x = std::abs(s.first), y = std::abs(s.second);
        const int sx = (s.first > 0) - (s.first < 0), sy = (s.second > 0) - (s.second < 0);
        for (int i = 0; i < int(cells.size()); i++)
        {
            const Square from = square(i);
            for (int n = 1; n < 4 * int(cells.size()); n++)
            {
                const Square next = to(from, n * s.first, n * s.second);
                if (next == SQ_NONE || next == from)
                    break;
                all.line[from].push_back(next);
            }
            // First straight, then diagonally
            all.path[from] = 0;
            all.open[from] = true;
            int fx = 0, fy = 0;
            for (int n = 1; n < std::max(x, y); n++)
            {
                const bool straight = n <= std::abs(x - y);
                fx += straight && x < y ? 0 : sx;
                fy += straight && x > y ? 0 : sy;
                const Square over = to(from, fx, fy);
                if (over == SQ_NONE)
                    all.open[from] = false;
                else
                    all.path[from] |= over;
            }
        }
    }

    // prepare_distances() counts the steps of a king.
    void prepare_distances() const {
        const int size = cells.size();
        for (int from = 0; from < size; from++)
        {
            std::vector<int> king(size, -1), list{from};
            king[from] = 0;
            for (std::size_t n = 0; n < list.size(); n++)
                for (int other = 0; other < size; other++)
                    if (king[other] < 0 && touch(list[n], other))
                    {
                        king[other] = king[list[n]] + 1;
                        list.push_back(other);
                    }
            for (int other = 0; other < size; other++)
                SquareDistance[square(from)][square(other)] = king[other];
        }
    }

    bool touch(int a, int b) const {
        for (int p : cells[a].corners)
            for (int q : cells[b].corners)
                if (p == q)
                    return true;
        return false;
    }
} theGlobe;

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
        if (globe)
        {
            const Globe::Steps& all =
              theGlobe.steps.find(Step(sign * s.first, sign * s.second))->second;
            return leg.lame ? all.open[from] && !(all.path[from] & (occupied | removedSquares))
                            : bool(all.path[from] & occupied & ~removedSquares);
        }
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
                if ((!globe && !advance(f, r, step, sign)) || !can_leap(leg, from, step))
                    continue;
            }
            const std::vector<Square>* line =
              globe ? &theGlobe.steps.find(Step(sign * step.first, sign * step.second))
                         ->second.line[from]
                    : nullptr;
            bool jumped = !leg.hopper;
            for (int n = 1; !leg.max || n <= leg.max; n++)
            {
                if (globe
                      ? n > int(line->size())
                      : !advance(file, rank,
                                 leg.cycle.empty() ? step : leg.cycle[(n - 1) % leg.cycle.size()],
                                 sign))
                    break;
                const Square to = globe ? (*line)[n - 1] : make_square(File(file), Rank(rank));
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

// Lines has the moves of a piece that only walks, slides and leaps, on a board whose edges meet.
// Following them square by square takes long, so they are found once.
struct Lines {
    struct Line {
        std::vector<Square>   squares;
        std::vector<Bitboard> reached;  // up to each of them, without those that are too close
        Bitboard              all  = 0;
        Bitboard              lame = 0;  // what has to be empty for a leap
        int                   targets;
    };
    std::vector<Line> lines[2][SQUARE_NB];  // by whether they are initial

    // What has to be empty for an attack on another square, for each way to get there. Those
    // of the pair n are at starts[n] and the following places until the next start.
    std::vector<Bitboard> ways;
    std::vector<int>      starts;

    static bool knows(const MovePattern& p) {
        const MoveLeg& leg = p.legs[0];
        return p.legs.size() == 1 && leg.cycle.empty() && !leg.hopper && !leg.grasshopper
            && !leg.leapHurdle && !leg.skipFirst && !leg.shot && !leg.ride && !leg.anywhere
            && !(leg.targets & ~(TARGET_EMPTY | TARGET_ENEMY));
    }

    void add(const MovePattern& p, const Step& step, Square from, int sign) {
        const MoveLeg& leg = p.legs[0];
        const int      dx = sign * step.first, dy = sign * step.second;
        Line           l;
        l.targets = leg.targets;
        // Where n times a step leads
        auto at = [&](int x, int y) {
            if (globe)
                return theGlobe.to(from, x, y);
            x += file_of(from);
            y += rank_of(from);
            x = wrapFiles ? wrapped(x, extendedMaxFile + 1) : x;
            y = wrapRanks ? wrapped(y, extendedMaxRank + 1) : y;
            return x < 0 || x > extendedMaxFile || y < 0 || y > extendedMaxRank
                   ? SQ_NONE
                   : make_square(File(x), Rank(y));
        };
        if (leg.lame)
        {
            // First straight, then diagonally
            const int x = std::abs(dx), y = std::abs(dy);
            int       fx = 0, fy = 0;
            for (int n = 1; n < std::max(x, y); n++)
            {
                const bool straight = n <= std::abs(x - y);
                fx += straight && x < y ? 0 : (dx > 0) - (dx < 0);
                fy += straight && x > y ? 0 : (dy > 0) - (dy < 0);
                const Square over = at(fx, fy);
                if (over == SQ_NONE || (removedSquares & over))
                    return;
                l.lame |= over;
            }
        }
        for (int n = 1; !leg.max || n <= leg.max; n++)
        {
            const Square to = at(n * dx, n * dy);
            if (to == SQ_NONE || to == from || (removedSquares & to))
                break;
            l.squares.push_back(to);
            l.reached.push_back((l.reached.empty() ? Bitboard(0) : l.reached.back())
                                | (n >= leg.min ? square_bb(to) : Bitboard(0)));
            l.all |= to;
        }
        if (!l.squares.empty() && l.reached.back())
            lines[p.initial][from].push_back(l);
    }

    void find_ways() {
        for (Square s = SQ_A1; s <= SQ_MAX; ++s)
        {
            std::vector<Bitboard> to[SQUARE_NB];
            for (const auto& list : {lines[0][s], lines[1][s]})
                for (const Line& l : list)
                    if (l.targets & TARGET_ENEMY)
                    {
                        Bitboard before = l.lame;
                        for (std::size_t i = 0; i < l.squares.size(); i++)
                        {
                            if (l.reached[i] & l.squares[i])
                                to[l.squares[i]].push_back(before);
                            before |= l.squares[i];
                        }
                    }
            for (Square t = SQ_A1; t <= SQ_MAX; ++t)
            {
                starts.push_back(ways.size());
                ways.insert(ways.end(), to[t].begin(), to[t].end());
            }
        }
        starts.push_back(ways.size());
    }

    ExtendedMoves moves(Square s, Bitboard occupied, bool initial) const {
        ExtendedMoves moves;
        occupied &= ~square_bb(s);
        for (const Line& l : lines[initial][s])
        {
            if (l.lame & occupied)
                continue;
            std::size_t last = l.squares.size() - 1;
            if (l.all & occupied)
                for (last = 0; !(occupied & l.squares[last]);)
                    last++;
            if (l.targets & TARGET_EMPTY)
                moves.quiets |= l.reached[last];
            if (l.targets & TARGET_ENEMY)
                moves.captures |= l.reached[last];
        }
        return moves;
    }

    bool attacks(Square s, Square to, Bitboard occupied) const {
        const int pair = s * SQUARE_NB + to;
        occupied &= ~square_bb(s);
        for (int i = starts[pair]; i < starts[pair + 1]; i++)
            if (!(ways[i] & occupied))
                return true;
        return false;
    }
};

std::unique_ptr<Lines> lines[COLOR_NB][PIECE_TYPE_NB];

void find_lines(PieceType pt) {
    for (Color c : {WHITE, BLACK})
        lines[c][pt].reset();
    if (!(wrapFiles || wrapRanks || globe) || extendedPatterns[pt]->empty())
        return;
    for (const MovePattern& p : *extendedPatterns[pt])
        if (!Lines::knows(p))
            return;
    for (Color c : {WHITE, BLACK})
    {
        lines[c][pt] = std::make_unique<Lines>();
        for (File f = FILE_A; f <= extendedMaxFile; ++f)
            for (Rank r = RANK_1; r <= extendedMaxRank; ++r)
                if (!(removedSquares & make_square(f, r)))
                    for (const MovePattern& p : *extendedPatterns[pt])
                        for (const Step& step : p.legs[0].steps)
                            lines[c][pt]->add(p, step, make_square(f, r), c == WHITE ? 1 : -1);
        lines[c][pt]->find_ways();
    }
}

}  // namespace

/// extended_attacks() tests whether a piece with extended notation attacks a square.

bool extended_attacks(
  Color c, PieceType pt, Square s, Square to, Bitboard occupied, Bitboard own, bool initial) {
    if (lines[c][pt])
        return lines[c][pt]->attacks(s, to, occupied);
    ExtendedMoves moves = extended_moves(c, pt, s, occupied, own);
    if (initial)
        moves = moves | extended_moves(c, pt, s, occupied, own, true);
    return (moves.captures | moves.shots) & to;
}

std::vector<Bitboard> extended_ways(Color c, PieceType pt, Square s, Square to, Bitboard occupied) {
    std::vector<Bitboard> found;
    if (lines[c][pt])
    {
        const int pair = s * SQUARE_NB + to;
        for (int i = lines[c][pt]->starts[pair]; i < lines[c][pt]->starts[pair + 1]; i++)
            found.push_back(lines[c][pt]->ways[i] & occupied & ~square_bb(s));
    }
    return found;
}

/// extended_moves() returns the target squares of a piece with extended Betza notation.
/// The squares of own pieces are only relevant for pieces that can pass over them.
/// Initial moves are separate and do not include the other ones.

ExtendedMoves
extended_moves(Color c, PieceType pt, Square s, Bitboard occupied, Bitboard own, bool initial) {
    assert(is_extended(pt));
    if (lines[c][pt])
        return lines[c][pt]->moves(s, occupied, initial);
    return trace_moves(c, pt, s, occupied, own, initial, false);
}

Square globe_step(Color c, Square s) { return theGlobe.to(s, 0, c == WHITE ? 1 : -1); }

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

    if (globe)
        init_distances();  // of the variant before
    globe       = pieceMap.globe;
    JoinedBoard = wrapFiles || wrapRanks || globe;
    if (globe)
    {
        theGlobe.init((pieceMap.maxFile + 1) / 3);
        for (auto const& [pt, pi] : pieceMap)
            for (const MovePattern& pattern : pi->patterns)
                for (const MoveLeg& leg : pattern.legs)
                    for (const Step& s : leg.steps)
                    {
                        theGlobe.prepare(s);
                        theGlobe.prepare(Step(-s.first, -s.second));
                    }
    }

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
        find_lines(pt);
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

    if (globe)
        theGlobe.prepare_distances();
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

    init_distances();

#ifdef HUGEBOARDS
    init_rays();
#elif defined(PRECOMPUTED_MAGICS)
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

#ifndef HUGEBOARDS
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
#endif

}  // namespace Stockfish
