// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "input_state.hpp"

#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace zlpanel::sound {
    juce::ModifierKeys InputState::getMouseButtons() const {
        const auto buttons = juce::ModifierKeys::getCurrentModifiersRealtime().withOnlyMouseButtons();
#if JUCE_WINDOWS
        // JUCE asks for the buttons as they are on the mouse, but events come as the user has set them up
        if (GetSystemMetrics(SM_SWAPBUTTON) != 0) {
            return exchangeLeftAndRight(buttons);
        }
#endif
        return buttons;
    }

    juce::ModifierKeys InputState::exchangeLeftAndRight(const juce::ModifierKeys buttons) {
        constexpr int left = juce::ModifierKeys::leftButtonModifier, right = juce::ModifierKeys::rightButtonModifier;
        return buttons.withoutFlags(left | right)
            .withFlags((buttons.isLeftButtonDown() ? right : 0) | (buttons.isRightButtonDown() ? left : 0));
    }
}
