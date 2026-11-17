set -euo pipefail
cd "$(dirname "$0")"

# Ascon-Hash256: referencyjna implementacja autorów (C), patrz third_party/ascon.
mkdir -p build
for f in third_party/ascon/*.c; do
  gcc -std=c99 -O2 -Ithird_party/ascon -c "$f" -o "build/$(basename "${f%.c}").o"
done

g++ -std=c++17 -O2 -Wall -Wextra -Ithird_party/ascon -o hashtests src/*.cpp \
  build/*.o -lcrypto
echo "Skompilowano: ./hashtests"
