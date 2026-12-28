// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../PluginProcessor.hpp"
#include "../../state/ui_state.hpp"

#include "sound_model.hpp"
#include "sound_view.hpp"

namespace zlpanel::sound {
    /**
     * the whole new interface, used by PluginEditor in place of zlpanel::MainPanel
     *
     * The two must never exist at the same time: the analyzer FIFO has one reader.
     */
    class NewMainPanel final : public juce::Component {
    public:
        explicit NewMainPanel(PluginProcessor& p, zlgui::UIState& base);

        ~NewMainPanel() override;

        void resized() override;

        /** called when the editor becomes visible */
        void startThreads();

        /** called when the editor is hidden */
        void stopThreads();

        /**
         * called before every screen refresh while the editor is visible
         * @param time_stamp seconds
         */
        void repaintCallBack(double time_stamp);

    private:
        /** an empty strip with the name, until there is a top bar with buttons */
        class NameStrip final : public juce::Component {
        public:
            NameStrip();

            void paint(juce::Graphics& g) override;

        private:
            juce::SharedResourcePointer<SoundFont> font_;
        };

        zlgui::UIState& base_;
        SoundModel model_;
        SoundView view_;
        NameStrip name_strip_;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NewMainPanel)
    };
}
