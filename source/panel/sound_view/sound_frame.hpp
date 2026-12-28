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

#include "../../dsp/filter/filter_types.hpp"

#include "band_share.hpp"
#include "band_words.hpp"
#include "sound_scale.hpp"

namespace zlpanel::sound {
    /** one band in a frame */
    struct FrameBand {
        bool exists{false};
        /** false for a band that is switched off (bypassed), but still there */
        bool on{false};
        /** it works only when too loud; false if its dynamics are bypassed or its filter has no gain */
        bool dynamic{false};
        zldsp::filter::FilterType type{zldsp::filter::kPeak};
        double freq{1000.0};
        /** what the band does at most in dB, with total_gain_scale: the target gain of a dynamic band */
        float gain{0.f};
        /** the gain of a dynamic band while the sound is not too loud; otherwise the same as gain */
        float waiting_gain{0.f};
        /** what the band does right now; for a dynamic band this follows the sound */
        float live_gain{0.f};
        /** the level of the handle: the usual sound with everything the bands do at most */
        float level{.5f};
    };

    /**
     * everything a picture shows, made by SoundModel
     *
     * All heights are levels as in SoundScale, 0 at the baseline and 1 at the top of the range, so a new size needs
     * no new frame. They are not cut: a level can be below 0 or above 1.
     */
    struct SoundFrame {
        /** the usual level of the sound before the EQ */
        std::array<float, kColumns> before{};
        /** the same with the change that is shown */
        std::array<float, kColumns> after{};
        /** the level of this moment after the EQ, never above after; only useful while playing */
        std::array<float, kColumns> now{};
        /** the change that is shown in dB; it eases to its new value */
        std::array<float, kColumns> change{};
        /** which band causes the change */
        BandShare share;
        std::array<FrameBand, kMaxBands> bands{};
        /** the dB of the level 1, with the tilt */
        float top_db{SoundScale::kMockTopDb};
        /** sound has arrived in the last 300 ms */
        bool playing{false};
        /** something else than the sound moves: a band was changed, or the line goes to another place */
        bool easing{false};
        /** the whole plugin is bypassed */
        bool original{false};
        /** false as long as before is only the flat line */
        bool has_sound{false};
    };

    /** the band in the form that the words need */
    [[nodiscard]] inline BandText getBandText(const FrameBand& band) {
        BandText text;
        text.shape = band.type == zldsp::filter::kLowShelf ? Shape::kLowShelf
            : band.type == zldsp::filter::kHighShelf ? Shape::kHighShelf
            : band.type == zldsp::filter::kHighPass ? Shape::kLowCut
            : band.type == zldsp::filter::kLowPass ? Shape::kHighCut : Shape::kBell;
        text.freq = band.freq;
        text.gain = band.gain;
        text.on = band.on;
        text.dynamic = band.dynamic;
        text.waiting_gain = band.dynamic ? band.waiting_gain : 0.0;
        return text;
    }
}
