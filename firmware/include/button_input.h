#pragma once

#include <stdint.h>

namespace gyvertwink {
enum class ButtonEvent : uint8_t { None, Single, Double, Hold };

// Debounced click detector for a momentary push button.
// - A raw level is accepted only after it stays unchanged for debounceMs,
//   so contact bounce never produces extra presses or releases.
// - Clicks are counted on release and reported clickGapMs after the last
//   release. A single click therefore waits for the double-click window to
//   close and is never reported as the first half of a double click.
// - A press held for longPressMs or more cancels the whole sequence.
//   More than two quick clicks are discarded as well.
// - A press held for holdMs or more reports Hold once, while still held.
// - A button that is already pressed at begin() is ignored until released.
class ClickButton {
public:
    static constexpr uint16_t debounceMs = 30;
    static constexpr uint16_t clickGapMs = 350;
    static constexpr uint16_t longPressMs = 800;
    static constexpr uint16_t holdMs = 5000;

    void begin(bool pressed, uint32_t now) {
        raw_ = stable_ = pressed;
        held_ = pressed;
        rawChangedAt_ = pressedAt_ = releasedAt_ = now;
        clicks_ = 0;
        cancelled_ = pressed;
    }

    ButtonEvent tick(bool pressed, uint32_t now) {
        if (pressed != raw_) {
            raw_ = pressed;
            rawChangedAt_ = now;
        }
        if (raw_ != stable_ && now - rawChangedAt_ >= debounceMs) {
            stable_ = raw_;
            if (stable_) {
                pressedAt_ = rawChangedAt_;
            } else {
                if (!cancelled_ && clicks_ < 0xFF) ++clicks_;
                cancelled_ = false;
                held_ = false;
                releasedAt_ = rawChangedAt_;
            }
        }
        if (stable_ && !cancelled_ && now - pressedAt_ >= longPressMs) {
            cancelled_ = true;
            clicks_ = 0;
        }
        if (stable_ && !held_ && now - pressedAt_ >= holdMs) {
            held_ = true;
            return ButtonEvent::Hold;
        }
        if (!stable_ && raw_ == stable_ && clicks_ && now - releasedAt_ >= clickGapMs) {
            const uint8_t count = clicks_;
            clicks_ = 0;
            if (count == 1) return ButtonEvent::Single;
            if (count == 2) return ButtonEvent::Double;
        }
        return ButtonEvent::None;
    }

private:
    bool raw_ = false;
    bool stable_ = false;
    bool cancelled_ = false;
    bool held_ = false;
    uint8_t clicks_ = 0;
    uint32_t rawChangedAt_ = 0;
    uint32_t pressedAt_ = 0;
    uint32_t releasedAt_ = 0;
};
}  // namespace gyvertwink
