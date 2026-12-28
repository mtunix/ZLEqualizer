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
#include <optional>
#include <vector>

#include "../../PluginProcessor.hpp"
#include "../../state/ui_state.hpp"

#include "band_edit.hpp"
#include "band_panel.hpp"
#include "dot_focus.hpp"
#include "input_state.hpp"
#include "listening.hpp"
#include "sound_gestures.hpp"
#include "sound_keys.hpp"
#include "sound_model.hpp"
#include "sound_view.hpp"
#include "top_bar.hpp"

namespace zlpanel::sound {
    /** the size of the window until the user chooses one: large enough to read, but not larger than the display */
    [[nodiscard]] juce::Point<int> getFirstSize();

    /** the same for a display with so much room */
    [[nodiscard]] juce::Point<int> getFirstSize(juce::Rectangle<int> display);

    /**
     * the whole new interface, used by PluginEditor in place of zlpanel::MainPanel
     *
     * The two must never exist at the same time: the analyzer FIFO has one reader.
     *
     * It puts the parts together. The mouse on the picture goes to SoundGestures, and the keys are handled here.
     * Listening ends here too, whoever started it: checkInput() looks for every reason to end it, for as long as
     * something is heard or held.
     */
    class NewMainPanel final : public juce::Component, private SoundGestures::Scene, private juce::Timer {
    public:
        explicit NewMainPanel(PluginProcessor& p, zlgui::UIState& base);

        ~NewMainPanel() override;

        /** called when the editor becomes visible */
        void startThreads();

        /** called when the editor is hidden */
        void stopThreads();

        /**
         * called before every screen refresh while the editor is visible
         * @param time_stamp seconds
         */
        void repaintCallBack(double time_stamp);

        /**
         * let time pass for what is held, and end what must not go on
         *
         * happens by itself while a mouse button or a key is down or something is heard; tests call it themselves
         */
        void checkInput();

        /** back to the full sound, whoever started listening */
        void endListening();

        // to look at

        [[nodiscard]] const SoundView& getView() const { return view_; }

        [[nodiscard]] const BandPanel& getBandPanel() const { return panel_; }

        [[nodiscard]] const Listening& getListening() const { return listening_; }

        // juce::Component

        void resized() override;

        void mouseDown(const juce::MouseEvent& e) override;

        void mouseMove(const juce::MouseEvent& e) override;

        void mouseDrag(const juce::MouseEvent& e) override;

        void mouseUp(const juce::MouseEvent& e) override;

        void mouseExit(const juce::MouseEvent& e) override;

        void mouseDoubleClick(const juce::MouseEvent& e) override;

        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

        bool keyPressed(const juce::KeyPress& key) override;

        bool keyStateChanged(bool is_key_down) override;

        void focusOfChildComponentChanged(FocusChangeType cause) override;

    private:
        static constexpr int kCheckMs = 16;
        /** the moving sound gets about 30 pictures a second; that is every second refresh of most displays */
        static constexpr double kSoundPictureSeconds = .028;
        static constexpr double kFullTagMs = 2000.0;
        /** the event that the button went up may be a little late, and then it still counts as a click */
        static constexpr int kChecksWithoutButton = 6;

        zlgui::UIState& base_;
        juce::RangedAudioParameter& original_;
        std::atomic<float>& gain_scale_;
        EditHistory& history_;
        SoundModel model_;
        SoundView view_;
        BandEdit edit_;
        Listening listening_;
        SoundGestures gestures_;
        TopBar top_bar_;
        std::array<DotFocus, zlp::kBandNum> dots_;
        BandPanel panel_;

        /** what the names of the dots were made from */
        std::array<BandText, zlp::kBandNum> dot_texts_{};
        /** the keys that did something, until they go up; their repeats do nothing */
        std::vector<juce::KeyPress> held_keys_;
        /** a band is heard because this key is down */
        std::optional<juce::KeyPress> hear_key_;
        int checks_without_button_{0};
        /** until then the tag says that all bands are in use */
        double full_until_{0.0};
        /** when the picture was brought up to date, in seconds */
        double last_picture_{0.0};

        /** the sound is the only thing that moves, so fewer pictures do */
        [[nodiscard]] bool isOnlySoundMoving() const;

        void makeDots();

        /** bring everything on the screen up to date with the bands, the pointer and the panel */
        void showState();

        void showDots();

        [[nodiscard]] juce::String getTag(const BandValues& values) const;

        [[nodiscard]] bool isOriginal() const { return original_.getValue() > .5f; }

        /** there is a last used band, and it is still there */
        [[nodiscard]] std::optional<size_t> getSelectedBand() const;

        /** listening must not go on or begin */
        [[nodiscard]] bool isListeningForbidden() const;

        void startChecking();

        // what buttons and keys do

        /** @return false if there is nothing to do, so that the host may have the key */
        bool run(const KeyCommand& command);

        void toggleOriginal();

        /** @return false if all bands are in use */
        bool addBand();

        /** the x nearest to the wanted one where a new dot does not cover another one */
        [[nodiscard]] float findFreePlace(float wanted) const;

        void removeBand(size_t band);

        /** also ends listening; @return false if nothing happened */
        bool undo(bool redo);

        // SoundGestures::Scene

        const SoundScale& getScale() const override { return view_.getScale(); }

        int findBandAt(juce::Point<float> point) const override { return view_.findBandAt(point); }

        int findDotAt(juce::Point<float> point) const override { return view_.findDotAt(point); }

        double getGainScale() const override;

        void showPanel(size_t band, juce::Point<float> point) override;

        void hidePanel() override;

        bool isPanelOpen() const override { return panel_.isOpen(); }

        bool isFarFromPanel(const juce::Point<float> point) const override { return panel_.isFar(point); }

        bool isPanelBusy() const override { return panel_.isBusy(); }

        bool hearBand(size_t band) override;

        bool hearSpot(double freq) override;

        void endHearing() override { listening_.end(); }

        void sayFull() override;

        void timerCallback() override { checkInput(); }

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NewMainPanel)
    };
}
