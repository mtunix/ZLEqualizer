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

#include <juce_gui_basics/juce_gui_basics.h>

#include "sound_font.hpp"
#include "sound_model.hpp"

namespace zlpanel::sound {
    /** what the pointer and the panel do to the picture; the owner sets it with SoundView::setState() */
    struct ViewState {
        /** the band with the large dot: its panel is open, or it is being dragged or heard */
        int selected{kNoBand};
        /** the band whose colour is brought out: the one under the pointer, otherwise the selected one */
        int lit{kNoBand};
        /** the band that is being dragged; the tag says what it does, so it has no label */
        int dragged{kNoBand};
        /** the place that is heard, in Hz; 0 while not listening */
        double listening{0.0};
        /** the text at the pointer; none if empty */
        juce::String tag{};
        /** the pointer, from which the tag keeps its distance */
        juce::Point<float> pointer{};
        /** the tag is light while dragging or listening */
        bool tag_light{false};
        /** the open panel; the label of the selected band moves aside. Empty if there is none */
        juce::Rectangle<float> covered{};
        /** the panel is to the left of the pointer, so its label goes to the right */
        bool covered_left{false};
        /** the line of help, until the first edit */
        bool show_help{true};

        bool operator==(const ViewState& other) const {
            // std::equal_to compares floats without a warning; every difference counts
            return selected == other.selected && lit == other.lit && dragged == other.dragged
                && std::equal_to{}(listening, other.listening) && tag == other.tag && pointer == other.pointer
                && tag_light == other.tag_light && covered == other.covered && covered_left == other.covered_left
                && show_help == other.show_help;
        }
    };

    /**
     * the picture: paints the newest SoundFrame and says what is where
     *
     * It fills the whole window, also behind the top bar, so that its coordinates are those of SoundScale.
     * It takes no mouse events: its owner gets them.
     */
    class SoundView final : public juce::Component {
    public:
        explicit SoundView(SoundModel& model);

        /** take the newest frame, if there is one, and paint it; call this before every screen refresh */
        bool refresh();

        void setState(const ViewState& state);

        [[nodiscard]] const ViewState& getState() const { return state_; }

        /** keep the before line still while the mouse is down or the panel is open */
        void setHeld(const bool held) { model_.setHeld(held); }

        /** what is on the screen */
        [[nodiscard]] const SoundFrame& getFrame() const { return model_.getFrame(); }

        [[nodiscard]] const SoundScale& getScale() const { return scale_; }

        /** the dots of all bands, in band order */
        [[nodiscard]] const std::array<BandDot, kMaxBands>& getDots() const { return dots_; }

        /** the band under a point: its dot, or its colour; kNoBand for empty sound */
        [[nodiscard]] int findBandAt(juce::Point<float> point) const;

        /** the same for the dots alone */
        [[nodiscard]] int findDotAt(juce::Point<float> point) const;

        void paint(juce::Graphics& g) override;

        void resized() override;

    private:
        using Heights = std::array<float, kColumns>;

        /** the two lines of text at a band as a picture; making it is slow, so it is kept until the text changes */
        struct Label {
            BandLabel text{};
            /** the size of the text, and the pixels of the picture for each of the component */
            float unit{0.f}, pixels{0.f};
            /** the width of the first line */
            float width{0.f};
            juce::Image image;
        };

        SoundModel& model_;
        juce::SharedResourcePointer<SoundFont> font_;
        ViewState state_{};
        SoundScale scale_{};
        /** pixels per design pixel, and the same for text, which has a smallest size */
        float unit_{1.f}, text_unit_{1.f};

        Heights before_{}, after_{}, now_{};
        std::array<BandDot, kMaxBands> dots_{};
        std::array<Label, kMaxBands> labels_{};
        juce::Path area_, region_, line_, dashes_, stripes_;
        juce::GlyphArrangement still_text_, legend_text_, help_text_, tag_text_;
        float tag_width_{0.f};
        std::array<float, 4> legend_x_{};

        void updateHeights();

        void updateStillText();

        void updateTag();

        /** make the outline from the baseline up to a line */
        void makeArea(const Heights& heights);

        void makeLine(const Heights& heights);

        /** make the area between before and after, where after is above (sign 1) or below it (sign -1) */
        bool makeRegion(float sign);

        [[nodiscard]] juce::ColourGradient getGradient(float sign, float alpha) const;

        void makeStripes();

        void paintSound(juce::Graphics& g);

        void paintChange(juce::Graphics& g);

        void paintLines(juce::Graphics& g);

        void paintArrows(juce::Graphics& g) const;

        void paintDots(juce::Graphics& g) const;

        void paintLabels(juce::Graphics& g);

        void paintLegend(juce::Graphics& g) const;

        void paintTag(juce::Graphics& g) const;

        void updateLabel(size_t band, float pixels);

        [[nodiscard]] static bool isUp(const FrameBand& band);

        [[nodiscard]] static bool isWaiting(const FrameBand& band);

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundView)
    };
}
