#!/bin/bash
set -e
CFLAGS="-std=c11 -pedantic -Wall -Wextra -Werror -O2"
gcc $CFLAGS -o stellar src/main.c src/util.c src/keywords.c src/vars.c src/emit.c src/compiler.c
echo "BUILD OK: ./stellar"
