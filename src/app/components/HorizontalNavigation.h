#pragma once

#include <stdint.h>

// Converts horizontal Hall edges into deliberate menu actions. No filtering
// is applied to vertical movement or to USB mouse input.
class HorizontalNavigation {
public:
    enum class Action { None, Back, Select };

    HorizontalNavigation(uint16_t threshold, uint32_t windowMs,
                         uint32_t verticalGuardMs, uint32_t releaseMs)
        : _threshold(threshold), _windowMs(windowMs),
          _verticalGuardMs(verticalGuardMs), _releaseMs(releaseMs) {}

    void setThreshold(uint16_t threshold) { _threshold = threshold ? threshold : 1; reset(); }
    void clearCandidate() { _direction = 0; _count = 0; }
    void reset() {
        clearCandidate();
        _verticalSeen = false;
        _locked = false;
    }

    Action update(uint32_t now, uint16_t up, uint16_t down,
                  uint16_t left, uint16_t right) {
        const bool horizontal = left || right;
        if (_locked && now - _lastHorizontal >= _releaseMs) _locked = false;
        if (horizontal) _lastHorizontal = now;

        // Vertical input takes priority; ignore incidental horizontal edges
        // both during scrolling and for a short time afterwards.
        if (up || down) {
            _lastVertical = now;
            _verticalSeen = true;
            clearCandidate();
            return Action::None;
        }
        if (_verticalSeen && now - _lastVertical >= _verticalGuardMs)
            _verticalSeen = false;

        if (_locked || _verticalSeen || (left && right)) {
            clearCandidate();
            return Action::None;
        }
        if (_count && now - _startedAt >= _windowMs) clearCandidate();
        if (!horizontal) return Action::None;

        const int8_t direction = right ? 1 : -1;
        if (_direction != direction || !_count) {
            clearCandidate();
            _direction = direction;
            _startedAt = now;
        }
        const uint32_t count = uint32_t(_count) + (right ? right : left);
        if (count < _threshold) {
            _count = static_cast<uint16_t>(count);
            return Action::None;
        }

        clearCandidate();
        _locked = true;
        // Require a pause in horizontal movement before another menu action.
        return direction > 0 ? Action::Select : Action::Back;
    }

private:
    uint16_t _threshold;
    const uint32_t _windowMs, _verticalGuardMs, _releaseMs;
    int8_t _direction = 0;
    uint16_t _count = 0;
    uint32_t _startedAt = 0, _lastVertical = 0, _lastHorizontal = 0;
    bool _verticalSeen = false, _locked = false;
};
