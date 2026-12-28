// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <array>
#include <functional>

#include "panel_controls.hpp"
#include "sound_scale.hpp"

namespace zlpanel::sound {
    /** the strip at the top: the name, Add band, Original, Undo and Redo */
    class TopBar final : public juce::Component {
    public:
        /** what the buttons look like */
        struct State {
            bool can_add{true}, original{false}, can_undo{false}, can_redo{false};

            bool operator==(const State&) const = default;
        };

        std::function<void()> onAddBand, onOriginal, onUndo, onRedo;

        /** @param original_id the ID of the parameter behind Original, for the host's menu */
        explicit TopBar(const juce::String& original_id);

        /** set the size and the place from the size of the whole picture */
        void setScale(const SoundScale& scale);

        void setState(const State& state);

        void paint(juce::Graphics& g) override;

        void paintOverChildren(juce::Graphics& g) override;

        void focusOfChildComponentChanged(FocusChangeType cause) override;

    private:
        juce::SharedResourcePointer<SoundFont> font_;
        State state_{};
        PanelButton add_{"Add band"}, original_{"Original"}, undo_{"Undo"}, redo_{"Redo"};
        /** pixels per design pixel for places, and for text and buttons, which have a smallest size */
        float unit_{1.f}, text_unit_{1.f};
        bool is_ring_visible_{false};

        void showState();

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TopBar)
    };
}
