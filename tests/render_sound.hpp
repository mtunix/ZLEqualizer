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
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include "PluginProcessor.hpp"

namespace zltest {
    using Sound = juce::AudioBuffer<double>;

    inline constexpr double kRate = 48000.0;

    enum class Layout { kStereo, kStereoWithSide, kMono };

    inline juce::String getName(const Layout layout) {
        return layout == Layout::kMono ? "mono" : layout == Layout::kStereo ? "stereo" : "stereo with side-chain";
    }

    inline void setParameter(PluginProcessor& p, const std::string& id, const double value) {
        auto* para = p.parameters_.getParameter(id);
        para->setValueNotifyingHost(para->convertTo0to1(static_cast<float>(value)));
    }

    /** a processor that is ready to play */
    inline std::unique_ptr<PluginProcessor> makeProcessor(const zlp::FilterStructure structure, const Layout layout) {
        auto p = std::make_unique<PluginProcessor>();
        const auto main = layout == Layout::kMono ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        juce::AudioProcessor::BusesLayout buses;
        buses.inputBuses.add(main);
        buses.inputBuses.add(layout == Layout::kStereoWithSide ? juce::AudioChannelSet::stereo()
                                                               : juce::AudioChannelSet::disabled());
        buses.outputBuses.add(main);
        const auto accepted = p->setBusesLayout(buses);
        juce::ignoreUnused(accepted);
        jassert(accepted);
        setParameter(*p, zlp::PFilterStructure::kID, structure);
        setParameter(*p, zlp::PExtSide::kID, layout == Layout::kStereoWithSide ? 1.0 : 0.0);
        p->setProcessingPrecision(juce::AudioProcessor::doublePrecision);
        p->setRateAndBufferSizeDetails(kRate, 512);
        p->prepareToPlay(kRate, 512);
        return p;
    }

    /** some bands of every kind: static, dynamic, on both, on one side, in the middle, cut */
    inline void addBands(PluginProcessor& p) {
        struct Band {
            int type;
            double freq, gain, q;
            int mode;
            bool dynamic;
        };
        const std::array<Band, 6> bands{{
            {zldsp::filter::kHighPass, 38.0, 0.0, .707, zlp::kStereo, false},
            {zldsp::filter::kPeak, 400.0, -9.0, 4.0, zlp::kStereo, false},
            {zldsp::filter::kPeak, 2600.0, 4.0, .9, zlp::kLeft, false},
            {zldsp::filter::kPeak, 6800.0, -8.0, 2.0, zlp::kStereo, true},
            {zldsp::filter::kHighShelf, 9000.0, 3.0, .707, zlp::kMid, false},
            {zldsp::filter::kPeak, 900.0, 5.0, 1.0, zlp::kSide, false}
        }};
        for (size_t i = 0; i < bands.size(); ++i) {
            const auto suffix = std::to_string(i);
            const auto& band = bands[i];
            setParameter(p, zlp::PFilterType::kID + suffix, band.type);
            setParameter(p, zlp::PFreq::kID + suffix, band.freq);
            setParameter(p, zlp::PQ::kID + suffix, band.q);
            setParameter(p, zlp::PLRMode::kID + suffix, band.mode);
            setParameter(p, (band.dynamic ? zlp::PTargetGain::kID : zlp::PGain::kID) + suffix, band.gain);
            if (band.dynamic) {
                setParameter(p, zlp::PSideLink::kID + suffix, 1.0);
                setParameter(p, zlp::PDynamicON::kID + suffix, 1.0);
            }
            setParameter(p, zlp::PFilterStatus::kID + suffix, zlp::kOn);
        }
    }

    inline Sound makeNoise(const int channels, const double seconds, const juce::int64 seed) {
        Sound sound(channels, juce::roundToInt(seconds * kRate));
        juce::Random random(seed);
        for (int channel = 0; channel < channels; ++channel) {
            for (int i = 0; i < sound.getNumSamples(); ++i) {
                sound.setSample(channel, i, .4 * random.nextDouble() - .2);
            }
        }
        return sound;
    }

    inline Sound makeSine(const int channels, const double seconds, const double freq, const double level) {
        Sound sound(channels, juce::roundToInt(seconds * kRate));
        for (int i = 0; i < sound.getNumSamples(); ++i) {
            const auto x = level * std::sin(juce::MathConstants<double>::twoPi * freq * i / kRate);
            for (int channel = 0; channel < channels; ++channel) {
                sound.setSample(channel, i, x);
            }
        }
        return sound;
    }

    /**
     * play a sound through the plugin in blocks of changing size
     * @param before called before each block with the number of its first sample; a block always begins at the
     * samples in stops
     */
    inline Sound render(PluginProcessor& p, const Sound& input, const std::vector<int>& stops = {},
                        const std::function<void(int)>& before = {}) {
        constexpr std::array kBlocks{512, 64, 1, 333, 1500, 256};
        const auto channels = juce::jmax(p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
        Sound output(p.getTotalNumOutputChannels(), input.getNumSamples());
        juce::MidiBuffer midi;
        size_t block = 0;
        for (int start = 0; start < input.getNumSamples();) {
            auto end = juce::jmin(input.getNumSamples(), start + kBlocks[block++ % kBlocks.size()]);
            for (const auto stop : stops) {
                end = stop > start ? juce::jmin(end, stop) : end;
            }
            if (before) {
                before(start);
            }
            Sound buffer(channels, end - start);
            for (int channel = 0; channel < channels; ++channel) {
                buffer.copyFrom(channel, 0, input, channel % input.getNumChannels(), start, end - start);
            }
            p.processBlock(buffer, midi);
            for (int channel = 0; channel < output.getNumChannels(); ++channel) {
                output.copyFrom(channel, start, buffer, channel, 0, end - start);
            }
            start = end;
        }
        return output;
    }
}
