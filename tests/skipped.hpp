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

/** what cannot be checked everywhere: a display or the keyboard may be missing. It must never look like a success */
namespace zltest {
    struct Skipped {
        int count{0};
        /** --require-display: what is skipped has failed */
        bool is_failure{false};

        static Skipped& get() {
            static Skipped skipped;
            return skipped;
        }
    };

    /** say what was not checked, and why; the runner counts these */
    inline void skip(juce::UnitTest& test, const juce::String& what) {
        auto& skipped = Skipped::get();
        ++skipped.count;
        test.logMessage("SKIPPED: " + what);
        if (skipped.is_failure) {
            test.expect(false, "skipped: " + what);
        }
    }

    /** @return whether there is a display; without one, what needs it is skipped */
    inline bool needsDisplay(juce::UnitTest& test, const juce::String& what) {
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr) {
            return true;
        }
        skip(test, what + " (no display)");
        return false;
    }

    /** @return the same for a component that should have the keyboard; without a window manager, windows may not get it */
    inline bool needsKeyboard(juce::UnitTest& test, const bool has_it, const juce::String& what) {
        if (!has_it) {
            skip(test, what + " (no keyboard focus)");
        }
        return has_it;
    }
}
