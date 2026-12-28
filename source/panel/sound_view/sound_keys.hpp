// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "band_words.hpp"

namespace zlpanel::sound {
    /** what a key does, wherever the focus is; a dot with the focus has some more keys of its own */
    struct KeyCommand {
        enum class Kind { kOriginal, kAddBand, kOnOff, kDynamic, kShape, kHear, kDelete, kClose, kUndo, kRedo };

        Kind kind;
        /** for kShape */
        Shape shape{Shape::kBell};

        /** the others work on a band */
        [[nodiscard]] bool needsBand() const {
            return kind != Kind::kOriginal && kind != Kind::kAddBand && kind != Kind::kClose && kind != Kind::kUndo
                && kind != Kind::kRedo;
        }

        /** holding the key down does it again and again */
        [[nodiscard]] bool repeats() const { return kind == Kind::kUndo || kind == Kind::kRedo; }
    };

    /** nothing for every key that belongs to the host, above all Space */
    [[nodiscard]] inline std::optional<KeyCommand> getKeyCommand(const juce::KeyPress& key) {
        using Kind = KeyCommand::Kind;
        const auto mods = key.getModifiers();
        if (mods.isAltDown()) {
            return std::nullopt;
        }
        // Ctrl, or Cmd on a Mac
        if (mods.isCommandDown()) {
            const auto letter = juce::CharacterFunctions::toLowerCase(static_cast<juce::juce_wchar>(key.getKeyCode()));
            if (letter == 'z') {
                return KeyCommand{mods.isShiftDown() ? Kind::kRedo : Kind::kUndo};
            }
            if (letter == 'y' && !mods.isShiftDown()) {
                return KeyCommand{Kind::kRedo};
            }
            return std::nullopt;
        }
        if (mods.isCtrlDown()) {
            return std::nullopt;
        }
        if (!mods.isShiftDown()) {
            if (key.isKeyCode(juce::KeyPress::escapeKey)) {
                return KeyCommand{Kind::kClose};
            }
            if (key.isKeyCode(juce::KeyPress::deleteKey)) {
                return KeyCommand{Kind::kDelete};
            }
        }
        const auto text = key.getTextCharacter();
        // on some keyboards the digits need Shift
        if (text >= '1' && text <= '5') {
            return KeyCommand{Kind::kShape, static_cast<Shape>(text - '1')};
        }
        if (mods.isShiftDown()) {
            return std::nullopt;
        }
        switch (juce::CharacterFunctions::toLowerCase(text)) {
        case 'o': return KeyCommand{Kind::kOriginal};
        case 'n': return KeyCommand{Kind::kAddBand};
        case 'b': return KeyCommand{Kind::kOnOff};
        case 'd': return KeyCommand{Kind::kDynamic};
        case 's': return KeyCommand{Kind::kHear};
        default: return std::nullopt;
        }
    }
}
