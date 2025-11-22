# kb-tester

This is a program for the RP2040 (Pico) that, when connected via USB to a host, presents itself as a keyboard and types
in the characters stored in files ./test-data/*.

## Purpose

Another of my Pico programs, ../hid-proxy, acts as a "keyboard proxy". That is, it plugs in to a host computer's USB
port, and then a real keyboard plugs in to the Pico. Generally when a key is pressed on the physical keyboard, the Pico
sees it and passes that keystroke on to the host unchanged. If a "magic" combination of keys is pressed then the Pico
may replay saved "macros" etc. In other words, it is like a hardware macro keyboard.

Recently, it feels like keystrokes are getting lost - I type on the keyboard and keystrokes go missing. This is very
subjective, though, and I could be imagining it. I want this program to do the typing for me, so I have an objective
measure of lost keystrokes.

## How It Works

When powering up, the Pico will configure itself as a simple USB HID keyboard on the Pico's native USB port. There are
plenty of examples of this in the [Pico Examples]($HOME/pico/pico-examples). Or the [HID Proxy](../hid-proxy) could
be used as an example - that program contains much unrelated complexity though.

After a few seconds, the Pico will start "typing" the contents of the file(s) in the ./test-data directory. First it
should type the text in a similar way to a human, i.e. at human speed and with randomised delays between keystrokes.
Then it should type it as fast as the USB connection allows it.

**Important** The host is assuming the Pico is a *UK QWERTY* keyboard. The Pico must translate characters into keycodes
using that locality (../hid-proxy has conversion tables which you can copy).

## How It Will Be Used

1. On a host machine I will open a "Text Editor" window, and then I will plug the Pico directly into the host. I can
   then diff the resulting test against what is expected. That gives me a baseline confidence.
2. I will then repeat the process with the hid-proxy device between the host and the kb-tester.
3. If my suspicions are confirmed I will repeat against earlier versions of the hid-proxy software, until I find the cause.

## Implementation Notes

- The Pico examples are in %HOME/pico/pico-examples.
- The Pico SDK is in %HOME/pico/pico-sdk.