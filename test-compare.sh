#!/bin/bash

# Helper script to compare kb-tester output against expected output

echo "=== kb-tester Output Comparison Tool ==="
echo ""
echo "Instructions:"
echo "1. Open a text editor (gedit, nano, mousepad, etc.)"
echo "2. Plug in the kb-tester Pico"
echo "3. Wait for it to finish typing"
echo "4. Save the output to a file (e.g., actual.txt)"
echo "5. Run this script with: ./test-compare.sh actual.txt"
echo ""

if [ $# -eq 0 ]; then
    echo "Usage: $0 <actual-output-file>"
    echo ""
    echo "Example:"
    echo "  $0 actual.txt"
    echo ""
    exit 1
fi

ACTUAL_FILE="$1"
EXPECTED_FILE="expected.txt"

if [ ! -f "$ACTUAL_FILE" ]; then
    echo "Error: File '$ACTUAL_FILE' not found!"
    exit 1
fi

if [ ! -f "$EXPECTED_FILE" ]; then
    echo "Error: expected.txt not found in current directory!"
    exit 1
fi

echo "Comparing:"
echo "  Expected: $EXPECTED_FILE"
echo "  Actual:   $ACTUAL_FILE"
echo ""

# Get character counts
EXPECTED_CHARS=$(wc -c < "$EXPECTED_FILE")
ACTUAL_CHARS=$(wc -c < "$ACTUAL_FILE")
EXPECTED_LINES=$(wc -l < "$EXPECTED_FILE")
ACTUAL_LINES=$(wc -l < "$ACTUAL_FILE")

echo "Character count:"
echo "  Expected: $EXPECTED_CHARS characters, $EXPECTED_LINES lines"
echo "  Actual:   $ACTUAL_CHARS characters, $ACTUAL_LINES lines"
echo ""

if [ "$EXPECTED_CHARS" -eq "$ACTUAL_CHARS" ]; then
    echo "✓ Character counts match!"
else
    DIFF=$((ACTUAL_CHARS - EXPECTED_CHARS))
    if [ $DIFF -gt 0 ]; then
        echo "✗ Actual has $DIFF MORE characters (possible repeats)"
    else
        DIFF=$((EXPECTED_CHARS - ACTUAL_CHARS))
        echo "✗ Actual has $DIFF FEWER characters (dropped keystrokes)"
    fi
fi
echo ""

# Run diff
echo "=== Detailed Differences ==="
echo ""

if diff -u "$EXPECTED_FILE" "$ACTUAL_FILE" > /dev/null 2>&1; then
    echo "✓✓✓ PERFECT! No differences found! ✓✓✓"
    echo ""
    echo "The kb-tester is working correctly with no dropped or repeated characters."
else
    echo "Differences found (unified diff format):"
    echo "  Lines starting with '-' are MISSING (dropped)"
    echo "  Lines starting with '+' are EXTRA (repeated or inserted)"
    echo ""
    diff -u "$EXPECTED_FILE" "$ACTUAL_FILE" | head -100
    echo ""
    echo "=== Summary of Issues ==="

    # Count repeated characters (look for patterns like 'aaa')
    REPEATS=$(grep -oE '(.)\1\1+' "$ACTUAL_FILE" | wc -l)
    if [ $REPEATS -gt 0 ]; then
        echo "✗ Found approximately $REPEATS instances of repeated characters"
        echo "  Examples:"
        grep -oE '(.)\1\1+' "$ACTUAL_FILE" | head -5
    fi

    echo ""
    echo "Run 'diff -y expected.txt $ACTUAL_FILE | less' for side-by-side comparison"
fi

echo ""
echo "=== Testing Suggestions ==="
if [ "$ACTUAL_CHARS" -ne "$EXPECTED_CHARS" ] || ! diff -q "$EXPECTED_FILE" "$ACTUAL_FILE" > /dev/null 2>&1; then
    echo ""
    echo "Issues detected. Try:"
    echo "  1. Test direct connection (kb-tester → computer)"
    echo "  2. Test through hid-proxy (kb-tester → hid-proxy → computer)"
    echo "  3. Compare the results to isolate the problem"
    echo ""
    echo "If direct connection works but hid-proxy fails, the issue is in hid-proxy."
    echo "If both fail, the issue is in kb-tester timing."
fi
