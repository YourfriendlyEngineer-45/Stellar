#!/bin/bash
# Copyright 2026 Aeron Josh O. Lebrilla
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#     http://www.apache.org/licenses/LICENSE-2.0

set -e
CFLAGS="-std=c11 -pedantic -Wall -Wextra -Werror -O2"
gcc $CFLAGS -o pyrust src/main.c src/util.c src/keywords.c src/vars.c src/emit.c src/compiler.c
echo "BUILD OK: ./pyrust"
