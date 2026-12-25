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

// Parser for extended Betza notation, see the documentation in variants.ini.
// Pieces that only use the basic notation are handled in piece.cpp.

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "types.h"
#include "piece.h"

namespace Stockfish {

namespace {

const std::string VERTICAL   = "fbv";
const std::string HORIZONTAL = "lrs";
const std::string DIRECTIONS = "fbvlrsh";
const std::string TARGETS    = "mcduw";
const std::string MODIFIERS  = "mcduweipnfblrvshaxogjyzq";

// The atoms in the form of the shorter and longer part of the leap
const std::map<char, Step> ATOMS = {{'W', {0, 1}}, {'F', {1, 1}}, {'D', {0, 2}}, {'N', {1, 2}},
                                    {'A', {2, 2}}, {'H', {0, 3}}, {'C', {1, 3}}, {'L', {1, 3}},
                                    {'Z', {2, 3}}, {'J', {2, 3}}, {'G', {3, 3}}};

// The first error of the notation that is currently parsed, as there are no exceptions
thread_local std::string firstError;

void fail(const std::string& error) {
    if (firstError.empty())
        firstError = error;
}

bool failed() { return !firstError.empty(); }

// One leg as it is written
struct LegSpec {
    std::string       mods;
    std::vector<Step> bases;
    int               range    = 1;
    int               least    = 0;      // the shortest distance of ranges like 3:6
    bool              again    = false;  // follows an "a"
    bool              more     = false;  // precedes an "a"
    bool              anywhere = false;  // the atom U, which has no steps

    bool has(char c) const { return mods.find(c) != std::string::npos; }
    bool has(const std::string& s) const { return mods.find(s) != std::string::npos; }
    bool has_any(const std::string& s) const { return mods.find_first_of(s) != std::string::npos; }
};

bool contains(const std::string& s, char c) { return c && s.find(c) != std::string::npos; }

std::string without(std::string s, const std::string& letters) {
    s.erase(std::remove_if(s.begin(), s.end(), [&](char c) { return contains(letters, c); }),
            s.end());
    return s;
}

bool is_straight(Step s) { return !s.first || !s.second; }
bool is_oblique(Step s) { return !is_straight(s) && std::abs(s.first) != std::abs(s.second); }

// All distinct rotations and reflections of a step
std::vector<Step> symmetric(Step base) {
    std::vector<Step> steps;
    for (Step w : {base, Step(base.second, base.first)})
        for (Step sign : {Step(1, 1), Step(1, -1), Step(-1, 1), Step(-1, -1)})
        {
            Step s(w.first * sign.first, w.second * sign.second);
            if (std::find(steps.begin(), steps.end(), s) == steps.end())
                steps.push_back(s);
        }
    return steps;
}

bool is_toward(char c, int forward, int right) {
    switch (c)
    {
    case 'f' :
        return forward > 0;
    case 'b' :
        return forward < 0;
    case 'v' :
        return forward != 0;
    case 'r' :
        return right > 0;
    case 'l' :
        return right < 0;
    default :
        return right != 0;
    }
}

// Two letters for different axes that follow each other belong together
bool is_pair(char c, char next) {
    return (contains(VERTICAL, c) && contains(HORIZONTAL, next))
        || (contains(HORIZONTAL, c) && contains(VERTICAL, next));
}

// Tests whether the directional modifiers allow a step, which has to be one of symmetric(base).
// Mixed means that it is one of several kinds of steps, such as those of a king.
bool is_allowed(Step s, Step base, const std::string& mods, bool mixed) {
    int  x = std::abs(s.first), y = std::abs(s.second);
    auto toward = [&](char c) { return is_toward(c, s.second, s.first); };
    // Does the longer part of the step go in this direction?
    auto longer = [&](char c) {
        return (contains(VERTICAL, c) ? y : x) == base.second && toward(c);
    };
    bool any = false, allowed = false;
    for (std::string::size_type i = 0; i < mods.size(); i++)
    {
        char c    = mods[i];
        char next = i + 1 < mods.size() ? mods[i + 1] : 0;
        if (!contains(DIRECTIONS, c))
            continue;
        any = true;
        if ((next == 'h' && contains("fblr", c)) || (c == 'h' && contains("lr", next)))
        {
            if (!is_oblique(base))
                fail("modifier h is only supported for oblique leaps");
            allowed |=
              c == 'h' ? ((s.first * s.second > 0) == (y > x)) == (next == 'r') : toward(c);
            i++;
        }
        else if (c == 'h')
            fail("modifier h is only supported next to f, b, l and r");
        else if (is_pair(c, next))
        {
            allowed |= is_straight(base) ? (mixed ? longer(next) : toward(c) || toward(next))
                     : base.first == base.second ? toward(c) && toward(next)
                                                 : longer(next) && toward(c);
            i++;
        }
        else
        {
            if (next == c)
                i++;
            allowed |= longer(c);
        }
    }
    return allowed || !any;
}

// Tests whether a step can follow another one. The letters are relative to the previous step.
bool is_turn_allowed(Step prev, Step s, const std::string& letters, bool mixed) {
    int  ahead = s.first * prev.first + s.second * prev.second;
    int  right = s.first * prev.second - s.second * prev.first;
    bool back  = !right && ahead < 0;
    if (letters.empty())
        return !back;
    if (letters == "vs" || letters == "sv")
        return true;
    if (letters == "b" && (mixed || is_oblique(s)))
        return back;
    if (is_oblique(prev) && is_oblique(s) && letters == "f")
    {
        // The longer parts have to go in the same direction
        bool horizontal = std::abs(s.first) > std::abs(s.second);
        return horizontal == (std::abs(prev.first) > std::abs(prev.second))
            && (horizontal ? s.first * prev.first : s.second * prev.second) > 0;
    }
    if (is_oblique(prev) || is_oblique(s))
    {
        fail("legs next to oblique leaps only support the directions f, b and vs");
        return false;
    }
    if (contains(letters, 'h'))
        fail("modifier h is only supported in the first leg");
    bool straight = !ahead || !right;
    bool allowed  = false;
    for (std::string::size_type i = 0; i < letters.size(); i++)
    {
        char c    = letters[i];
        char next = i + 1 < letters.size() ? letters[i + 1] : 0;
        if (is_pair(c, next))
        {
            if (straight && !mixed)
                fail("turning by 45 degrees requires another kind of step");
            allowed |= !straight && is_toward(c, ahead, right) && is_toward(next, ahead, right);
            i++;
        }
        else
        {
            if (next == c)
                i++;
            allowed |= is_toward(c, ahead, right) && (straight || !mixed);
        }
    }
    return allowed;
}

// What can be on the last square of a leg
int leg_targets(const LegSpec& spec) {
    bool plain = !spec.has_any(TARGETS);
    return (plain || spec.has('m') ? TARGET_EMPTY : 0) | (plain || spec.has('c') ? TARGET_ENEMY : 0)
         | (spec.has('d') ? TARGET_FRIEND : 0) | (spec.has('u') ? TARGET_SWAP : 0)
         | (spec.has('w') ? TARGET_ENEMY_SWAP : 0);
}

// Creates a single leg without anything that depends on other legs
MoveLeg make_leg(Step base, const LegSpec& spec, bool mixed) {
    MoveLeg leg;
    leg.max     = spec.range;
    leg.targets = leg_targets(spec);
    for (Step s : symmetric(base))
        if (is_allowed(s, base, spec.mods, mixed))
            leg.steps.push_back(s);
    if (leg.steps.empty())
        fail("modifiers " + spec.mods + " leave no directions");

    leg.hopper      = spec.has_any("pg");
    leg.grasshopper = spec.has('g');
    if (leg.hopper && spec.has('n'))
        fail("modifier n can not be combined with p or g");
    if (leg.hopper && spec.range == 1)
        fail("modifiers p and g require a slide");
    if (leg.grasshopper && spec.has('p'))
        fail("modifiers g and p can not be combined");
    if (spec.has('j'))
    {
        if (leg.hopper || spec.has('n'))
            fail("modifier j can not be combined with p, g or n");
        if (spec.range == 1 && base.second > 1 && !is_oblique(base))
            leg.leapHurdle = true;
        else if (spec.range != 1 && base.second == 1)
        {
            leg.skipFirst = true;
            leg.min       = 2;
        }
        else
            fail("modifier j requires a slide or a straight or diagonal leap");
    }
    if (spec.has('n'))
    {
        if (spec.range != 1 || base.second < 2)
            fail("modifier n requires a single leap");
        leg.lame = true;
    }
    return leg;
}

// Oblique leaps that follow each other in a circle
std::vector<Step> circle(Step first, bool clockwise) {
    std::vector<Step> cycle = {first};
    while (cycle.size() < 8)
    {
        Step s = cycle.back();
        // Every step is the reflection of the last one either in a diagonal or in a straight line
        Step diagonal =
          s.first * s.second < 0 ? Step(-s.second, -s.first) : Step(s.second, s.first);
        Step straight    = std::abs(s.first) > std::abs(s.second) ? Step(s.first, -s.second)
                                                                  : Step(-s.first, s.second);
        bool isClockwise = s.first * diagonal.second < s.second * diagonal.first;
        cycle.push_back(isClockwise == clockwise ? diagonal : straight);
    }
    return cycle;
}

// Crooked (z) and circular (q) slides
std::vector<MovePattern> bent_patterns(const LegSpec& spec) {
    bool circular = spec.has('q');
    if (spec.has_any("xopngjyie") || spec.has('z') == circular || spec.least)
        fail("modifiers z and q can only be combined with m, c, d, u, w and directions");
    LegSpec plain                     = spec;
    plain.mods                        = without(spec.mods, "zq");
    std::vector<MovePattern> patterns = {};
    for (Step base : spec.bases)
    {
        if (circular != is_oblique(base) || (!circular && spec.range == 1))
        {
            fail("modifier z requires a slide such as B, and q an oblique leap");
            break;
        }
        MoveLeg leg = make_leg(base, plain, spec.bases.size() > 1);
        if (circular && (spec.range <= 1 || spec.range > 7))
            leg.max = 7;  // the eighth step would lead back
        for (Step first : leg.steps)
            for (bool right : {true, false})
            {
                MovePattern p;
                p.legs.push_back(leg);
                p.legs[0].steps = {first};
                p.legs[0].cycle = circular ? circle(first, right)
                                : right
                                  ? std::vector<Step>{first, Step(first.second, -first.first)}
                                  : std::vector<Step>{first, Step(-first.second, first.first)};
                patterns.push_back(p);
            }
    }
    return patterns;
}

// Creates one leg out of several, and the possible turns after the previous leg
MoveLeg make_leg(const LegSpec& original, int index, int count, const MovePattern& previous) {
    LegSpec spec = original;
    if (spec.has_any("zq"))
        fail("modifiers z and q are not supported in moves with several legs");
    if (spec.has('e') && count > 1)
        fail("modifier e is not supported in moves with several legs");
    if (spec.has('i') && index)
        fail("modifier i has to be in the first leg");
    if (spec.has_any("uw") && index < count - 1)
        fail("modifiers u and w are only supported in the last leg");

    // Stops on occupied squares
    bool hurdle =
      !spec.has('x') && ((spec.more && spec.has('p')) || (index < count - 1 && spec.has('g')));
    if (hurdle)
        spec.mods = without(spec.mods, "pg");
    bool onlyHurdle = hurdle && !spec.has_any("mcdy");
    spec.mods       = without(spec.mods, "y");

    // Shots
    bool shot = spec.has('x'), overAll = spec.has("pp");
    if (shot)
    {
        if (count > 1)
            fail("shots are not supported in moves with several legs");
        if (spec.has_any("nj"))
            fail("modifier x can not be combined with n or j");
        spec.mods = "c" + without(spec.mods, overAll ? "xp" : "x");
    }
    else if (overAll)
        fail("pp is only supported for shots");

    // Passing over own pieces
    RideType ride = spec.has("oo") ? RIDE_ALL : spec.has('o') ? RIDE_ADJACENT : NO_RIDE;
    if (ride)
    {
        if (std::count(spec.mods.begin(), spec.mods.end(), 'o') != (ride == RIDE_ALL ? 2 : 1))
            fail("modifier o can only be used as o or oo");
        if (spec.has_any("pn") || overAll)
            fail("modifier o can not be combined with p or n");
        if (spec.range == 1)
            fail("modifier o requires more than a single step");
        spec.mods = without(spec.mods, "o");
    }
    if (spec.least && spec.has('n'))
        fail("ranges can not be combined with n");

    std::string directions = "";
    if (index)
    {
        for (char c : spec.mods)
            if (contains(DIRECTIONS, c))
                directions += c;
        spec.mods = without(spec.mods, DIRECTIONS);
    }
    // Stops on the way are on empty squares by default
    if (index < count - 1 && !spec.has_any("mcd"))
        spec.mods = "m" + spec.mods;

    // Repeated straight or diagonal steps can turn by 45 degrees, and then change their kind
    bool turns = spec.again && spec.bases.size() == 1 && !is_oblique(spec.bases[0]);
    if (turns)
        spec.bases = {Step(0, spec.bases[0].second),
                      Step(spec.bases[0].second, spec.bases[0].second)};

    MoveLeg leg;
    for (std::size_t i = 0; i < spec.bases.size(); i++)
    {
        MoveLeg part = make_leg(spec.bases[i], spec, spec.bases.size() > 1);
        if (i)
            leg.steps.insert(leg.steps.end(), part.steps.begin(), part.steps.end());
        else
            leg = part;
    }
    if (leg.steps.size() > MAX_LEG_STEPS)
        fail("too many different steps");
    if (hurdle)
        leg.targets = TARGET_HURDLE | (onlyHurdle ? 0 : leg.targets);
    leg.shot        = shot;
    leg.shotOverAll = overAll;
    leg.ride        = ride;
    if (spec.least)
        leg.min = std::max(leg.min, spec.least);

    if (index)
    {
        bool any = false;
        for (Step prev : previous.legs.back().steps)
        {
            std::vector<int> allowed;
            for (std::size_t i = 0; i < leg.steps.size(); i++)
            {
                Step s = leg.steps[i];
                // Without a direction between two others, the kind of step remains
                if (turns && (directions.empty() || directions == "vs" || directions == "sv")
                    && is_straight(s) != is_straight(prev))
                    continue;
                if (is_turn_allowed(prev, s, directions, spec.bases.size() > 1))
                    allowed.push_back(int(i));
            }
            any |= !allowed.empty();
            leg.turns.push_back(allowed);
        }
        if (!any)
            fail("modifiers " + original.mods + " leave no directions");
    }
    return leg;
}

// Moves have at most one captured piece, which has to be on the final square unless it is a shot.
// The only exception that can be represented is to capture an adjacent piece and to return,
// since that is the same as a shot.
void check_captures(MovePattern& pattern) {
    auto& legs = pattern.legs;
    for (std::size_t i = 0; i + 1 < legs.size(); i++)
    {
        if (!(legs[i].targets & (TARGET_ENEMY | TARGET_FRIEND)))
            continue;
        bool returns = legs.size() == 2 && legs[0].targets == TARGET_ENEMY && legs[0].min == 1
                    && legs[0].max == 1 && legs[1].min == 1 && legs[1].max == 1 && !legs[0].lame
                    && !legs[1].lame && !legs[0].leapHurdle && !legs[1].leapHurdle
                    && (legs[1].targets & TARGET_EMPTY);
        for (std::size_t j = 0; returns && j < legs[0].steps.size(); j++)
        {
            const Step& s = legs[0].steps[j];
            returns       = legs[1].turns[j].size() == 1
                   && legs[1].steps[legs[1].turns[j][0]] == Step(-s.first, -s.second);
        }
        if (!returns)
        {
            fail("captures before the last leg are not supported, except to return");
            return;
        }
        legs.pop_back();
        legs[0].targets = TARGET_ENEMY;
        legs[0].shot    = true;
    }
}

// Moves that end where they started would be passes, so make sure that there are none
void check_passes(const MovePattern& pattern) {
    typedef std::tuple<std::size_t, int, Step> Stop;  // the leg, its step and the square
    std::set<Stop>                             seen;
    std::vector<Stop>                          stops = {Stop(0, 0, Step(0, 0))};
    while (!stops.empty())
    {
        auto [index, prev, square] = stops.back();
        stops.pop_back();
        const MoveLeg& leg  = pattern.legs[index];
        bool           last = index + 1 == pattern.legs.size();
        for (std::size_t i = 0; i < (index ? leg.turns[prev].size() : leg.steps.size()); i++)
        {
            int  dir  = index ? leg.turns[prev][i] : int(i);
            Step step = leg.steps[dir];
            int  max  = leg.max && !leg.hopper ? leg.max : FILE_NB;
            for (int n = leg.min; n <= max; n++)
            {
                Step to(square.first + n * step.first, square.second + n * step.second);
                if (std::max(std::abs(to.first), std::abs(to.second)) >= FILE_NB)
                    break;
                if (last && to == Step(0, 0) && (leg.targets & TARGET_EMPTY))
                    fail("moves that can end where they started are not supported");
                Stop next(index + 1, dir, to);
                if (!last && seen.insert(next).second)
                    stops.push_back(next);
            }
        }
    }
}

std::vector<MovePattern> make_patterns(const std::vector<LegSpec>& specs) {
    if (specs.size() > MAX_LEGS)
        fail("too many legs");
    for (const LegSpec& spec : specs)
        if (spec.anywhere && (specs.size() > 1 || !without(spec.mods, "mcduwi").empty()))
            fail("U can only be combined with m, c, d, u, w and i");
    if (failed())
        return {};
    const LegSpec&           first = specs[0];
    std::vector<MovePattern> patterns;
    if (first.anywhere)
    {
        MovePattern p;
        p.legs.emplace_back();
        p.legs[0].anywhere = true;
        p.legs[0].targets  = leg_targets(first);
        p.initial          = first.has('i');
        return {p};
    }
    if (specs.size() == 1)
    {
        // Moves that are combined with shots, e.g., mxR for mRxR
        if (first.has('x') && first.has_any(TARGETS))
        {
            LegSpec moves = first, shots = first;
            moves.mods = without(first.mods, "x");
            shots.mods = without(first.mods, TARGETS + "e");
            patterns   = make_patterns({moves});
            for (const auto& p : make_patterns({shots}))
                patterns.push_back(p);
            return patterns;
        }
        if (first.has_any("zq"))
            return bent_patterns(first);
        // Directions of single legs depend on the kind of step
        if (first.bases.size() > 1)
        {
            // Directions are read as if the modifiers for shots and own pieces were not there
            const std::string directions = without(first.mods, first.has("pp") ? "xop" : "xo");
            for (Step base : first.bases)
            {
                LegSpec part = first;
                part.bases   = {base};
                MovePattern p;
                // Keep the meaning of directions for pieces with several kinds of steps
                std::vector<Step> allowed;
                for (Step s : symmetric(base))
                    if (is_allowed(s, base, directions, true))
                        allowed.push_back(s);
                if (allowed.empty())
                    fail("modifiers " + first.mods + " leave no directions");
                part.mods = without(first.mods, DIRECTIONS);
                p.legs.push_back(make_leg(part, 0, 1, p));
                p.legs[0].steps = allowed;
                p.initial       = first.has('i');
                patterns.push_back(p);
            }
            return patterns;
        }
    }
    MovePattern p;
    for (std::size_t i = 0; i < specs.size() && !failed(); i++)
        p.legs.push_back(make_leg(specs[i], int(i), int(specs.size()), p));
    if (failed())
        return {};
    p.initial = first.has('i');
    check_captures(p);
    if (p.legs.size() > 1)
        check_passes(p);
    return {p};
}

class Parser {
   public:
    explicit Parser(const std::string& betza) :
        text(betza) {}

    std::vector<MovePattern> parse() {
        std::vector<MovePattern> patterns;
        if (text == "-")
            return patterns;
        while (idx < text.size() && !failed())
        {
            std::vector<LegSpec> specs;
            do
                read_legs(specs);
            while (idx < text.size() && text[idx] == '-' && ++idx);
            for (const auto& p : make_patterns(specs))
                patterns.push_back(p);
        }
        return patterns;
    }

   private:
    char peek() const { return idx < text.size() ? text[idx] : 0; }

    int read_number() {
        int n = 0;
        for (int digits = 0; isdigit((unsigned char) peek()); idx++)
        {
            if (++digits > 2)
                fail("numbers can have up to two digits");
            n = 10 * n + text[idx] - '0';
        }
        return n;
    }

    Step atom(char c) const {
        const auto& it = ATOMS.find(c);
        if (it != ATOMS.end())
            return it->second;
        fail("unknown atom " + std::string(1, c));
        return Step(0, 1);
    }

    void read_legs(std::vector<LegSpec>& specs) {
        LegSpec spec;
        while (islower((unsigned char) peek()))
            spec.mods += text[idx++];
        for (char c : spec.mods)
            if (!contains(MODIFIERS, c))
                fail("unknown modifier " + std::string(1, c));
        char letter = peek();
        if (!letter)
        {
            fail("missing atom at the end");
            return;
        }
        idx++;
        if (letter == '[')
        {
            for (; peek() && peek() != ']'; idx++)
                for (char c : peek() == 'K' ? std::string("WF") : std::string(1, peek()))
                    if (std::find(spec.bases.begin(), spec.bases.end(), atom(c))
                        == spec.bases.end())
                        spec.bases.push_back(atom(c));
            if (!peek() || spec.bases.empty())
                fail("invalid brackets");
            idx++;
        }
        else if (letter == '(')
        {
            int x = read_number();
            if (peek() != ',')
                fail("leaps need two numbers, e.g., (1,4)");
            idx++;
            int y = read_number();
            if (peek() != ')' || std::max(x, y) < 1 || std::max(x, y) > 11)
                fail("leaps need two numbers, e.g., (1,4)");
            idx++;
            spec.bases = {Step(std::min(x, y), std::max(x, y))};
        }
        else if (letter == 'U')
        {
            spec.anywhere = true;
            if (isdigit((unsigned char) peek()) || peek() == ':' || peek() == 'U')
                fail("U has no range, since it reaches every square");
        }
        else if (contains("KQ", letter))
            spec.bases = {ATOMS.at('W'), ATOMS.at('F')};
        else if (contains("RB", letter))
            spec.bases = {ATOMS.at(letter == 'R' ? 'W' : 'F')};
        else
            spec.bases = {atom(letter)};

        if (letter != '[')
        {
            if (contains("QRB", letter))
                spec.range = 0;
            else if (letter != '(' && peek() == letter)
            {
                spec.range = 0;
                idx++;
            }
            if (isdigit((unsigned char) peek()))
                spec.range = read_number();
            if (peek() == ':')
            {
                idx++;
                spec.least = spec.range;
                spec.range = read_number();
                if (spec.least < 1 || spec.range < spec.least)
                    fail("invalid range");
            }
        }

        // Several legs with the same atom
        std::string mods  = spec.mods;
        int         range = spec.range;
        for (std::string::size_type start = 0, end; start != std::string::npos;)
        {
            end        = mods.find('a', start);
            spec.mods  = mods.substr(start, end == std::string::npos ? end : end - start);
            spec.again = start > 0;
            spec.more  = end != std::string::npos;
            start      = spec.more ? end + 1 : end;
            if (spec.has('y') && !spec.more)
                fail("modifier y requires another leg after it");
            specs.push_back(spec);
            // Switch between leaps and slides
            if (spec.more && spec.has_any("gy"))
                spec.range = spec.range != 1 ? 1 : range != 1 ? range : 0;
        }
    }

    const std::string      text;
    std::string::size_type idx = 0;
};

}  // namespace

/// is_extended_betza() tests whether the notation contains anything that can not be
/// represented by the steps, sliders and hoppers of PieceInfo.

bool is_extended_betza(const std::string& betza) {
    if (betza.find_first_of("Uxojzqadyuw-[(:") != std::string::npos
        || betza.find("pp") != std::string::npos)
        return true;

    // Sliders and hoppers by modality and line
    struct Line {
        std::map<Step, int> slider, hopper;
    };
    std::map<int, Line> lines[2][MOVE_MODALITY_NB];
    // Atoms of leaps, by whether they are lame
    std::string leaps[2];

    for (std::string::size_type i = 0; i < betza.size(); i++)
    {
        LegSpec spec;
        for (; i < betza.size() && islower((unsigned char) betza[i]); i++)
            spec.mods += betza[i];
        if (i >= betza.size())
            break;
        char letter = betza[i];
        if (!contains("WFDNAHLCJZGKRBQ", letter))
            continue;
        // Initial captures, since otherwise only quiet initial moves are generated
        if (spec.has('i') && (spec.has('c') || !spec.has('m')))
            return true;
        bool rider = contains("RBQ", letter), doubled = false;
        spec.range = rider ? 0 : 1;
        if (i + 1 < betza.size() && betza[i + 1] == letter)
        {
            rider = doubled = true;
            spec.range      = 0;
            i++;
        }
        std::string::size_type digits = i + 1;
        while (i + 1 < betza.size() && isdigit((unsigned char) betza[i + 1]))
            i++;
        if (i + 1 > digits)
        {
            // Several digits, no steps, or both a doubled atom and a limit
            if (i + 1 > digits + 1 || betza[digits] == '0' || doubled)
                return true;
            rider      = true;
            spec.range = betza[digits] - '0';
        }
        if (rider && !contains("WFNKRBQ", letter))
            return true;
        if (spec.has('n') && (rider || !contains("NDAZJ", letter)))
            return true;
        bool hopper = spec.has_any("pg");
        if (hopper && letter == 'N')
            return true;
        // Pairs of directions that are only supported for straight steps
        if (!contains("WDHR", letter))
            for (const char* pair : {"vl", "vr", "vs", "sv", "sf", "sb"})
                if (spec.has(pair))
                    return true;
        // The same kind of step with and without n
        if (contains(leaps[!spec.has('n')], letter))
            return true;
        leaps[spec.has('n')] += letter;
        if (!rider && !hopper)
            continue;

        // Sliders and hoppers on the same line share their lookup tables
        std::vector<Step> bases;
        if (contains("KQ", letter))
            bases = {ATOMS.at('W'), ATOMS.at('F')};
        else
            bases = {ATOMS.at(letter == 'R' ? 'W' : letter == 'B' ? 'F' : letter)};
        int limit = spec.has('g') ? -1 : rider ? spec.range : 0;
        for (Step base : bases)
            for (Step s : symmetric(base))
            {
                if (!is_allowed(s, base, spec.mods, bases.size() > 1))
                    continue;
                int key = is_oblique(s) ? 0 : !s.second ? 1 : !s.first ? 2 : 3;
                for (auto modality : {MODALITY_QUIET, MODALITY_CAPTURE})
                    if (spec.has(modality == MODALITY_CAPTURE ? 'c' : 'm') || !spec.has_any("mc"))
                    {
                        Line& line = lines[spec.has('i')][modality][key];
                        auto& map  = hopper ? line.hopper : line.slider;
                        // Hoppers with a limit are only consistent as custom moves
                        if (map.count(s) && map[s] != limit)
                            return true;
                        map[s] = limit;
                    }
            }
    }
    for (auto& initial : lines)
        for (auto& modality : initial)
            for (auto& entry : modality)
            {
                const Line& line = entry.second;
                if (!line.slider.empty() && !line.hopper.empty()
                    && (line.slider.size() != line.hopper.size()
                        || std::any_of(line.slider.begin(), line.slider.end(), [&](const auto& s) {
                               return s.second != 0 || !line.hopper.count(s.first);
                           })))
                    return true;
                // Different types of hoppers on the same line
                bool grasshopper = false, other = false;
                for (const auto& [step, limit] : line.hopper)
                    (limit == -1 ? grasshopper : other) = true;
                if (grasshopper && other)
                    return true;
            }
    return false;
}

/// parse_extended_betza() returns no patterns if there is an error, which
/// betza_error() describes.

std::vector<MovePattern> parse_extended_betza(const std::string& betza) {
    firstError.clear();
    std::vector<MovePattern> patterns = Parser(betza).parse();
    return failed() ? std::vector<MovePattern>() : patterns;
}

std::string betza_error(const std::string& betza) {
    parse_extended_betza(betza);
    return firstError;
}

}  // namespace Stockfish
