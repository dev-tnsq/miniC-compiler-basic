#!/bin/bash
# Run MiniC Compiler
# Usage: ./run.sh <source_file.c>

export PATH="/opt/homebrew/opt/llvm/bin:$PATH"
source venv/bin/activate

if [ -z "$1" ]; then
    echo "Usage: ./run.sh <source_file.c>"
    echo "Example: ./run.sh examples/fibonacci.c"
    exit 1
fi

FILE=$1

if [ ! -f "$FILE" ]; then
    echo "Error: File $FILE not found"
    exit 1
fi

# Run with 'n' for both optimization and CFG (non-interactive)
echo -e "n\nn" | python3 compiler/cli.py "$FILE"