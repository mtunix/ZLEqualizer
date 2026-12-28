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
    NewMainPanel::NewMainPanel(PluginProcessor& p, zlgui::UIState& base) :
        base_(base), model_(p), view_(model_) {
        setOpaque(true);
        addAndMakeVisible(view_);
        addAndMakeVisible(name_strip_);
    }

    NewMainPanel::~NewMainPanel() {
        model_.stop();
    }

    void NewMainPanel::resized() {
        // the resize corner takes its size from here
        base_.gui.setFontSize(static_cast<float>(getWidth()) * kFontSizeOverWidth);
        view_.setBounds(getLocalBounds());
        name_strip_.setBounds(getLocalBounds().withHeight(juce::roundToInt(view_.getScale().getPlotTop())));
    }

    void NewMainPanel::startThreads() {
        model_.start();
    }

    void NewMainPanel::stopThreads() {
        model_.stop();
    }

    void NewMainPanel::repaintCallBack(const double time_stamp) {
        juce::ignoreUnused(time_stamp);
        view_.refresh();
        model_.wake();
    }

    NewMainPanel::NameStrip::NameStrip() {
        setOpaque(true);
        setBufferedToImage(true);
        setInterceptsMouseClicks(false, false);
    }

    void NewMainPanel::NameStrip::paint(juce::Graphics& g) {
        g.fillAll(look::kBar);
        const auto unit = std::min(static_cast<float>(getHeight()) / look::kBarHeight,
                                   static_cast<float>(getWidth()) / SoundScale::kDesignWidth);
        g.setColour(look::kText);
        font_->draw(g, JucePlugin_Name, look::kLegendX * unit, static_cast<float>(getHeight()) * .5f,
                    look::kFontSize * std::max(unit, look::kTextMinUnit), SoundFont::Weight::kSemiBold);
    }
}
