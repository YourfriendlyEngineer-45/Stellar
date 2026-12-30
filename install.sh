#!/bin/bash
set -e
cd "$(dirname "$0")"
# 1. GCC
if ! command -v gcc >/dev/null 2>&1; then
  echo "Installing GCC..."
  apt-get update && apt-get install -y gcc
else
  echo "GCC OK: $(gcc --version | head -n 1)"
fi
# 2. Build via build.sh (outputs ./stellar)
./build.sh
# 3. Install as `stellar` in PATH so `stellar` works anywhere
mkdir -p "$HOME/.local/bin"
cp ./stellar "$HOME/.local/bin/stellar"
chmod +x "$HOME/.local/bin/stellar"
echo "INSTALLED: $HOME/.local/bin/stellar"
echo "Run: stellar run examples/hello.stellar"
echo "If 'stellar: not found', run: export PATH=\"$HOME/.local/bin:\$PATH\""
