#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

ASCON=third_party/ascon/crypto_hash/asconhash256/opt64
if [ ! -f "$ASCON/hash.c" ]; then
    git submodule update --init third_party/ascon
fi

mkdir -p build
for f in hash permutations printstate; do
    gcc -std=c99 -O2 -I"$ASCON" -Ithird_party/ascon/tests -c "$ASCON/$f.c" -o "build/ascon_$f.o"
done

g++ -std=c++17 -O2 -Wall -Wextra -o hashtests src/*.cpp build/ascon_*.o -lcrypto
echo "Skompilowano: ./hashtests"
