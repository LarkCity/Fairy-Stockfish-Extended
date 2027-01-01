/*
  Fairy-Stockfish, a UCI chess variant playing engine derived from Stockfish
  Copyright (C) 2018-2022 Fabian Fichter

  Fairy-Stockfish is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  Fairy-Stockfish is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef PIECE_H_INCLUDED
#define PIECE_H_INCLUDED

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "types.h"
#include "variant.h"

namespace Stockfish {

enum MoveModality {
    MODALITY_QUIET,
    MODALITY_CAPTURE,
    MOVE_MODALITY_NB
};

/// Extended Betza notation describes moves by patterns. Each has one or more legs,
/// i.e., runs of equal steps in one direction, where every leg starts at the end of
/// the previous one. Steps are pairs of files and ranks from the view of white.

enum LegTarget {
    TARGET_EMPTY      = 1,
    TARGET_ENEMY      = 2,
    TARGET_FRIEND     = 4,   // captures own pieces
    TARGET_SWAP       = 8,   // changes places with own pieces
    TARGET_HURDLE     = 16,  // any piece, as a stop between two legs
    TARGET_ENEMY_SWAP = 32   // changes places with enemy pieces
};

enum RideType {
    NO_RIDE,
    RIDE_ADJACENT,
    RIDE_ALL
};

typedef std::pair<int, int> Step;

struct MoveLeg {
    std::vector<Step>             steps;
    std::vector<std::vector<int>> turns;  // possible steps by the step of the previous leg
    std::vector<Step>             cycle;  // successive steps of crooked and circular moves
    int                           min         = 1;  // number of steps
    int                           max         = 1;  // 0 for unlimited
    int                           targets     = 0;
    bool                          hopper      = false;    // jumps over exactly one piece
    bool                          grasshopper = false;    // ends directly behind the hurdle
    bool                          leapHurdle  = false;    // leaps need a piece in between
    bool                          skipFirst   = false;    // ignores the first square of a slide
    bool                          lame        = false;    // leaps can be blocked
    bool                          shot        = false;    // captures without moving
    bool                          shotOverAll = false;    // shoots over any number of pieces
    RideType                      ride        = NO_RIDE;  // passes over own pieces
    bool                          anywhere    = false;  // leaps to every square, without any steps
};

struct MovePattern {
    std::vector<MoveLeg> legs;
    bool                 initial = false;
};

constexpr int MAX_LEGS      = 5;
constexpr int MAX_LEG_STEPS = 64;

/// PieceInfo struct stores information about the piece movements.

struct PieceInfo {
    std::string              name                        = "";
    std::string              betza                       = "";
    std::map<Direction, int> steps[2][MOVE_MODALITY_NB]  = {};
    std::map<Direction, int> slider[2][MOVE_MODALITY_NB] = {};
    std::map<Direction, int> hopper[2][MOVE_MODALITY_NB] = {};
    std::vector<MovePattern> patterns                    = {};  // only for extended notation
};

/// is_extended_betza() tests whether a piece needs the more general but slower move
/// generation. Then betza_error() returns what is wrong or not supported, if anything.
bool                     is_extended_betza(const std::string& betza);
std::string              betza_error(const std::string& betza);
std::vector<MovePattern> parse_extended_betza(const std::string& betza);

/// is_globe_size() tests whether a board has room for the six sides of a cube.
inline bool is_globe_size(File maxFile, Rank maxRank) {
    return (maxFile + 1) % 3 == 0 && (maxFile + 1) / 3 * 2 == maxRank + 1;
}

struct PieceMap: public std::map<PieceType, const PieceInfo*> {
    void init(const Variant* v = nullptr);
    void add(PieceType pt, const PieceInfo* v);
    void clear_all();

    File     maxFile        = FILE_MAX;
    Rank     maxRank        = RANK_MAX;
    bool     wrapFiles      = false;
    bool     wrapRanks      = false;
    Bitboard removedSquares = 0;
    bool     globe          = false;
};

extern PieceMap pieceMap;

inline std::string piece_name(PieceType pt) {
    return is_custom(pt) ? "customPiece" + std::to_string(pt - CUSTOM_PIECES + 1)
                         : pieceMap.find(pt)->second->name;
}

}  // namespace Stockfish

#endif  // #ifndef PIECE_H_INCLUDED
