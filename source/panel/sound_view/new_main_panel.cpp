// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "new_main_panel.hpp"

#include "../helper/panel_constants.hpp"

namespace zlpanel::sound {
    namespace {
        // sizes are given for a window 1280 pixels wide
        constexpr float kDesignWidth = 1280.f;
        constexpr float kBarHeight = 56.f;

        const juce::Colour kBackground{0xff12171c};
        const juce::Colour kBar{0xff1b2229};
        const juce::Colour kText{0xfff3f6f8};
        const juce::Colour kQuietText{0xff93a1ad};
    }

    NewMainPanel::NewMainPanel(PluginProcessor& p, zlgui::UIState& base) :
        p_ref_(p), base_(base) {
        juce::ignoreUnused(p_ref_);
        setOpaque(true);
    }

    void NewMainPanel::paint(juce::Graphics& g) {
        g.fillAll(kBackground);

        const auto scale = static_cast<float>(getWidth()) / kDesignWidth;
        auto bound = getLocalBounds().toFloat();
        auto bar = bound.removeFromTop(kBarHeight * scale);
        g.setColour(kBar);
        g.fillRect(bar);

        g.setFont(juce::FontOptions(17.f * scale));
        g.setColour(kText);
        g.drawText(JucePlugin_Name, bar.withTrimmedLeft(20.f * scale), juce::Justification::centredLeft);
        g.setColour(kQuietText);
        g.drawText("The new interface goes here", bound, juce::Justification::centred);
    }

    void NewMainPanel::resized() {
        // the resize corner takes its size from here
        base_.gui.setFontSize(static_cast<float>(getWidth()) * kFontSizeOverWidth);
    }

    void NewMainPanel::startThreads() {
    }

    void NewMainPanel::stopThreads() {
    }

    void NewMainPanel::repaintCallBack(const double time_stamp) {
        juce::ignoreUnused(time_stamp);
    }
}
