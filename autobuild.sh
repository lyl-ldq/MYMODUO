#!/bin/bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${ROOT_DIR}/build"

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Debug
cmake --build "${BUILD_DIR}" --parallel

# Optional system installation retained for existing users of this script.
INCLUDE_DIR="/usr/include/mymuduo"
sudo install -d "${INCLUDE_DIR}" /usr/lib
sudo install -m 0644 "${ROOT_DIR}"/include/mymuduo/*.h "${INCLUDE_DIR}/"
sudo install -m 0755 "${ROOT_DIR}/lib/libmymuduo.so" /usr/lib/
sudo ldconfig
