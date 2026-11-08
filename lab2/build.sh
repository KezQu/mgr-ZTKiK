set -euo pipefail
cd "$(dirname "$0")"

g++ -std=c++17 -O2 -Wall -Wextra -o bench src/*.cpp -lcrypto
echo "Skompilowano: ./bench"
