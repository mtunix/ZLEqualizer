// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace zlpanel::sound {
    /**
     * what the mouse, the keys and the clock say right now, whatever events have arrived
     *
     * The system can keep back the event that a button or a key went up. So everything that lasts as long as something
     * is held asks here again and again. Tests and the snapshot tool put their own answers in its place.
     *
     * On macOS, JUCE has no other answer than the last events, so there a button or a key that went up unnoticed is
     * still down here. Then only the other reasons to end something are left: the focus, the window, the next event.
     */
    class InputState {
    public:
        InputState() = default;

        virtual ~InputState() = default;

        /** as events name them: left is the button for clicking, also if the user has exchanged the two */
        [[nodiscard]] virtual juce::ModifierKeys getMouseButtons() const;

        [[nodiscard]] static juce::ModifierKeys exchangeLeftAndRight(juce::ModifierKeys buttons);

        /** while a button is down, JUCE neither sends a click for another one nor names it in the event of a drag */
        [[nodiscard]] bool isAnotherButtonDown() const {
            const auto buttons = getMouseButtons();
            return buttons.isRightButtonDown() || buttons.isMiddleButtonDown();
        }

        [[nodiscard]] virtual bool isKeyDown(const juce::KeyPress& key) const {
            return juce::KeyPress::isKeyCurrentlyDown(key.getKeyCode());
        }

        [[nodiscard]] virtual double getMilliseconds() const { return juce::Time::getMillisecondCounterHiRes(); }

        /** the one to ask, on the message thread */
        [[nodiscard]] static const InputState& get() {
            static const InputState real;
            return getReplacement() != nullptr ? *getReplacement() : real;
        }

        /** as long as this exists, everybody asks another one */
        class ScopedReplacement {
        public:
            explicit ScopedReplacement(const InputState& state) :
                previous_(getReplacement()) {
                getReplacement() = &state;
            }

            ~ScopedReplacement() { getReplacement() = previous_; }

        private:
            const InputState* previous_;

            JUCE_DECLARE_NON_COPYABLE(ScopedReplacement)
        };

    private:
        static const InputState*& getReplacement() {
            static const InputState* replacement{nullptr};
            return replacement;
        }

        JUCE_DECLARE_NON_COPYABLE(InputState)
    };
}
