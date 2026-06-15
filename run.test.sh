#!/bin/sh
set -e
# Build colors for crisp terminal monitoring output
GREEN='\033[0;32m'
RED='\033[0;31m'
NC='\033[0m'
echo
"===============================================================================
"
echo " LAUNCHING BETTER FUCKING MEMORY INTEGRATION
SUITE "
echo
"===============================================================================
"
# 1. Verification of compilation mechanics
echo "--> Step [1/4]: Compiling Low-Level Core Components..."
gcc -c sys_brk.s -o sys_brk.o
gcc -Wall -Wextra -O3 -ffreestanding -std=c11 -c bfmem.c -o bfmem.o
# 2. Package into library
echo "--> Step [2/4]: Archiving static library binaries..."
ar rcs libbfmem.a bfmem.o sys_brk.o
# 3. Build verification framework
echo "--> Step [3/4]: Linking concurrent production-tier validation
application..."
gcc -O3 main.c libbfmem.a -lpthread -o final_bfmem_engine
# 4. Execute pipeline
echo "--> Step [4/4]: Executing validation matrix..."
echo
"-------------------------------------------------------------------------------
"
if ./final_bfmem_engine; then
echo
"-------------------------------------------------------------------------------
"
echo "${GREEN}[SUCCESS] All enterprise validation targets cleared safely.$
{NC}"
echo
"===============================================================================
"
else
    echo "-------------------------------------------------------------------------------
         "
    echo "${RED}[FAILURE] Memory structural corruption detected.${NC}"
    echo
        "===============================================================================
        "
    exit 1
fi
# Clean verification residuals
rm -f sys_brk.o bfmem.o libbfmem.a final_bfmem_engine 
