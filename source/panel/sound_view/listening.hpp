// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../state/ui_state.hpp"
#include "../../zlp/controller.hpp"

namespace zlpanel::sound {
    /**
     * hearing only one band or one spot, and the full sound again
     *
     * A band is heard through the engine's solo, a spot through its band pass. Whoever starts listening has to end it;
     * this class only makes sure that never both are on, and that nothing is left on when it is made or destroyed.
     *
     * Other parts of the editor can start a solo through UIState too (the controls for screen readers do), so the solo
     * is passed on to the engine from there. Nothing of this is ever saved.
     */
    class Listening final : private juce::ValueTree::Listener {
    public:
        static constexpr size_t kNoSolo = 2 * zlp::kBandNum;

        Listening(zlp::Controller& controller, zlgui::UIState& base);

        ~Listening() override;

        void hearBand(size_t band);

        void hearSpot(double freq);

        /** back to the full sound */
        void end();

        [[nodiscard]] bool isActive() const { return spot_ > 0.0 || base_.getSoloWholeIdx() < kNoSolo; }

        /** the band that is heard, or kNoBand; also if it is the side-chain of the band */
        [[nodiscard]] int getBand() const;

        /** the spot that is heard in Hz, or 0 */
        [[nodiscard]] double getSpot() const { return spot_; }

    private:
        zlp::Controller& controller_;
        zlgui::UIState& base_;
        double spot_{0.0};

        void clearSpot();

        void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Listening)
    };
}
