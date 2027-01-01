#!/bin/bash
# verify the moves on boards that only the build with hugeboards=yes knows. The argument is
# its program.

error()
{
  echo "large boards testing failed on line $1"
  exit 1
}
trap 'error ${LINENO}' ERR

echo "large boards testing started"
engine=${1:-./stockfish}

perft()
{
  printf '%s\n' "setoption name VariantPath value ../tests/large.ini" \
    "setoption name UCI_Variant value $1" "position $2" "go perft $3" quit \
    | timeout 60 "$engine" 2> /dev/null
}

nodes()
{
  perft "$1" "$2" "$3" | grep -q "Nodes searched: $4\$"
}

# LarkCity's own rules count the same positions
nodes globe5 startpos 3 58982
nodes globe6 startpos 3 425266
nodes large startpos 3 358539

# Squares en passant can have ranks with two digits
fen="k17/18/18/3Pp13/18/18/18/18/18/18/18/18/18/K17"
perft large "fen $fen w - e12 0 1" 1 | grep -q "^d11e12: 1"
perft large "fen $fen w - - 0 1" 1 | grep -q "^d11d12"
! perft large "fen $fen w - - 0 1" 1 | grep -q "^d11e12"

# Games with the same rules on usual boards have the same moves as in other builds
nodes chess startpos 4 197281
nodes crazyhouse startpos 4 197281
nodes xiangqi startpos 3 79666
nodes shogi startpos 3 25470

# A move has no room for walls or gates
! perft duck startpos 1 | grep -q "info string variant duck "

echo "large boards testing OK"
