// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "logo_panel.hpp"
#include "BinaryData.h"

namespace zlpanel {
    LogoPanel::LogoPanel(PluginProcessor&, zlgui::UIState& base,
                         const multilingual::TooltipHelper& tooltip_helper) :
        base_(base),
        logo_drawable_(juce::Drawable::createFromImageData(BinaryData::logo_svg, BinaryData::logo_svgSize)) {
        juce::ignoreUnused(tooltip_helper);
        setAlpha(.5f);

        SettableTooltipClient::setTooltip(tooltip_helper.getToolTipText(multilingual::kPluginLogo));
    }

    void LogoPanel::paint(juce::Graphics& g) {
        const auto colour = base_.gui.getTextColour();
        if (const auto* logo = logo_drawable_.get(colour)) {
            logo->drawWithin(g, getLocalBounds().toFloat(), juce::RectanglePlacement::centred, 1.f);
        }
    }

    void LogoPanel::mouseEnter(const juce::MouseEvent&) {
        setAlpha(.75f);
    }

    void LogoPanel::mouseExit(const juce::MouseEvent&) {
        setAlpha(.5f);
    }

    void LogoPanel::mouseDown(const juce::MouseEvent&) {
        const auto panel_open = static_cast<float>(base_.getPanelProperty(zlgui::kUISettingPanel));
        base_.setPanelProperty(zlgui::kUISettingPanel, panel_open < .5f ? 1.f : 0.f);
    }
}
