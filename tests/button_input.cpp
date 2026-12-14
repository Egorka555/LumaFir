#include <assert.h>
#include <stdint.h>

#include "button_input.h"

using namespace gyvertwink;

namespace {
struct Pin {
    ClickButton button;
    uint32_t now = 1000;
    int singles = 0;
    int doubles = 0;
    int holds = 0;

    Pin() { button.begin(false, now); }

    // Hold a level for ms milliseconds, sampling every step ms.
    void hold(bool pressed, uint32_t ms, uint32_t step = 1) {
        for (uint32_t elapsed = 0; elapsed < ms; elapsed += step, now += step) {
            const auto event = button.tick(pressed, now);
            singles += event == ButtonEvent::Single;
            doubles += event == ButtonEvent::Double;
            holds += event == ButtonEvent::Hold;
        }
    }
    void bounce(bool target) {
        for (int i = 0; i < 4; ++i) {
            hold(target, 2);
            hold(!target, 1);
        }
    }
    void click(uint32_t pressMs = 90) {
        bounce(true);
        hold(true, pressMs);
        bounce(false);
    }
    void idle() { hold(false, 1000); }
};
}  // namespace

int main() {
    {  // Holding 5 s reports Hold once and no click; a short hold reports nothing.
        Pin pin;
        pin.bounce(true);
        pin.hold(true, ClickButton::holdMs - 100);
        assert(pin.holds == 0);
        pin.hold(true, 3000);
        assert(pin.holds == 1);
        pin.bounce(false);
        pin.idle();
        assert(pin.holds == 1 && pin.singles == 0 && pin.doubles == 0);
        pin.click(1500);
        pin.idle();
        assert(pin.holds == 1 && pin.singles == 0);
    }
    {  // A button already pressed at start never reports Hold for that press.
        Pin pin;
        pin.button.begin(true, pin.now);
        pin.hold(true, ClickButton::holdMs + 500);
        assert(pin.holds == 0);
    }
    {  // Bouncy single click: one event, only after the double-click window.
        Pin pin;
        pin.click();
        pin.hold(false, ClickButton::clickGapMs - 50);
        assert(pin.singles == 0 && pin.doubles == 0);
        pin.idle();
        assert(pin.singles == 1 && pin.doubles == 0);
    }
    {  // Double click with bounce on every edge.
        Pin pin;
        pin.click();
        pin.hold(false, 150);
        pin.click();
        pin.idle();
        assert(pin.singles == 0 && pin.doubles == 1);
    }
    {  // Two clicks far apart are two singles.
        Pin pin;
        pin.click();
        pin.idle();
        pin.click();
        pin.idle();
        assert(pin.singles == 2 && pin.doubles == 0);
    }
    {  // Short glitches below the debounce time are ignored.
        Pin pin;
        for (int i = 0; i < 20; ++i) {
            pin.hold(true, ClickButton::debounceMs - 5);
            pin.hold(false, 40);
        }
        pin.idle();
        assert(pin.singles == 0 && pin.doubles == 0);
    }
    {  // A long press cancels, also when it follows a click.
        Pin pin;
        pin.click(ClickButton::longPressMs + 100);
        pin.idle();
        pin.click();
        pin.hold(false, 100);
        pin.click(ClickButton::longPressMs + 100);
        pin.idle();
        assert(pin.singles == 0 && pin.doubles == 0);
    }
    {  // Three quick clicks are discarded, not mistaken for single or double.
        Pin pin;
        pin.click();
        pin.hold(false, 120);
        pin.click();
        pin.hold(false, 120);
        pin.click();
        pin.idle();
        assert(pin.singles == 0 && pin.doubles == 0);
    }
    {  // Slow main loop: samples every 40 ms still separate single and double.
        Pin pin;
        pin.hold(true, 120, 40);
        pin.hold(false, 160, 40);
        pin.hold(true, 120, 40);
        pin.hold(false, 1000, 40);
        assert(pin.singles == 0 && pin.doubles == 1);
        pin.hold(true, 120, 40);
        pin.hold(false, 1000, 40);
        assert(pin.singles == 1 && pin.doubles == 1);
    }
    {  // Held at start-up: ignored until released.
        Pin pin;
        pin.button.begin(true, pin.now);
        pin.hold(true, 300);
        pin.idle();
        assert(pin.singles == 0 && pin.doubles == 0);
        pin.click();
        pin.idle();
        assert(pin.singles == 1);
    }
    {  // millis() wrap-around.
        Pin pin;
        pin.now = 0xFFFFFF00UL;
        pin.button.begin(false, pin.now);
        pin.click();
        pin.hold(false, 100);
        pin.click();
        pin.idle();
        assert(pin.doubles == 1 && pin.singles == 0);
    }
    return 0;
}
