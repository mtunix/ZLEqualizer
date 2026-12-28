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

#include <juce_audio_processors/juce_audio_processors.h>

#include "zlp/controller.hpp"

namespace zltest {
    using Stereo = std::array<std::vector<double>, 2>;

    inline constexpr std::array kStructures{
        zlp::kMinimum, zlp::kSVF, zlp::kParallel, zlp::kMatched, zlp::kMixed, zlp::kZero
    };

    inline juce::String getName(const zlp::FilterStructure structure) {
        switch (structure) {
        case zlp::kMinimum: return "Minimum Phase";
        case zlp::kSVF: return "State Variable";
        case zlp::kParallel: return "Parallel";
        case zlp::kMatched: return "Matched Phase";
        case zlp::kMixed: return "Mixed Phase";
        case zlp::kZero: return "Zero Phase";
        }
        return {};
    }

    struct Band {
        zldsp::filter::FilterType type{zldsp::filter::kPeak};
        double freq{1000.0}, gain{0.0}, q{0.707};
        size_t order{2};
        zlp::FilterStereo stereo{zlp::kStereo};
        // dynamic target gain and absolute threshold
        bool dynamic{false};
        double target_gain{0.0}, threshold{-30.0};
    };

    /** the smallest processor that a zlp::Controller accepts */
    class Host final : public juce::AudioProcessor {
    public:
        const juce::String getName() const override { return "Test"; }
        void prepareToPlay(double, int) override {}
        void releaseResources() override {}
        void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
        using juce::AudioProcessor::processBlock;
        double getTailLengthSeconds() const override { return 0.0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return nullptr; }
        bool hasEditor() const override { return false; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram(int) override {}
        const juce::String getProgramName(int) override { return {}; }
        void changeProgramName(int, const juce::String&) override {}
        void getStateInformation(juce::MemoryBlock&) override {}
        void setStateInformation(const void*, int) override {}
    };

    /** the equalizer without parameters and interface */
    class Engine {
    public:
        static constexpr size_t kMaxBlock = 1024;

        explicit Engine(const zlp::FilterStructure structure, const double sample_rate = 48000.0) :
            sample_rate_(sample_rate) {
            controller_->setFilterStructure(structure);
            controller_->setMakeupGain(0.0);
        }

        void setBand(const size_t i, const Band& band, const zlp::FilterStatus status = zlp::kOn) {
            auto& main = controller_->getEmptyFilters()[i];
            main.setFreq(band.freq);
            main.setGain(band.gain);
            main.setQ(band.q);
            main.setOrder(band.order);
            controller_->setFilterType(i, band.type);
            auto& side = controller_->getSideEmptyFilters()[i];
            side.setFreq(band.freq);
            side.setGain(band.target_gain);
            controller_->getSideEmptyUpdateFlags()[i].signal();
            controller_->setLRMS(i, band.stereo);
            controller_->setDynamicAbsoluteThreshold(i, band.threshold);
            controller_->setDynamicKnee(i, 6.0);
            controller_->setDynamicAttack(i, 20.0);
            controller_->setDynamicRelease(i, 80.0);
            controller_->setDynamicON(i, band.dynamic);
            controller_->setFilterStatus(i, status);
        }

        void prepare() {
            controller_->prepare(sample_rate_, kMaxBlock);
        }

        /**
         * @param next_block the size of the next block, at most kMaxBlock
         * @param before_block called before each block
         */
        Stereo process(Stereo sound, const std::function<size_t()>& next_block,
                       const std::function<void()>& before_block = {}) {
            for (size_t start = 0; start < sound[0].size();) {
                if (before_block) {
                    before_block();
                }
                const auto n = std::min(next_block(), sound[0].size() - start);
                for (size_t chan = 0; chan < 2; ++chan) {
                    std::copy_n(sound[chan].data() + start, n, side_[chan].data());
                }
                controller_->process<false>({sound[0].data() + start, sound[1].data() + start},
                                            {side_[0].data(), side_[1].data()}, n);
                start += n;
            }
            return sound;
        }

        Stereo process(Stereo sound, const size_t block = 512) {
            return process(std::move(sound), [block] { return block; });
        }

        [[nodiscard]] int getLatency() const { return host_.getLatencySamples(); }

    private:
        Host host_{};
        double sample_rate_;
        // the controller is too large for the stack
        std::unique_ptr<zlp::Controller> controller_ = std::make_unique<zlp::Controller>(host_);
        Stereo side_{std::vector<double>(kMaxBlock), std::vector<double>(kMaxBlock)};
    };

    inline Stereo makeNoise(juce::Random& random, const size_t num_samples, const double level) {
        Stereo sound{std::vector<double>(num_samples), std::vector<double>(num_samples)};
        for (auto& channel : sound) {
            for (auto& x : channel) {
                x = level * (2.0 * random.nextDouble() - 1.0);
            }
        }
        return sound;
    }

    inline Stereo makeImpulse(const size_t num_samples, const size_t position) {
        Stereo sound{std::vector<double>(num_samples), std::vector<double>(num_samples)};
        sound[0][position] = 1.0;
        sound[1][position] = 1.0;
        return sound;
    }

    inline double getPeak(const std::vector<double>& x) {
        double peak = 0.0;
        for (const auto v : x) {
            peak = std::max(peak, std::abs(v));
        }
        return peak;
    }

    inline double getMaxDifference(const Stereo& a, const Stereo& b) {
        double difference = 0.0;
        for (size_t chan = 0; chan < 2; ++chan) {
            for (size_t i = 0; i < a[chan].size(); ++i) {
                difference = std::max(difference, std::abs(a[chan][i] - b[chan][i]));
            }
        }
        return difference;
    }

    inline bool isFinite(const Stereo& sound) {
        for (const auto& channel : sound) {
            for (const auto x : channel) {
                if (!std::isfinite(x)) {
                    return false;
                }
            }
        }
        return true;
    }
}
