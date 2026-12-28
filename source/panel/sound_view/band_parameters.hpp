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
#include <cstddef>
#include <string>

#include <juce_audio_processors/juce_audio_processors.h>

#include "../../zlp/zlp_definitions.hpp"

/**
 * all parameters of the bands, and the order in which they can be written safely
 */
namespace zlpanel::sound {
    /**
     * the parameters of one band, in the order to write them
     *
     * While side_link is on, the engine sets the type, the frequency and the Q of the side filter whenever those of the
     * band change. So these three come after everything that could set them. A band is switched on when all is ready.
     */
    enum class BandPara : size_t {
        kFilterType, kOrder, kLRMode, kFreq, kQ, kPassScaleON, kPassScaleV, kGain, kTargetGain,
        kThresholdMode, kThresholdReference, kAbsoluteThreshold, kRelativeThreshold, kAutoThresholdOffset,
        kKneeW, kAutoKneeScale, kAttack, kRelease, kDynamicRMSLength, kDynamicRMSMix, kDynamicSmooth,
        kSideLRMode, kSideOrder, kDynamicBypass, kSideLink, kSideFilterType, kSideFreq, kSideQ,
        kDynamicON, kFilterStatus,
        kCount
    };

    inline constexpr size_t kBandParas = static_cast<size_t>(BandPara::kCount);

    /** the IDs without the number of the band, in the order of BandPara */
    inline constexpr std::array<const char*, kBandParas> kBandParaIDs{
        zlp::PFilterType::kID, zlp::POrder::kID, zlp::PLRMode::kID, zlp::PFreq::kID, zlp::PQ::kID,
        zlp::PPassScaleON::kID, zlp::PPassScaleV::kID, zlp::PGain::kID, zlp::PTargetGain::kID,
        zlp::PThresholdMode::kID, zlp::PThresholdReference::kID, zlp::PAbsoluteThreshold::kID,
        zlp::PRelativeThreshold::kID, zlp::PAutoThresholdOffset::kID,
        zlp::PKneeW::kID, zlp::PAutoKneeScale::kID, zlp::PAttack::kID, zlp::PRelease::kID,
        zlp::PDynamicRMSLength::kID, zlp::PDynamicRMSMix::kID, zlp::PDynamicSmooth::kID,
        zlp::PSideLRMode::kID, zlp::PSideOrder::kID, zlp::PDynamicBypass::kID, zlp::PSideLink::kID,
        zlp::PSideFilterType::kID, zlp::PSideFreq::kID, zlp::PSideQ::kID,
        zlp::PDynamicON::kID, zlp::PFilterStatus::kID
    };

    /** the value of every parameter of a band from 0 to 1, exactly as the host has them */
    using BandSnapshot = std::array<float, kBandParas>;

    /**
     * finds the parameters of the bands without looking up their names again
     *
     * use it on the message thread; reading is also safe elsewhere
     */
    class BandParameters {
    public:
        explicit BandParameters(const juce::AudioProcessorValueTreeState& parameters) {
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                for (size_t i = 0; i < kBandParas; ++i) {
                    paras_[band][i] = parameters.getParameter(kBandParaIDs[i] + std::to_string(band));
                    jassert(paras_[band][i] != nullptr);
                }
            }
        }

        [[nodiscard]] juce::RangedAudioParameter& get(const size_t band, const BandPara para) const {
            return *paras_[band][static_cast<size_t>(para)];
        }

        /** the value in its own unit */
        [[nodiscard]] double getValue(const size_t band, const BandPara para) const {
            const auto& p = get(band, para);
            return static_cast<double>(p.convertFrom0to1(p.getValue()));
        }

        [[nodiscard]] BandSnapshot read(const size_t band) const {
            BandSnapshot snapshot;
            for (size_t i = 0; i < kBandParas; ++i) {
                snapshot[i] = paras_[band][i]->getValue();
            }
            return snapshot;
        }

        /**
         * bring a whole band to the given values, in an order that is safe for the engine
         * @param write called with every parameter that has another value, and the new value from 0 to 1
         */
        template <typename Write>
        void write(const size_t band, const BandSnapshot& target, const Write& write) const {
            const auto write_one = [&](const BandPara para) {
                const auto value = target[static_cast<size_t>(para)];
                if (!juce::exactlyEqual(get(band, para).getValue(), value)) {
                    write(para, value);
                }
            };
            // what is going to be off is switched off first, so that nobody hears the other changes
            for (const auto para : {BandPara::kFilterStatus, BandPara::kDynamicON}) {
                if (target[static_cast<size_t>(para)] < .25f) {
                    write_one(para);
                }
            }
            for (size_t i = 0; i < kBandParas; ++i) {
                write_one(static_cast<BandPara>(i));
            }
        }

    private:
        std::array<std::array<juce::RangedAudioParameter*, kBandParas>, zlp::kBandNum> paras_{};
    };
}
