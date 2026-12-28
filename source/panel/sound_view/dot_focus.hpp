// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "sound_look.hpp"

namespace zlpanel::sound {
    /**
     * the part of a dot that takes the keyboard focus and has a name for screen readers
     *
     * SoundView paints the dot, and SoundGestures finds it for the mouse, which goes through this.
     */
    class DotFocus final : public juce::Component {
    public:
        /** as wide as the reach of the mouse in the mock */
        static constexpr float kSize = 32.f;

        /** Return was pressed */
        std::function<void()> onOpen;
        /** steps to the right and upwards, -1, 0 or 1 */
        std::function<void(int, int)> onMove;
        std::function<void()> onDelete;

        DotFocus() {
            setInterceptsMouseClicks(false, false);
            setWantsKeyboardFocus(true);
        }

        void setUnit(const float unit) { unit_ = unit; }

        void paint(juce::Graphics& g) override {
            if (hasKeyboardFocus(false)) {
                const auto width = 2.f * unit_;
                g.setColour(look::kFocus);
                g.drawEllipse(getLocalBounds().toFloat().reduced(width), width);
            }
        }

        bool keyPressed(const juce::KeyPress& key) override {
            if (key.getModifiers().isAnyModifierKeyDown()) {
                return false;
            }
            const auto is = [&key](const int code) { return key.isKeyCode(code); };
            if (is(juce::KeyPress::returnKey)) {
                juce::NullCheckedInvocation::invoke(onOpen);
            } else if (is(juce::KeyPress::leftKey) || is(juce::KeyPress::rightKey)) {
                juce::NullCheckedInvocation::invoke(onMove, is(juce::KeyPress::rightKey) ? 1 : -1, 0);
            } else if (is(juce::KeyPress::downKey) || is(juce::KeyPress::upKey)) {
                juce::NullCheckedInvocation::invoke(onMove, 0, is(juce::KeyPress::upKey) ? 1 : -1);
            } else if (is(juce::KeyPress::deleteKey) || is(juce::KeyPress::backspaceKey)) {
                juce::NullCheckedInvocation::invoke(onDelete);
            } else {
                return false;
            }
            return true;
        }

        void focusGained(FocusChangeType) override { repaint(); }

        void focusLost(FocusChangeType) override { repaint(); }

    private:
        float unit_{1.f};

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
            return std::make_unique<juce::AccessibilityHandler>(
                *this, juce::AccessibilityRole::button,
                juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [this] {
                    juce::NullCheckedInvocation::invoke(onOpen);
                }));
        }

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DotFocus)
    };
}
