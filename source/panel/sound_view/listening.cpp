// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "listening.hpp"

#include "band_share.hpp"

namespace zlpanel::sound {
    Listening::Listening(zlp::Controller& controller, zlgui::UIState& base) :
        controller_(controller), base_(base) {
        // the engine lives longer than the editor: an earlier one may have left something on
        base_.setSoloWholeIdx(kNoSolo);
        controller_.setSoloWholeIdx(kNoSolo);
        controller_.clearListenSpot();
        base_.getSoloWholeIdxTree().addListener(this);
    }

    Listening::~Listening() {
        end();
        base_.getSoloWholeIdxTree().removeListener(this);
    }

    void Listening::hearBand(const size_t band) {
        // the solo has a gain of its own, which the old interface can change
        controller_.resetSoloGain();
        base_.setSoloWholeIdx(band);
    }

    void Listening::hearSpot(const double freq) {
        base_.setSoloWholeIdx(kNoSolo);
        spot_ = freq;
        controller_.setListenSpot(freq);
    }

    void Listening::end() {
        base_.setSoloWholeIdx(kNoSolo);
        clearSpot();
    }

    int Listening::getBand() const {
        const auto solo = base_.getSoloWholeIdx();
        return solo < kNoSolo ? static_cast<int>(solo % zlp::kBandNum) : kNoBand;
    }

    void Listening::clearSpot() {
        if (spot_ > 0.0) {
            spot_ = 0.0;
            controller_.clearListenSpot();
        }
    }

    void Listening::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) {
        const auto solo = base_.getSoloWholeIdx();
        if (solo < kNoSolo) {
            clearSpot();
        }
        controller_.setSoloWholeIdx(solo);
    }
}
