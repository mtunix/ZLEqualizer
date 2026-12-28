// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "top_bar.hpp"

namespace zlpanel::sound {
    namespace {
        constexpr float kMargin = 20.f;
        constexpr float kButtonPadding = 15.f;
        constexpr float kButtonGap = 6.f;
        /** between a button and the edges of a very low bar */
        constexpr float kMinSpace = 2.f;
    }

    TopBar::TopBar(const juce::String& original_id) {
        setOpaque(true);
        setTitle(JucePlugin_Name);
        original_.setToggleable(true);
        original_.setComponentID(original_id);
        add_.onClick = [this] { juce::NullCheckedInvocation::invoke(onAddBand); };
        original_.onClick = [this] { juce::NullCheckedInvocation::invoke(onOriginal); };
        undo_.onClick = [this] { juce::NullCheckedInvocation::invoke(onUndo); };
        redo_.onClick = [this] { juce::NullCheckedInvocation::invoke(onRedo); };
        auto order = 0;
        for (auto* button : {&add_, &original_, &undo_, &redo_}) {
            addAndMakeVisible(*button);
            button->setExplicitFocusOrder(++order);
        }
        showState();
    }

    void TopBar::setScale(const SoundScale& scale) {
        setBounds(0, 0, juce::roundToInt(scale.getWidth()), juce::roundToInt(scale.getPlotTop()));
        unit_ = scale.getUnit();
        text_unit_ = std::max(unit_, look::kTextMinUnit);

        const auto height = std::min(look::kButtonHeight * text_unit_,
                                     static_cast<float>(getHeight()) - 2.f * kMinSpace);
        const auto y = (static_cast<float>(getHeight()) - height) * .5f;
        const auto get_width = [&](const PanelButton& button) {
            return font_->getLine(button.getButtonText(), look::kFontSize * text_unit_, SoundFont::Weight::kMedium)
                .width + 2.f * kButtonPadding * text_unit_;
        };
        const auto place = [&](PanelButton& button, const float x, const float width) {
            button.setBounds(juce::Rectangle(x, y, width, height).toNearestInt());
            button.setUnit(text_unit_);
        };
        auto right = scale.getWidth() - kMargin * unit_;
        for (auto* button : {&redo_, &undo_, &original_}) {
            const auto width = get_width(*button);
            place(*button, right - width, width);
            right -= width + kButtonGap * text_unit_;
        }
        const auto width = get_width(add_);
        place(add_, (scale.getWidth() - width) * .5f, width);
        repaint();
    }

    void TopBar::setState(const State& state) {
        if (state != state_) {
            state_ = state;
            showState();
        }
    }

    void TopBar::showState() {
        add_.setEnabled(state_.can_add);
        original_.setToggleState(state_.original, juce::dontSendNotification);
        undo_.setEnabled(state_.can_undo);
        redo_.setEnabled(state_.can_redo);
    }

    void TopBar::paint(juce::Graphics& g) {
        g.fillAll(look::kBar);
        g.setColour(look::kText);
        font_->draw(g, JucePlugin_Name, kMargin * unit_, static_cast<float>(getHeight()) * .5f,
                    look::kFontSize * text_unit_, SoundFont::Weight::kSemiBold);
    }

    void TopBar::paintOverChildren(juce::Graphics& g) {
        const auto* focused = getCurrentlyFocusedComponent();
        if (is_ring_visible_ && focused != nullptr && focused != this && isParentOf(focused)) {
            const auto width = 2.f * text_unit_;
            g.setColour(look::kFocus);
            g.drawRoundedRectangle(focused->getBounds().toFloat().expanded(width),
                                   (look::kButtonCorner + 1.f) * text_unit_, width);
        }
    }

    void TopBar::focusOfChildComponentChanged(const FocusChangeType cause) {
        // a click does not need the ring, as in a browser
        is_ring_visible_ = cause == focusChangedByTabKey;
        repaint();
    }
}
