#!/bin/bash
# Copyright 2026 Aeron Josh O. Lebrilla
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#     http://www.apache.org/licenses/LICENSE-2.0

set -e
cd "$(dirname "$0")"
# 1. GCC
if ! command -v gcc >/dev/null 2>&1; then
  echo "Installing GCC..."
  apt-get update && apt-get install -y gcc
else
  echo "GCC OK: $(gcc --version | head -n 1)"
fi
# 2. Build via build.sh (outputs ./pyrust)
./build.sh
# 3. Install as `stellar` in PATH so `stellar` works anywhere
mkdir -p "$HOME/.local/bin"
cp ./pyrust "$HOME/.local/bin/stellar"
chmod +x "$HOME/.local/bin/stellar"
echo "INSTALLED: $HOME/.local/bin/stellar"
echo "Run: stellar examples/hello.stellar out/hello.c"
echo "If 'stellar: not found', run: export PATH=\"$HOME/.local/bin:\$PATH\""
