# kb-tester Usage Guide

## Building the Project

### Prerequisites

- ARM GCC toolchain (arm-none-eabi-gcc)
- CMake 3.13 or later
- Pico SDK installed at `/home/paul/pico/pico-sdk`

### Quick Build

```bash
./build.sh
```

This will:
1. Set up the Pico SDK environment
2. Configure CMake (if needed)
3. Build the project
4. Display the location of `kb_tester.uf2`

### Manual Build

```bash
export PICO_SDK_PATH=/home/paul/pico/pico-sdk
mkdir -p build && cd build
cmake ..
make -j4
```

## Flashing to Pico

1. **Enter BOOTSEL mode**:
   - Hold down the BOOTSEL button on the Pico
   - While holding, plug the Pico into your computer via USB
   - Release the BOOTSEL button
   - The Pico will appear as a USB mass storage device

2. **Copy the UF2 file**:
   ```bash
   cp build/kb_tester.uf2 /media/$USER/RPI-RP2/
   ```
   (The mount point may vary depending on your system)

3. **Pico will automatically reboot** and start running kb-tester

## Using kb-tester

### Basic Operation

1. **Connect** the Pico to a computer via USB
2. **Open** a text editor window
3. **Focus** the text editor (click in the text area)
4. **Wait** - after USB enumeration, kb-tester waits 3 seconds before typing
5. **Observe** - the Pico will automatically type the test message

### LED Indicators

- **Fast blinking (250ms)** - Initializing, waiting for USB enumeration
- **Slow blinking (1000ms)** - Ready, waiting 3 seconds before typing
- **Very fast blinking (100ms)** - Typing in progress
- **Solid ON** - Test complete

### UART Debug Output

Connect a UART adapter to view debug output:
- **TX (GPIO 0)** - Connect to UART RX
- **RX (GPIO 1)** - Connect to UART TX (optional)
- **GND** - Connect to GND

Settings: 115200 baud, 8N1

Example with minicom:
```bash
minicom -D /dev/ttyUSB0 -b 115200
```

Debug output shows:
- USB enumeration status
- Character count
- Typing progress
- Warnings for unsupported characters

## Current Test Sequence

The current version types a comprehensive test message with human-like random timing:

**Character Coverage:**
- Standard ASCII text
- Special characters: `!@#$%^&*()_+-={}[]|\:;"'<>,.?/`
- Quotes and punctuation
- Numbers: 0-9
- Mixed case: lowercase and UPPERCASE
- UK-specific: Pound sign (£) if mapped

**Stress Test Patterns:**
- **Rapid bursts** - Fast consecutive typing (0-50ms delays)
- **Normal typing** - Medium speed (50-200ms delays)
- **Thinking pauses** - Slower typing (200-500ms delays)
- **Long pauses** - Distracted user (500-1000ms delays)
- **Repeated characters** - Same key pressed multiple times
- **Shift alternation** - Frequent modifier key changes
- **Symbol clusters** - Heavy special character use

**Timing Characteristics:**
- **Key hold time:** Very short (5-8ms) - prevents OS key repeat
  - 90% very quick taps (5-7ms) - fast typist
  - 10% slightly longer (8ms) - normal press
- **Inter-key delay:** Variable (10-750ms)
  - 50% rapid typing (10-40ms) - bursts
  - 35% normal speed (40-150ms) - steady typing
  - 12% thinking pause (150-400ms) - hesitation
  - 3% long pause (400-750ms) - distraction
- **Critical:** 10ms mandatory gap after each key release ensures USB processing
- **Critical:** When same character repeats (e.g., "ll" in "Hello"), minimum 20-60ms gap to ensure OS sees two separate keypresses instead of one long press

Total characters: ~850

This creates a realistic human typing pattern with natural variations that should expose edge cases and timing issues in the hid-proxy.

## Testing Methodology

### Quick Test (Recommended)

Use the automated comparison tool:

```bash
# 1. Open a text editor (gedit, mousepad, nano, etc.)
# 2. Plug in kb-tester
# 3. Wait for typing to complete
# 4. Save output as actual.txt
# 5. Compare against expected output:

./test-compare.sh actual.txt
```

The script will show:
- Character count comparison
- Exact differences (missing/extra characters)
- Summary of repeats or drops
- Suggestions for next steps

### Manual Testing

#### Direct Connection Test

1. Plug kb-tester directly into host computer
2. Open text editor (make sure window is focused!)
3. Wait for typing to complete (~850 characters)
4. Save output to `direct.txt`
5. Compare: `diff -u expected.txt direct.txt`

#### Through hid-proxy Test

1. Connect hid-proxy to host computer
2. Connect kb-tester to hid-proxy's USB port
3. Open text editor (focus the window!)
4. Wait for typing to complete
5. Save output to `proxied.txt`
6. Compare: `diff -u expected.txt proxied.txt`

### Analyzing Results

**Perfect result:**
```bash
$ ./test-compare.sh direct.txt
✓ Character counts match!
✓✓✓ PERFECT! No differences found! ✓✓✓
```

**Dropped characters:**
```bash
$ ./test-compare.sh direct.txt
✗ Actual has 15 FEWER characters (dropped keystrokes)
```
Look for lines starting with `-` in the diff output.

**Repeated characters:**
```bash
$ ./test-compare.sh direct.txt
✗ Actual has 23 MORE characters (possible repeats)
✗ Found approximately 8 instances of repeated characters
```
Look for patterns like `Hellooooo` or `tesssst`.

### Side-by-side Comparison

For easier viewing:
```bash
diff -y expected.txt actual.txt | less
```

This shows expected (left) and actual (right) side-by-side.

## Troubleshooting

### Pico not appearing as USB drive

- Make sure you're holding BOOTSEL before plugging in
- Try a different USB cable
- Try a different USB port

### No typing occurs

- Check that USB enumeration succeeded (LED should be blinking slowly)
- Make sure text editor window is focused
- Wait the full 3 seconds after plugging in
- Check UART output for errors

### Wrong characters being typed

- Verify host is configured for UK QWERTY keyboard layout
- Some characters may not be supported yet

### Characters are missing

- This is expected behavior you're trying to detect!
- Save the output and compare with expected text
- Use UART output to verify all characters were sent

## Next Steps

Future enhancements (not yet implemented):

- Read test data from files in `test-data/` directory
- Multiple typing speed modes (human-like vs max speed)
- Configurable delays via button presses
- Statistics output (character count, duration, rate)

## File Reference

- `kb_tester.uf2` - Main firmware file to flash to Pico
- `build/` - Build artifacts directory
- `src/main.c` - Main program logic (line 150-250)
- `src/char_to_hid.c` - UK keyboard mapping table
- `src/usb_descriptors.c` - USB device descriptors
