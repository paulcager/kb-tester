# kb-tester - Context for New Claude Instance

## ✅ Overall Assessment

The kb-tester approach is **excellent** - it will provide objective data about keystroke drops. The design is sound.

## Key Technical Points

### 1. **UK QWERTY Keyboard Layout** (CRITICAL!)

The host expects a UK keyboard. You MUST use the UK character mapping table from
`/home/paul/git/hid-proxy/src/macros.c`.

Key differences from US layout:

- `#` is on its own key (0x32), not Shift+3
- `@` is Shift+' (0x34), not Shift+2
- `£` is Shift+3 (0x20)
- `"` is Shift+2 (0x1f), not Shift+'

**Copy this entire table** (lines 18-115 from macros.c):

```c
static const hid_mapping_t ascii_to_hid[164] = {
    [' '] = {0x00, 0x2c}, // Space
    ['!'] = {0x02, 0x1e}, // Shift+1
    ['"'] = {0x02, 0x1f}, // Shift+2  UK layout!
    // ... (full table in hid-proxy/src/macros.c)
```

### 2. **HID Report Structure**

Each character requires **TWO** USB HID reports:

**Press report:**

```c
hid_keyboard_report_t press = {
    .modifier = 0x02,  // 0x02 = left shift, 0x00 = none
    .reserved = 0,
    .keycode = {0x04, 0, 0, 0, 0, 0}  // 0x04 = 'A'/'a'
};
```

**Release report:**

```c
hid_keyboard_report_t release = {
    .modifier = 0x00,
    .reserved = 0,
    .keycode = {0, 0, 0, 0, 0, 0}
};
```

### 3. **Implementation Strategy**

**Phase 1: Basic USB HID Keyboard**

- Initialize TinyUSB device stack
- Implement `tud_hid_get_report_cb()` and `tud_hid_set_report_cb()`
- Send test message "Hello World" on startup

**Phase 2: File Reading**

- Read test files from flash (use LittleFS or embed in binary)
- Convert each character using `ascii_to_hid` table
- Send press/release pairs

**Phase 3: Timing Modes**

- Human-like: Random 50-150ms between characters
- Max speed: ~8ms between reports (125 Hz USB polling)

### 4. **Starter CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.13)

include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(kb_tester C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(kb_tester
        src/main.c
        src/char_to_hid.c  # UK layout conversion table
)

target_include_directories(kb_tester PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/include
)

# TinyUSB for USB device stack
target_link_libraries(kb_tester
        pico_stdlib
        tinyusb_device
        tinyusb_board
)

# Enable USB output, disable UART for stdio (we need UART for debug)
pico_enable_stdio_usb(kb_tester 0)
pico_enable_stdio_uart(kb_tester 1)

# Create map/bin/hex/uf2 file etc.
pico_add_extra_outputs(kb_tester)
```

### 5. **Starter main.c Skeleton**

```c
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "tusb.h"
#include "bsp/board.h"

// HID Report Descriptor (Boot Keyboard)
#define TUD_HID_REPORT_DESC_KEYBOARD(...) \
  HID_USAGE_PAGE ( HID_USAGE_PAGE_DESKTOP      )                   ,\
  HID_USAGE      ( HID_USAGE_DESKTOP_KEYBOARD  )                   ,\
  HID_COLLECTION ( HID_COLLECTION_APPLICATION  )                   ,\
    /* Report ID if any */\
    __VA_ARGS__ \
    /* 8 bits Modifier Keys (Shfit, Control, Alt) */ \
    HID_USAGE_PAGE  ( HID_USAGE_PAGE_KEYBOARD )                     ,\
      HID_USAGE_MIN    ( 0xE0                                    )  ,\
      HID_USAGE_MAX    ( 0xE7                                    )  ,\
      HID_LOGICAL_MIN  ( 0                                       )  ,\
      HID_LOGICAL_MAX  ( 1                                       )  ,\
      HID_REPORT_COUNT ( 8                                       )  ,\
      HID_REPORT_SIZE  ( 1                                       )  ,\
      HID_INPUT        ( HID_DATA | HID_VARIABLE | HID_ABSOLUTE )  ,\
      /* 8 bit reserved */ \
      HID_REPORT_COUNT ( 1                                       )  ,\
      HID_REPORT_SIZE  ( 8                                       )  ,\
      HID_INPUT        ( HID_CONSTANT                            )  ,\
    /* 6 bit Keycodes */ \
    HID_USAGE_PAGE  ( HID_USAGE_PAGE_KEYBOARD )                     ,\
      HID_USAGE_MIN    ( 0                                   )       ,\
      HID_USAGE_MAX_N  ( 0xFF, 2                             )       ,\
      HID_LOGICAL_MIN  ( 0                                   )       ,\
      HID_LOGICAL_MAX_N( 0xFF, 2                             )       ,\
      HID_REPORT_COUNT ( 6                                   )       ,\
      HID_REPORT_SIZE  ( 8                                   )       ,\
      HID_INPUT        ( HID_DATA | HID_ARRAY | HID_ABSOLUTE )       ,\
  HID_COLLECTION_END \

// USB HID report descriptor
uint8_t const desc_hid_report[] = {
    TUD_HID_REPORT_DESC_KEYBOARD()
};

// Invoked when received GET HID REPORT DESCRIPTOR request
uint8_t const * tud_hid_descriptor_report_cb(uint8_t instance) {
    (void) instance;
    return desc_hid_report;
}

// Invoked when received GET_REPORT control request
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                                hid_report_type_t report_type,
                                uint8_t* buffer, uint16_t reqlen) {
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) reqlen;
    return 0;
}

// Invoked when received SET_REPORT control request
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                            hid_report_type_t report_type,
                            uint8_t const* buffer, uint16_t bufsize) {
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) bufsize;
}

// UK QWERTY mapping structure
typedef struct {
    uint8_t mod;
    uint8_t key;
} hid_mapping_t;

// Copy the full ascii_to_hid table from hid-proxy/src/macros.c here
extern const hid_mapping_t ascii_to_hid[164];

// Send a single character
void send_char(char c) {
    hid_mapping_t mapping = ascii_to_hid[(uint8_t)c];

    // Send press
    uint8_t report[8] = {mapping.mod, 0, mapping.key, 0, 0, 0, 0, 0};
    tud_hid_keyboard_report(0, report[0], &report[2]);
    sleep_ms(10);  // Wait for USB

    // Send release
    uint8_t release[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    tud_hid_keyboard_report(0, 0, release);
    sleep_ms(10);
}

int main() {
    board_init();
    tusb_init();
    stdio_init_all();

    printf("kb-tester starting...\n");

    // Wait for USB to enumerate
    while (!tud_mounted()) {
        tud_task();
        sleep_ms(10);
    }

    printf("USB mounted, waiting 3 seconds...\n");
    sleep_ms(3000);

    // Type test message
    const char* test = "Hello from kb-tester!\n";
    printf("Typing: %s", test);

    for (size_t i = 0; test[i]; i++) {
        char c = test[i];
        if (c == '\n') c = '\r';  // Convert newline to Enter key
        send_char(c);
        tud_task();  // Keep USB alive
    }

    printf("Test complete\n");

    while (1) {
        tud_task();
        sleep_ms(10);
    }
}
```

### 6. **Important Implementation Notes**

- **Newline handling**: Convert `\n` → HID keycode 0x28 (ENTER key), not '\r'
- **USB timing**: Call `tud_task()` frequently to keep USB stack alive
- **Startup delay**: Wait 3 seconds after USB enumeration before typing
- **UART debug**: Use `printf()` to show progress (goes to GPIO 0/1 UART, not USB)
- **LED indicator**: Blink onboard LED during typing for visual feedback
- **Each keystroke = 2 reports**: Press (modifier + keycode) then Release (all zeros)

### 7. **Test File Strategy**

**Option A - Embed in flash:**

```c
const char test_data[] =
    #include "test-data/test1.md.h"  // Use xxd to create .h file
```

**Option B - Simple hardcoded test:**
Start with a simple inline test string before dealing with file I/O.

**Recommendation**: Start with hardcoded test string, get that working, THEN add file reading.

### 8. **Diagnostic Output**

Print to UART (GPIO 0/1, connect with minicom or similar):

```
=== kb-tester START ===
File: test1.md
Characters: 5345
Mode: Human-like (50-150ms)
[Progress: ########........] 45%
=== kb-tester COMPLETE ===
Total: 5345 sent, 0 errors
Duration: 8.2 seconds
```

### 9. **Extended Characters**

The test files may contain Unicode (em-dash, smart quotes, etc.). Strategy:

- **Simple**: Replace with ASCII equivalents or skip
- **Better**: Add markers like `[UNSUPPORTED:0x2014]` so host can verify

For initial testing, just skip unsupported characters and print warning to UART.

### 10. **Build & Flash**

```bash
cd /home/paul/git/kb-tester
mkdir build && cd build
cmake ..
make
# Copy kb_tester.uf2 to Pico in BOOTSEL mode (hold BOOTSEL button while plugging in)
```

### 11. **Testing Methodology**

1. **Direct connection**: Plug kb-tester directly into host, capture output
2. **Through hid-proxy**: Insert hid-proxy between kb-tester and host
3. **Diff the outputs**: Compare to find dropped characters
4. **Binary search**: If drops found, test older hid-proxy versions

### 12. **Timing Details**

**Human-like mode:**

- Random delay: 50-150ms between keystrokes
- Use `rand()` and `sleep_ms()`
- This simulates realistic typing

**Max speed mode:**

- Minimum delay between reports
- USB HID polling rate = 8ms (125 Hz)
- So ~8ms between each report, ~16ms per keystroke (press + release)
- Use `sleep_us()` for microsecond precision

### 13. **Additional Recommendations**

1. **Start simple**: Get "Hello World" working before adding complexity
2. **UART debug**: Print each character being sent (helps debug UK layout issues)
3. **Error handling**: What if character not in table? Print warning, skip it
4. **LED indicator**:
    - Fast blink during typing
    - Solid ON when complete
    - OFF when idle
5. **Repeat option**: Consider typing each file 2-3 times for statistical confidence
6. **Character count**: Print expected vs actual character count at end

### 14. **Key Differences from hid-proxy**

kb-tester is **MUCH SIMPLER** than hid-proxy:

| Feature       | hid-proxy            | kb-tester      |
|---------------|----------------------|----------------|
| USB           | Host + Device (dual) | Device only    |
| Cores         | Dual-core            | Single core    |
| PIO-USB       | Yes (for hosting)    | No             |
| Encryption    | Yes                  | No             |
| Flash storage | Yes (kvstore)        | No (or simple) |
| Complexity    | High                 | Low            |

**Don't copy hid-proxy's architecture!** Just use its UK keyboard mapping table.

### 15. **Reference Examples**

Good starting points in `/home/paul/pico/pico-examples`:

- `usb/device/dev_hid_composite/` - Shows TinyUSB device HID setup
- `hello_world/usb/` - Shows basic USB initialization

But kb-tester needs to be even simpler - just keyboard, no composite device.

---

## Summary for New Claude

You're building a **simple USB HID keyboard device** that automatically types test files.

**Core tasks:**

1. ✅ Copy UK keyboard mapping table from `/home/paul/git/hid-proxy/src/macros.c`
2. ✅ Initialize TinyUSB device stack as HID keyboard
3. ✅ For each character: send press report, then release report
4. ✅ Add timing delays (human-like then max speed modes)
5. ✅ Print progress to UART for debugging

**Keep it simple!** This is NOT a complex dual-core USB host like hid-proxy. It's just a basic USB keyboard that types
automatically.

**Start with:** Get a simple "Hello World" typing before adding file reading, timing modes, etc. Incremental development
will save time.

Good luck! 🚀
