#!/bin/bash
# verify variants where walls are placed after drops, passes and promotions

error()
{
  echo "walls testing failed on line $1"
  rm -f walls.exp
  exit 1
}
trap 'error ${LINENO}' ERR

echo "walls testing started"

cat << EOF > walls.exp
   set timeout 30
   lassign \$argv var pos depth result
   spawn ./stockfish
   send "setoption name VariantPath value ../tests/walls.ini\\n"
   send "setoption name UCI_Variant value \$var\\n"
   send "position \$pos\\ngo perft \$depth\\n"
   expect "Nodes searched: \$result\\r" {} timeout {exit 1}
   send "quit\\n"
   expect eof
EOF

# The sittuyin position has pawns that promote in place, and the janggi one the general's palace lines
expect walls.exp duckshogi startpos 2 1428000 > /dev/null
expect walls.exp duckshogi "startpos moves c3c4,c4e5 g7g6,g6e6 b2h8+,h8e4 g9h8,h8e6" 1 3150 > /dev/null
expect walls.exp duckcrazyhouse startpos 2 379440 > /dev/null
expect walls.exp duckjanggi startpos 2 3376236 > /dev/null
expect walls.exp duckjanggi "fen 3a1k3/4c4/9/9/4p4/9/9/3R5/4K4/5A3 w - - 0 1" 2 2127909 > /dev/null
expect walls.exp ducksittuyin startpos 2 7744 > /dev/null
expect walls.exp ducksittuyin "fen 4k3/8/2P1P3/8/8/8/4S3/K6r w - - 0 1" 2 805246 > /dev/null

rm walls.exp

echo "walls testing OK"
