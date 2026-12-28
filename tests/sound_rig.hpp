// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <memory>
#include <random>
#include <string>
#include <vector>

#include "PluginProcessor.hpp"
#include "panel/helper/juce_parameter_value.hpp"
#include "panel/sound_view/sound_model.hpp"

namespace zltest {
    struct RigBand {
        zldsp::filter::FilterType type{zldsp::filter::kPeak};
        float freq{1000.f};
        float gain{0.f};
        float q{.707f};
        /** place in zlp::POrder::kOrderArray; 1 is 12 dB per octave */
        int order{1};
        zlp::FilterStereo mode{zlp::kStereo};
    };

    /** the bands the mock starts with, without the dynamic part of the last one */
    inline std::vector<RigBand> getStartBands() {
        const auto q = [](const float octaves) {
            const auto ratio = std::exp2(octaves);
            return std::sqrt(ratio) / (ratio - 1.f);
        };
        return {{zldsp::filter::kHighPass, 38.f},
                {zldsp::filter::kPeak, 400.f, -9.f, q(.35f)},
                {zldsp::filter::kPeak, 2600.f, 4.f, q(1.6f)},
                {zldsp::filter::kPeak, 6800.f, -8.f, q(.7f)}};
    }

    /**
     * a processor and the model that watches it, without an editor, a thread or a clock
     *
     * Time passes only in play() and wait(), so a test gives the same result on any computer.
     */
    class SoundRig {
    public:
        static constexpr size_t kBlock = 512;

        using Samples = std::array<std::vector<float>, 2>;

        explicit SoundRig(const double sample_rate = 48000.0) :
            sample_rate_(sample_rate), block_(processor.getTotalNumInputChannels(), static_cast<int>(kBlock)) {
            prepare(sample_rate);
            processor.getController().setEditorON(true);
        }

        /** let play() leave out the model, for tests that only need what comes out */
        void setModelOn(const bool on) {
            model_on_ = on;
            processor.getController().setEditorON(on);
        }

        PluginProcessor processor;
        zlpanel::sound::SoundModel model{processor};

        void prepare(const double sample_rate) {
            sample_rate_ = sample_rate;
            processor.setRateAndBufferSizeDetails(sample_rate, static_cast<int>(kBlock));
            processor.prepareToPlay(sample_rate, static_cast<int>(kBlock));
        }

        void set(const std::string& id, const float value) {
            auto* para = processor.parameters_.getParameter(id);
            jassert(para != nullptr);
            zlpanel::updateValue(para, para->convertTo0to1(value));
        }

        void set(const char* id, const size_t band, const float value) { set(id + std::to_string(band), value); }

        void setBand(const size_t i, const RigBand& band) {
            set(zlp::PFilterType::kID, i, static_cast<float>(band.type));
            set(zlp::POrder::kID, i, static_cast<float>(band.order));
            set(zlp::PFreq::kID, i, band.freq);
            set(zlp::PGain::kID, i, band.gain);
            set(zlp::PQ::kID, i, band.q);
            set(zlp::PLRMode::kID, i, static_cast<float>(band.mode));
            set(zlp::PFilterStatus::kID, i, static_cast<float>(zlp::FilterStatus::kOn));
        }

        void setBands(const std::vector<RigBand>& bands) {
            for (size_t i = 0; i < bands.size(); ++i) {
                setBand(i, bands[i]);
            }
        }

        /** play samples; the model does one round after every block. @return what comes out */
        Samples play(const Samples& samples) {
            Samples output;
            for (size_t start = 0; start + kBlock <= samples[0].size(); start += kBlock) {
                block_.clear();
                for (size_t channel = 0; channel < 2; ++channel) {
                    block_.copyFrom(static_cast<int>(channel), 0, samples[channel].data() + start,
                                    static_cast<int>(kBlock));
                }
                processor.processBlock(block_, midi_);
                for (size_t channel = 0; channel < 2; ++channel) {
                    const auto* data = block_.getReadPointer(static_cast<int>(channel));
                    output[channel].insert(output[channel].end(), data, data + kBlock);
                }
                if (model_on_) {
                    model.update(static_cast<double>(kBlock) / sample_rate_);
                }
            }
            model.pull();
            return output;
        }

        /** time passes while the host does not call the processor */
        void wait(const double seconds) {
            for (auto rest = seconds; rest > 1e-9; rest -= kRound) {
                model.update(std::min(rest, kRound));
            }
            model.pull();
        }

        /** white noise with a peak of gain, the same in every run and different in both channels */
        [[nodiscard]] Samples makeNoise(const double seconds, const float gain) {
            Samples samples;
            for (auto& channel : samples) {
                channel.resize(static_cast<size_t>(seconds * sample_rate_));
                for (auto& x : channel) {
                    x = gain * (static_cast<float>(random_() >> 8) / 8388608.f - 1.f);
                }
            }
            return samples;
        }

        [[nodiscard]] Samples makeSilence(const double seconds) const {
            Samples samples;
            samples.fill(std::vector<float>(static_cast<size_t>(seconds * sample_rate_)));
            return samples;
        }

        /** a level of the newest frame in dB */
        [[nodiscard]] float toDb(const float level) const {
            return zlpanel::sound::SoundScale::levelToDb(level, model.getFrame().top_db);
        }

    private:
        static constexpr double kRound = 1.0 / 60.0;

        double sample_rate_;
        bool model_on_{true};
        juce::AudioBuffer<float> block_;
        juce::MidiBuffer midi_;
        std::mt19937 random_{7};
    };
}
