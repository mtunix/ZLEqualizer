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
#include <memory>

#include "band_edit.hpp"
#include "panel_controls.hpp"
#include "sound_scale.hpp"

namespace zlpanel::sound {
    /**
     * where the panel is; all points are in the coordinates of its parent
     *
     * The panel opens to the right of the pointer and downwards. Where it does not fit it goes to the left or upwards,
     * and its rows are turned around too, so that Delete is always the control nearest to the pointer.
     */
    struct PanelPlace {
        juce::Point<float> pointer;
        bool left{false}, up{false};
        /** the panel has to stay in here */
        juce::Rectangle<float> area;
        /** pixels per design pixel */
        float unit{1.f};

        /** choose the sides for a panel with a height in design pixels */
        [[nodiscard]] static PanelPlace choose(juce::Point<float> pointer, float height,
                                               juce::Rectangle<float> area, float unit);

        /** the panel itself, without its shadow; the height can change while it is open */
        [[nodiscard]] juce::Rectangle<float> getBox(float height) const;
    };

    /** how far a point is from the panel, 0 if it is inside */
    [[nodiscard]] float getDistance(juce::Rectangle<float> box, juce::Point<float> point);

    /** true if the pointer is so far away that the panel should close; box and point in the same coordinates */
    [[nodiscard]] bool isPointerFarFromPanel(juce::Rectangle<float> box, juce::Point<float> pointer, float unit);

    /**
     * the controls of one band, beside the pointer
     *
     * Add it to the view that shows the sound, call setScale when that changes its size, and open. It follows its band
     * by itself. The component is larger than what one sees, because of the shadow; there the mouse goes through.
     *
     * It closes by itself on Escape, on Delete, and when the band is gone. Everything else is for the owner: a click
     * elsewhere, and a pointer that is far away while the panel is not busy.
     */
    class BandPanel final : public juce::Component, private juce::Timer {
    public:
        /** the band to hear, while Hold to hear is held; onHearEnd always follows */
        std::function<void(size_t band)> onHear;
        std::function<void()> onHearEnd;
        /** it is closed, for whatever reason */
        std::function<void()> onClose;

        explicit BandPanel(BandEdit& edit);

        ~BandPanel() override;

        /** the size of the parent; the panel is not drawn smaller than one can read, but it always fits */
        void setScale(const SoundScale& scale);

        /** true: no fading in */
        void setReducedMotion(bool reduced) { reduced_motion_ = reduced; }

        /** @param pointer in the coordinates of the parent */
        void open(size_t band, juce::Point<float> pointer);

        /** takes a number that is being typed, and ends a drag and hearing */
        void close();

        [[nodiscard]] bool isOpen() const { return is_open_; }

        /** the band it is open for */
        [[nodiscard]] size_t getBand() const { return band_; }

        /** what one sees, in the coordinates of the parent */
        [[nodiscard]] juce::Rectangle<float> getBox() const { return box_; }

        [[nodiscard]] const PanelPlace& getPlace() const { return place_; }

        /** @param pointer in the coordinates of the parent */
        [[nodiscard]] bool isFar(juce::Point<float> pointer) const;

        /** while the user drags, types, listens or chooses a shape here, it should not be closed */
        [[nodiscard]] bool isBusy() const;

        /** show the parameters as they are now; happens by itself 30 times a second */
        void refresh();

        /** show Hold to hear as pressed, when the owner starts hearing with a key */
        void setHearing(bool hearing);

        /** while the original is heard, this band cannot be */
        void setOriginal(const bool original) { hear_.setEnabled(!original); }

        /** let go of Hold to hear, although the mouse or the key is still down */
        void stopHearing() { hear_.release(); }

        /** take a number that is being typed, before something else changes the band */
        void finishTyping();

        // juce::Component

        void paint(juce::Graphics& g) override;

        void paintOverChildren(juce::Graphics& g) override;

        bool hitTest(int x, int y) override;

        bool keyPressed(const juce::KeyPress& key) override;

        void mouseDown(const juce::MouseEvent& e) override;

        void focusOfChildComponentChanged(FocusChangeType cause) override;

    private:
        static constexpr size_t kFields = 6;

        /** a name, a slider and a number */
        struct Row {
            Field field;
            std::unique_ptr<PanelSlider> slider;
            std::unique_ptr<NumberBox> number;
            juce::Rectangle<float> name_area;
        };

        BandEdit& edit_;
        size_t band_{0};
        bool is_open_{false}, reduced_motion_{false}, is_ring_visible_{false};
        SoundScale scale_;
        PanelPlace place_;
        /** what one sees; the rows that come and go may be on the near side of the others, where there is room */
        juce::Rectangle<float> box_;
        bool rows_near_{false};
        BandValues values_;
        PanelMenuLook menu_look_;
        PanelButton delete_{"Delete"}, on_{"On"}, dynamic_{"Only when too loud"};
        HoldButton hear_{"Hold to hear"};
        juce::ComboBox shape_;
        std::array<Row, kFields> rows_;
        juce::Rectangle<float> sentence_area_;
        juce::uint32 opened_at_{0};
        juce::Image shadow_;
        /** only while it is open */
        std::unique_ptr<juce::TooltipWindow> tooltip_;
        juce::SharedResourcePointer<SoundFont> font_;

        [[nodiscard]] float getDesignHeight() const;

        /** from the component's corner to the corner of what one sees */
        [[nodiscard]] int getMargin() const;

        [[nodiscard]] juce::Rectangle<float> getLocalBox() const;

        Row makeRow(Field field);

        void typeValue(Field field, const juce::String& text);

        void showValues();

        void place();

        /** choose the side of the pointer and the place anew */
        void choosePlace(juce::Point<float> pointer);

        /** make room for more rows or take it away; the others stay where they are, if it fits */
        void changeHeight();

        void layOut();

        void updateFade();

        void timerCallback() override;

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BandPanel)
    };
}
