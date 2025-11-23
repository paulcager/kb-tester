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
#include "pico/bootrom.h"
#include "tusb.h"
#include "bsp/board.h"
#include "char_to_hid.h"

// For overlap test
#define HID_KEY_T 0x17
#define HID_KEY_O 0x12

// LED blink pattern
static uint32_t blink_interval_ms = 1000;

// Timing for LED blink
static absolute_time_t last_blink = {0};
static bool led_state = false;

// Random number state (simple LCG)
static uint32_t rng_state = 0;

// A single static report to prevent stack-related race conditions
static hid_keyboard_report_t keyboard_report;

// --- String-based Typing State Machine ---
typedef enum {
    TYPING_IDLE,
    TYPING_KEY_PRESS,
    TYPING_KEY_RELEASE,
    TYPING_COMPLETE
} typing_state_t;

typedef enum {
    TYPING_MODE_HUMAN,
    TYPING_MODE_MAX_SPEED
} typing_mode_t;

typedef struct {
    typing_state_t state;
    typing_mode_t mode;
    const char* text;
    size_t text_len;
    size_t current_index;
    uint32_t next_action_time_ms;
    uint32_t chars_sent;
} typing_context_t;

static typing_context_t typing_ctx = {0};


// --- Overlap Test State Machine ---
typedef enum {
    OVERLAP_IDLE,
    OVERLAP_PRESS_T,
    OVERLAP_PRESS_O,
    OVERLAP_RELEASE_T,
    OVERLAP_RELEASE_O,
    OVERLAP_SEND_NEWLINE,
    OVERLAP_RELEASE_NEWLINE,
    OVERLAP_DONE
} overlap_state_t;

static overlap_state_t overlap_ctx = OVERLAP_IDLE;
static uint32_t overlap_next_action_time_ms = 0;


// Forward declarations
void typing_task(void);
void start_typing(const char* text, typing_mode_t mode);
void overlap_task(void);
void led_blinking_task(void);
uint32_t random_range(uint32_t min, uint32_t max);
uint32_t millis(void);

//--------------------------------------------------------------------+
// TinyUSB HID Callbacks
//--------------------------------------------------------------------+
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen) {
    (void) instance; (void) report_id; (void) report_type; (void) buffer; (void) reqlen; return 0;
}
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize) {
    (void) instance; (void) report_id; (void) report_type; (void) buffer; (void) bufsize;
}
void tud_hid_report_complete_cb(uint8_t instance, uint8_t const* report, uint16_t len) {
    (void) instance; (void) report; (void) len;
}

//--------------------------------------------------------------------+
// Main Functions
//--------------------------------------------------------------------+
uint32_t millis(void) {
    return to_ms_since_boot(get_absolute_time());
}

uint32_t random_range(uint32_t min, uint32_t max) {
    rng_state = (rng_state * 1664525UL + 1013904223UL);
    uint32_t range = max - min;
    if (range == 0) return min;
    return min + (rng_state % range);
}

void start_typing(const char* text, typing_mode_t mode) {
    typing_ctx.state = TYPING_IDLE;
    typing_ctx.mode = mode;
    typing_ctx.text = text;
    typing_ctx.text_len = strlen(text);
    typing_ctx.current_index = 0;
    typing_ctx.next_action_time_ms = millis();
    typing_ctx.chars_sent = 0;
    printf("Text length: %zu characters\n", typing_ctx.text_len);
}

void typing_task(void) {
    uint32_t now = millis();
    if (now < typing_ctx.next_action_time_ms || !tud_hid_ready()) {
        return;
    }

    switch (typing_ctx.state) {
        case TYPING_IDLE:
            if (typing_ctx.current_index >= typing_ctx.text_len) {
                typing_ctx.state = TYPING_COMPLETE;
                break;
            }
            typing_ctx.state = TYPING_KEY_PRESS;
            break;

        case TYPING_KEY_PRESS: {
            char c = typing_ctx.text[typing_ctx.current_index];
            bool sent = false;
            memset(&keyboard_report, 0, sizeof(keyboard_report));

            if (c == '\n' || c == '\r') {
                keyboard_report.keycode[0] = 0x28; // Enter
                sent = true;
            } else if (c == '\t') {
                keyboard_report.keycode[0] = 0x2B; // Tab
                sent = true;
            } else {
                uint8_t char_index = (uint8_t)c;
                if (char_index < 164) {
                    hid_mapping_t mapping = ascii_to_hid[char_index];
                    if (mapping.key != 0 || c == ' ') {
                        keyboard_report.modifier = mapping.mod;
                        keyboard_report.keycode[0] = mapping.key;
                        sent = true;
                    }
                }
            }

            if (sent) {
                tud_hid_keyboard_report(0, keyboard_report.modifier, keyboard_report.keycode);
                typing_ctx.next_action_time_ms = now + 10;
                typing_ctx.state = TYPING_KEY_RELEASE;
            } else {
                printf("SKIP: char 0x%02x at index %zu\n", (uint8_t)c, typing_ctx.current_index);
                typing_ctx.current_index++;
                typing_ctx.state = TYPING_IDLE;
            }
            break;
        }

        case TYPING_KEY_RELEASE: {
            tud_hid_keyboard_report(0, 0, NULL);
            typing_ctx.current_index++;
            typing_ctx.chars_sent++;

            if (typing_ctx.chars_sent > 0 && typing_ctx.chars_sent % 100 == 0) {
                printf("  Progress: %u/%zu characters (%.1f%%)\n",
                       typing_ctx.chars_sent, typing_ctx.text_len,
                       (100.0 * typing_ctx.chars_sent) / typing_ctx.text_len);
            }

            uint32_t delay;
            if (typing_ctx.mode == TYPING_MODE_HUMAN) {
                uint32_t rand_val = random_range(0, 100);
                if (rand_val < 50)      delay = random_range(15, 30);
                else if (rand_val < 85) delay = random_range(30, 75);
                else if (rand_val < 97) delay = random_range(75, 200);
                else                    delay = random_range(200, 375);
            } else {
                delay = 2;
            }
            typing_ctx.next_action_time_ms = now + delay;
            typing_ctx.state = TYPING_IDLE;
            break;
        }
        case TYPING_COMPLETE: break;
    }
}

void overlap_task(void) {
    uint32_t now = millis();
    if (now < overlap_next_action_time_ms || !tud_hid_ready()) {
        return;
    }

    memset(&keyboard_report, 0, sizeof(keyboard_report));
    uint32_t delay = 20; // 20ms between events in this sequence

    switch (overlap_ctx) {
        case OVERLAP_IDLE:
            overlap_ctx = OVERLAP_PRESS_T;
            break;

        case OVERLAP_PRESS_T:
            printf("  Overlap: Press T\n");
            keyboard_report.keycode[0] = HID_KEY_T;
            tud_hid_keyboard_report(0, 0, keyboard_report.keycode);
            overlap_next_action_time_ms = now + delay;
            overlap_ctx = OVERLAP_PRESS_O;
            break;

        case OVERLAP_PRESS_O:
            printf("  Overlap: Press O (T still held)\n");
            keyboard_report.keycode[0] = HID_KEY_T;
            keyboard_report.keycode[1] = HID_KEY_O;
            tud_hid_keyboard_report(0, 0, keyboard_report.keycode);
            overlap_next_action_time_ms = now + delay;
            overlap_ctx = OVERLAP_RELEASE_T;
            break;

        case OVERLAP_RELEASE_T:
            printf("  Overlap: Release T (O still held)\n");
            keyboard_report.keycode[0] = HID_KEY_O;
            tud_hid_keyboard_report(0, 0, keyboard_report.keycode);
            overlap_next_action_time_ms = now + delay;
            overlap_ctx = OVERLAP_RELEASE_O;
            break;

        case OVERLAP_RELEASE_O:
            printf("  Overlap: Release O (all up)\n");
            tud_hid_keyboard_report(0, 0, NULL);
            overlap_next_action_time_ms = now + delay;
            overlap_ctx = OVERLAP_SEND_NEWLINE;
            break;

        case OVERLAP_SEND_NEWLINE:
            printf("  Overlap: Send newline\n");
            keyboard_report.keycode[0] = 0x28; // Enter key
            tud_hid_keyboard_report(0, 0, keyboard_report.keycode);
            overlap_next_action_time_ms = now + 10;
            overlap_ctx = OVERLAP_RELEASE_NEWLINE;
            break;

        case OVERLAP_RELEASE_NEWLINE:
            printf("  Overlap: Release newline\n");
            tud_hid_keyboard_report(0, 0, NULL);
            overlap_next_action_time_ms = now + 500; // Pause before finishing
            overlap_ctx = OVERLAP_DONE;
            break;

        case OVERLAP_DONE:
            break;
    }
}

void led_blinking_task(void) {
    if (blink_interval_ms == 0) return;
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
typedef enum {
    TEST_PHASE_HUMAN,
    TEST_PHASE_MAX,
    TEST_PHASE_ENDURANCE,
    TEST_PHASE_OVERLAP,
    TEST_PHASE_DONE
} test_phase_t;

int main(void) {
    board_init();
    tusb_init();
    stdio_init_all();
    sleep_ms(100);

    printf("\n=================================\n");
    printf("  kb-tester v1.3\n");
    printf("  UK QWERTY Keyboard Tester\n");
    printf("=================================\n\n");

    blink_interval_ms = 250;
    printf("Waiting for USB enumeration...\n");
    while (!tud_mounted()) {
        tud_task();
        led_blinking_task();
    }

    printf("USB mounted successfully!\n");
    rng_state = to_ms_since_boot(get_absolute_time());
    printf("RNG initialized with seed: %lu\n\n", rng_state);

    blink_interval_ms = 1000;
    printf("Waiting 3 seconds before typing...\n");
    for (int i = 3; i > 0; i--) {
        printf("%d...\n", i);
        absolute_time_t end_time = make_timeout_time_ms(1000);
        while (!time_reached(end_time)) {
            tud_task();
            led_blinking_task();
            sleep_ms(10);
        }
    }

    const char* test_message =
        "=== kb-tester: Human-like Typing Test ===\n"
        "Hello from kb-tester! This is a test of the UK QWERTY keyboard layout.\n"
        "Special characters: \"Hello\" & 'world'. Numbers: 0123456789. UK Pound: \xa3""100.\n"
        "lowercase: abcdefghijklmnopqrstuvwxyz. UPPERCASE: ABCDEFGHIJKLMNOPQRSTUVWXYZ.\n"
        "--- Stress Test Patterns ---\n"
        "thequickbrownfoxjumpsoverthelazydog\n"
        "the quick brown fox jumps over the lazy dog\n"
        "The Quick Brown Fox Jumps Over The Lazy Dog!\n"
        "1234567890 9876543210 1357924680\n"
        "{{[[((<<>>))]]}} !!!??? @@@### $$$%%%\n"
        "--- End of Test ---\n\n";

    const char* endurance_test =
        "From: https://en.wikipedia.org/wiki/Saskatchewan_Roughriders\n\n"
        "The Saskatchewan Roughriders are a professional Canadian football team based in\n"
        "Regina, Saskatchewan. The Roughriders compete in the Canadian Football League\n"
        "(CFL) as a member club of the league's West Division. The Roughriders were\n"
        "founded in 1910 as the Regina Rugby Club. Although Saskatchewan was not the\n"
        "first team to play football in Western Canada, the club has maintained an unbroken\n"
        "organizational continuity since their founding. The Roughriders are the fourth-oldest\n"
        "professional gridiron football team in existence today (only the Arizona Cardinals,\n"
        "Hamilton Tiger-Cats and Toronto Argonauts are older). The Roughriders are both the\n"
        "oldest professional sports team still in existence that continuously has been based in\n"
        "Western Canada and the oldest in North America to continuously have been based\n"
        "west of St. Louis, Missouri. The team changed their name to the Regina Roughriders\n"
        "in 1924, and to the current moniker in 1946. The Roughriders played their home\n"
        "games at historic Taylor Field from 1936 to 2016; in 2017, the team moved to the\n"
        "newly constructed Mosaic Stadium at Evraz Place.\n"
        "The team draws fans from across Saskatchewan and Canada who are affectionately\n"
        "known as the Rider Nation.\n"
        "[3] The Roughriders play in the smallest market in the\n"
        "CFL, and the second-smallest major-league market in North America (only Green\n"
        "Bay, Wisconsin is smaller). They have finished first in what is now the West Division\n"
        "nine times and have won the Western championship a record 29 times. They have\n"
        "played for the Grey Cup 20 times, winning five (1966, 1989, 2007, 2013, 2025).\n"
        "The team has had 20 players inducted into the Canadian Football Hall of Fame. The\n"
        "Riders' biggest rival is the Winnipeg Blue Bombers; games between the two are often\n"
        "sold out before the beginning of the season.[4] The Roughriders Football Club and the\n"
        "city of Regina have hosted the Grey Cup four times (1995, 2003, 2013,\n\n";

    test_phase_t current_phase = TEST_PHASE_HUMAN;

    printf("\n=================================\n");
    printf("  PHASE 1: Human-like Typing\n");
    printf("=================================\n");
    printf("  - Inter-key delay: 15-375ms (variable)\n");
    start_typing(test_message, TYPING_MODE_HUMAN);

    blink_interval_ms = 100;

    while (current_phase != TEST_PHASE_DONE) {
        tud_task();

        switch (current_phase) {
            case TEST_PHASE_HUMAN:
            case TEST_PHASE_MAX:
            case TEST_PHASE_ENDURANCE:
                typing_task();
                if (typing_ctx.state == TYPING_COMPLETE) {
                    if (current_phase == TEST_PHASE_HUMAN) {
                        printf("PHASE 1 Complete! Sent %u characters.\n", typing_ctx.chars_sent);
                        current_phase = TEST_PHASE_MAX;
                        printf("\n=================================\n");
                        printf("  PHASE 2: Max-Speed Typing\n");
                        printf("=================================\n");
                        printf("  - Inter-key delay: 2ms (minimal)\n");
                        sleep_ms(1000);
                        start_typing(test_message, TYPING_MODE_MAX_SPEED);
                    } else if (current_phase == TEST_PHASE_MAX) {
                        printf("PHASE 2 Complete! Sent %u characters.\n", typing_ctx.chars_sent);
                        current_phase = TEST_PHASE_ENDURANCE;
                        printf("\n=================================\n");
                        printf("  PHASE 3: Endurance Test\n");
                        printf("=================================\n");
                        printf("  - ~2KB of real-world text at max speed\n");
                        sleep_ms(1000);
                        start_typing(endurance_test, TYPING_MODE_MAX_SPEED);
                    } else { // Endurance
                        printf("PHASE 3 Complete! Sent %u characters.\n", typing_ctx.chars_sent);
                        current_phase = TEST_PHASE_OVERLAP;
                        printf("\n=================================\n");
                        printf("  PHASE 4: Typing Overlap Test\n");
                        printf("=================================\n");
                        printf("  - Simulating 't' and 'o' overlap\n");
                        sleep_ms(1000);
                        overlap_ctx = OVERLAP_IDLE;
                    }
                }
                break;

            case TEST_PHASE_OVERLAP:
                overlap_task();
                if (overlap_ctx == OVERLAP_DONE) {
                    printf("PHASE 4 Complete!\n");
                    current_phase = TEST_PHASE_DONE;
                }
                break;
        }

        led_blinking_task();
    }

    printf("\n=================================\n");
    printf("  All Tests Complete!\n");
    printf("=================================\n");

    board_led_write(true);
    blink_interval_ms = 0;

    printf("Test finished. Rebooting to bootloader in 3 seconds...\n");
    sleep_ms(3000);

    printf("Rebooting now...\n");
    sleep_ms(100);
    reset_usb_boot(0, 0);

    return 0;
}
