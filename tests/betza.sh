#!/bin/bash
# verify the moves of pieces with extended Betza notation, and that invalid notation is rejected

error()
{
  echo "betza testing failed on line $1"
  rm -f betza.exp
  exit 1
}
trap 'error ${LINENO}' ERR

echo "betza testing started"

cat << EOF > betza.exp
   set timeout 30
   lassign \$argv var pos depth result
   spawn ./stockfish
   send "setoption name VariantPath value ../tests/betza.ini\\n"
   send "setoption name UCI_Variant value \$var\\n"
   send "position \$pos\\ngo perft \$depth\\n"
   expect "Nodes searched: \$result\\r" {} timeout {exit 1}
   send "quit\\n"
   expect eof
EOF

expect betza.exp archers startpos 4 237214 > /dev/null
expect betza.exp griffons startpos 4 344323 > /dev/null
expect betza.exp ownpieces startpos 4 1321324 > /dev/null
expect betza.exp ranges startpos 3 95741 > /dev/null
expect betza.exp riflechess startpos 4 197326 > /dev/null
expect betza.exp limits "fen r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1" 3 97345 > /dev/null

rm betza.exp

# Everything in the file is valid, and these are not
! ./stockfish check ../tests/betza.ini 2>&1 >/dev/null | grep -v "Parsing variant"
for betza in mcacK F-xQ avsK xN-W xnA oW R3:2 R3: "[" "(1," mW-; do
  printf '[invalid:chess]\ncustomPiece1 = a:%s\n' "$betza" | ./stockfish check /dev/stdin 2>&1 | grep -q "Invalid Betza notation"
done

echo "betza testing OK"
