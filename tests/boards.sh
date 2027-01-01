#!/bin/bash
# verify variants with boards whose edges meet or that miss squares

error()
{
  echo "boards testing failed on line $1"
  rm -f boards.exp
  exit 1
}
trap 'error ${LINENO}' ERR

echo "boards testing started"

cat << EOF > boards.exp
   set timeout 30
   lassign \$argv var pos depth result
   spawn ./stockfish
   send "setoption name VariantPath value ../tests/boards.ini\\n"
   send "setoption name UCI_Variant value \$var\\n"
   send "position \$pos\\ngo perft \$depth\\n"
   expect "Nodes searched: \$result\\r" {} timeout {exit 1}
   send "quit\\n"
   expect eof
EOF

# LarkCity's own rules count the same positions
expect boards.exp cylinder startpos 4 374896 > /dev/null
expect boards.exp ring startpos 3 53864 > /dev/null
expect boards.exp gaps startpos 4 26250 > /dev/null
expect boards.exp globe startpos 3 109561 > /dev/null

rm boards.exp

echo "boards testing OK"
