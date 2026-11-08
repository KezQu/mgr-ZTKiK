set -euo pipefail
cd "$(dirname "$0")"

g++ -std=c++17 -O2 -Wall -Wextra -o affine main.cpp affine.cpp
echo "Skompilowano: ./affine"
