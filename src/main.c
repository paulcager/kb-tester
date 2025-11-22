/*
 * kb-tester - USB HID Keyboard Tester for RP2040
 *
 * Types test data to help diagnose keystroke drops in hid-proxy.
 * Uses UK QWERTY keyboard layout.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "pico/stdlib.h"
#include "tusb.h"
#include "bsp/board.h"
#include "char_to_hid.h"

// LED blink pattern
static uint32_t blink_interval_ms = 1000;

// Timing for LED blink
static absolute_time_t last_blink = {0};
static bool led_state = false;

// Random number state (simple LCG)
static uint32_t rng_state = 0;

// Typing state machine
typedef enum {
    TYPING_IDLE,
    TYPING_KEY_PRESSED,
    TYPING_KEY_RELEASED,
    TYPING_WAITING_NEXT,
    TYPING_COMPLETE
} typing_state_t;

typedef struct {
    typing_state_t state;
    const char* text;
    size_t text_len;
    size_t current_index;
    uint32_t next_action_time_ms;
    char last_char;
    uint32_t chars_sent;
} typing_context_t;

static typing_context_t typing_ctx = {0};

// Forward declarations
void typing_task(void);
void start_typing(const char* text);
void led_blinking_task(void);
uint32_t random_range(uint32_t min, uint32_t max);
uint32_t millis(void);

//--------------------------------------------------------------------+
// TinyUSB HID Callbacks
//--------------------------------------------------------------------+

// Invoked when received GET_REPORT control request
// Application must fill buffer report's content and return its length.
// Return zero will cause the stack to STALL request
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                                hid_report_type_t report_type,
                                uint8_t* buffer, uint16_t reqlen)
{
    // Not used in this application
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) reqlen;

    return 0;
}

// Invoked when received SET_REPORT control request or
// received data on OUT endpoint ( Report ID = 0, Type = 0 )
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                            hid_report_type_t report_type,
                            uint8_t const* buffer, uint16_t bufsize)
{
    // Not used in this application (would handle LED state for Caps Lock, etc.)
    (void) instance;
    (void) report_id;
    (void) report_type;
    (void) buffer;
    (void) bufsize;
}

//--------------------------------------------------------------------+
// Main Functions
//--------------------------------------------------------------------+

// Get current time in milliseconds
uint32_t millis(void)
{
    return to_ms_since_boot(get_absolute_time());
}

// Simple random number generator (Linear Congruential Generator)
uint32_t random_range(uint32_t min, uint32_t max)
{
    // LCG parameters from Numerical Recipes
    rng_state = (rng_state * 1664525UL + 1013904223UL);
    uint32_t range = max - min;
    if (range == 0) return min;
    return min + (rng_state % range);
}

// Start typing a string with the state machine
void start_typing(const char* text)
{
    typing_ctx.state = TYPING_IDLE;
    typing_ctx.text = text;
    typing_ctx.text_len = strlen(text);
    typing_ctx.current_index = 0;
    typing_ctx.next_action_time_ms = millis();
    typing_ctx.last_char = '\0';
    typing_ctx.chars_sent = 0;

    printf("\nStarting typing state machine...\n");
    printf("Text length: %zu characters\n", typing_ctx.text_len);
}

// Typing state machine - call this in main loop
void typing_task(void)
{
    uint32_t now = millis();

    // Don't do anything until it's time
    if (now < typing_ctx.next_action_time_ms) {
        return;
    }

    switch (typing_ctx.state) {
        case TYPING_IDLE:
            // Check if we have more characters to type
            if (typing_ctx.current_index >= typing_ctx.text_len) {
                typing_ctx.state = TYPING_COMPLETE;
                break;
            }

            // Move to key press state
            typing_ctx.state = TYPING_KEY_PRESSED;
            // Fall through to process immediately
            __attribute__((fallthrough));

        case TYPING_KEY_PRESSED: {
            char c = typing_ctx.text[typing_ctx.current_index];

            // Send key press
            if (c == '\n' || c == '\r') {
                // Enter key
                uint8_t keycode[6] = {0x28, 0, 0, 0, 0, 0};
                tud_hid_keyboard_report(0, 0, keycode);
            } else if (c == '\t') {
                // Tab key
                uint8_t keycode[6] = {0x2B, 0, 0, 0, 0, 0};
                tud_hid_keyboard_report(0, 0, keycode);
            } else {
                // Regular character
                uint8_t char_index = (uint8_t)c;
                if (char_index < 164) {
                    hid_mapping_t mapping = ascii_to_hid[char_index];
                    if (mapping.key != 0 || c == ' ') {
                        uint8_t keycode[6] = {mapping.key, 0, 0, 0, 0, 0};
                        tud_hid_keyboard_report(0, mapping.mod, keycode);
                    } else {
                        printf("WARN: No mapping for 0x%02x\n", char_index);
                    }
                }
            }

            // Schedule key release after 5-8ms hold time
            uint32_t hold_time = (random_range(0, 100) < 90) ? random_range(5, 8) : 8;
            typing_ctx.next_action_time_ms = now + hold_time;
            typing_ctx.state = TYPING_KEY_RELEASED;
            break;
        }

        case TYPING_KEY_RELEASED: {
            // Send key release
            tud_hid_keyboard_report(0, 0, NULL);

            char current_char = typing_ctx.text[typing_ctx.current_index];

            // Calculate delay until next character
            uint32_t delay;
            bool is_repeat = (current_char == typing_ctx.last_char) &&
                            (current_char >= 32 && current_char < 127);

            if (is_repeat) {
                // Same key repeated - need longer gap
                delay = random_range(20, 61);
            } else {
                uint32_t rand_val = random_range(0, 100);
                if (rand_val < 50) {
                    delay = random_range(10, 41);  // Fast typing
                } else if (rand_val < 85) {
                    delay = random_range(40, 151);  // Normal typing
                } else if (rand_val < 97) {
                    delay = random_range(150, 401);  // Pause
                } else {
                    delay = random_range(400, 751);  // Long pause
                }
            }

            typing_ctx.last_char = current_char;
            typing_ctx.current_index++;
            typing_ctx.chars_sent++;

            // Progress indicator
            if (typing_ctx.chars_sent % 50 == 0) {
                printf("  Progress: %u/%zu characters (%.1f%%)\n",
                       typing_ctx.chars_sent, typing_ctx.text_len,
                       (100.0 * typing_ctx.chars_sent) / typing_ctx.text_len);
            }

            typing_ctx.next_action_time_ms = now + delay;
            typing_ctx.state = TYPING_WAITING_NEXT;
            break;
        }

        case TYPING_WAITING_NEXT:
            // Just waiting for next character time
            typing_ctx.state = TYPING_IDLE;
            break;

        case TYPING_COMPLETE:
            // Send final release to be safe
            tud_hid_keyboard_report(0, 0, NULL);
            printf("\nTyping complete! Sent %u characters\n", typing_ctx.chars_sent);
            typing_ctx.state = TYPING_COMPLETE;  // Stay in this state
            break;
    }
}

// LED blinking task
void led_blinking_task(void)
{
    absolute_time_t now = get_absolute_time();

    if (absolute_time_diff_us(last_blink, now) > (blink_interval_ms * 1000)) {
        last_blink = now;
        led_state = !led_state;
        board_led_write(led_state);
    }
}

//--------------------------------------------------------------------+
// Main
//--------------------------------------------------------------------+

int main(void)
{
    // Initialize board and USB
    board_init();
    tusb_init();
    stdio_init_all();

    // Wait a moment for UART to stabilize
    sleep_ms(100);

    printf("\n");
    printf("=================================\n");
    printf("  kb-tester v1.0\n");
    printf("  UK QWERTY Keyboard Tester\n");
    printf("=================================\n");
    printf("\n");

    // Fast blink during initialization
    blink_interval_ms = 250;

    printf("Waiting for USB enumeration...\n");

    // Wait for USB to enumerate
    while (!tud_mounted()) {
        tud_task();
        led_blinking_task();
        sleep_ms(1);
    }

    printf("USB mounted successfully!\n");
    printf("Device: kb-tester (UK QWERTY)\n");
    printf("\n");

    // Initialize random number generator with time
    // Use a combination of ticks to get better randomness
    rng_state = to_ms_since_boot(get_absolute_time()) * 1234567UL;
    printf("RNG initialized with seed: %lu\n", rng_state);
    printf("\n");

    // Slow blink when ready
    blink_interval_ms = 1000;

    printf("Waiting 3 seconds before typing...\n");

    // Wait 3 seconds to give user time to focus text editor
    for (int i = 3; i > 0; i--) {
        printf("%d...\n", i);
        for (int j = 0; j < 100; j++) {
            tud_task();
            led_blinking_task();
            sleep_ms(10);
        }
    }

    printf("\n");
    printf("=================================\n");
    printf("  Starting Test Sequence\n");
    printf("=================================\n");
    printf("\n");

    // Test message
    const char* test_message =
        "=== kb-tester: Human-like Typing Test ===\n"
        "\n"
        "Hello from kb-tester!\n"
        "This is a test of the UK QWERTY keyboard layout with random timing.\n"
        "\n"
        "Testing special characters:\n"
        "  Quotes: \"Hello\" and 'world'\n"
        "  Symbols: !@#$%^&*()_+-={}[]|\\:;\"'<>,.?/\n"
        "  Numbers: 0123456789\n"
        "  UK Pound: \xc2\xa3""100.00\n"
        "\n"
        "Testing case:\n"
        "  lowercase: abcdefghijklmnopqrstuvwxyz\n"
        "  UPPERCASE: ABCDEFGHIJKLMNOPQRSTUVWXYZ\n"
        "\n"
        "--- Stress Test Patterns ---\n"
        "\n"
        "Rapid burst: thequickbrownfoxjumpsoverthelazydog\n"
        "With spaces: the quick brown fox jumps over the lazy dog\n"
        "Shift heavy: The Quick Brown Fox Jumps Over The Lazy Dog!\n"
        "Number spam: 1234567890 9876543210 1357924680\n"
        "Symbol test: {{[[((<<>>))]]}} !!!??? @@@### $$$%%%\n"
        "\n"
        "--- Edge Case Tests ---\n"
        "\n"
        "Repeated chars: aaaaaaaaaa AAAAAAAAAA 1111111111\n"
        "Alt shift: AaAaAaAa BbBbBbBb CcCcCcCc DdDdDdDd\n"
        "Punctuation: ... ,,, ;;; ::: --- ___ +++\n"
        "\n"
        "--- End of Test ---\n"
        "\n";

    // Type with human-like random timing
    printf("Mode: Human-like typing with state machine\n");
    printf("  - Key hold time: 5-8ms (very short, avoid OS repeat)\n");
    printf("  - Inter-key delay: 10-750ms (variable)\n");
    printf("  - Repeated chars: 20-60ms gap (ensures separate presses)\n");
    printf("  - USB serviced every ~1ms (proper embedded approach)\n");
    printf("  - Total characters: %zu\n", strlen(test_message));
    printf("\n");

    // Fast blink while typing
    blink_interval_ms = 100;

    // Start the typing state machine
    start_typing(test_message);

    // Main event loop - proper embedded style!
    bool typing_done = false;
    while (1) {
        // Service USB stack frequently (every ~1ms)
        tud_task();

        // Service typing state machine
        typing_task();

        // Service LED blinking
        led_blinking_task();

        // Check if typing is complete
        if (typing_ctx.state == TYPING_COMPLETE && !typing_done) {
            printf("\n");
            printf("=================================\n");
            printf("  Test Complete!\n");
            printf("=================================\n");
            printf("Total characters sent: %u\n", typing_ctx.chars_sent);
            printf("\n");

            // Solid LED when complete
            board_led_write(true);
            blink_interval_ms = 0;  // Stop blinking

            printf("Test finished. Device will remain active.\n");
            typing_done = true;
        }

        // Small yield to prevent busy-looping too hard
        // (but keep it minimal so tud_task runs frequently)
        sleep_us(100);  // 100 microseconds = 0.1ms
    }

    return 0;
}
