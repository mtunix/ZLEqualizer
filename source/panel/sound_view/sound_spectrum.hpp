// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "../../dsp/analyzer/fft_analyzer/fft_analyzer_receiver.hpp"
#include "../../dsp/analyzer/fft_analyzer/spectrum_blender.hpp"
#include "../../dsp/analyzer/fft_analyzer/spectrum_smoother.hpp"
#include "../../dsp/vector/vector.hpp"
#include "../../zlp/sample_rate_helper.hpp"

#include "sound_scale.hpp"

namespace zlpanel::sound {
    /**
     * the loudness of the last moment in dB at every column
     *
     * the same steps as in FFTPanel::runFFT at high quality: three FFT sizes, 1/12 octave smoothing, and one spectrum
     * blended from them. The tilt is left to the caller; easing over time replaces the decay.
     */
    class SoundSpectrum {
    public:
        /** the level where there is nothing to see, e.g., above half the sample rate */
        static constexpr float kNothingDb = -240.f;

        SoundSpectrum() = default;

        SoundSpectrum(const SoundSpectrum&) = delete;

        SoundSpectrum& operator=(const SoundSpectrum&) = delete;

        [[nodiscard]] double getSampleRate() const { return sample_rate_; }

        /** how many of the newest samples matter */
        [[nodiscard]] int getHistorySize() const { return history_size_; }

        /** allocates; forgets the old sound */
        void prepare(const double sample_rate) {
            sample_rate_ = sample_rate;
            const auto middle_order = static_cast<int>(zlp::getScaledOrder(sample_rate, 12));
            for (size_t i = 0; i < kNumSizes; ++i) {
                processors_[i].prepare(middle_order + 2 - 2 * static_cast<int>(i));
                smoothers_[i].prepare(processors_[i].getFFTSize());
                smoothers_[i].setSmoothOCT(kSmoothOctaves);
                spectra_[i].resize(processors_[i].getFFTSize() / 2 + 1);
            }
            // noise has the same level in all three
            for (size_t i = 0; i < kNumSizes; ++i) {
                scales_[i] = static_cast<float>(
                    processors_[kMiddle].getWindowSqrSum() / processors_[i].getWindowSqrSum());
            }
            history_size_ = static_cast<int>(processors_[kLow].getFFTSize());
            receiver_.setON(true);
            receiver_.prepare(2, static_cast<size_t>(history_size_));
            freqs_ = zldsp::analyzer::SpectrumBlender::createFrequencyGrid(
                processors_[kLow].getFFTSize(), processors_[kMiddle].getFFTSize(), processors_[kHigh].getFFTSize(),
                sample_rate);
            blended_.resize(freqs_.size());
            prepareColumns();
            levels_.fill(kNothingDb);
        }

        /** add samples of both channels, no more than getHistorySize() */
        void pull(const zldsp::container::FIFORange range, const std::vector<std::vector<float>>& samples) {
            receiver_.pull(range, samples);
        }

        /** analyse the newest samples */
        void update() {
            for (size_t i = 0; i < kNumSizes; ++i) {
                receiver_.forward(processors_[i], zldsp::analyzer::StereoType::kStereo, spectra_[i]);
                zldsp::vector::multiply(spectra_[i].data(), scales_[i], spectra_[i].size());
                smoothers_[i].smooth(spectra_[i]);
            }
            zldsp::analyzer::SpectrumBlender::blend(blended_, freqs_, spectra_[kLow], spectra_[kMiddle],
                                                    spectra_[kHigh], sample_rate_);
            zldsp::vector::sqr_mag_to_db(blended_.data(), blended_.size());
            for (size_t i = 0; i < kColumns; ++i) {
                const auto& column = columns_[i];
                if (column.last == 0) {
                    levels_[i] = kNothingDb;
                } else if (column.portion >= 0.f) {
                    levels_[i] = std::lerp(blended_[column.first], blended_[column.last], column.portion);
                } else {
                    levels_[i] = *std::max_element(blended_.begin() + static_cast<std::ptrdiff_t>(column.first),
                                                   blended_.begin() + static_cast<std::ptrdiff_t>(column.last) + 1);
                }
            }
        }

        /** dB at every column, without the tilt */
        [[nodiscard]] const std::array<float, kColumns>& getLevels() const { return levels_; }

    private:
        static constexpr size_t kNumSizes = 3;
        static constexpr size_t kLow = 0, kMiddle = 1, kHigh = 2;
        static constexpr double kSmoothOctaves = 1.0 / 12.0;

        /** where a column finds its level in the blended spectrum; last is 0 if there is none */
        struct Column {
            size_t first{0}, last{0};
            /** the way from first to last; below 0 to take the loudest from first to last */
            float portion{-1.f};
        };

        double sample_rate_{0.0};
        int history_size_{0};
        std::array<zldsp::analyzer::FFTAnalyzerProcessor, kNumSizes> processors_;
        zldsp::analyzer::FFTAnalyzerReceiver receiver_{processors_[kMiddle]};
        std::array<zldsp::analyzer::SpectrumSmoother, kNumSizes> smoothers_;
        std::array<zldsp::vector::aligned_vector<float>, kNumSizes> spectra_;
        std::array<float, kNumSizes> scales_{};
        std::vector<float> freqs_;
        zldsp::vector::aligned_vector<float> blended_;
        std::array<Column, kColumns> columns_{};
        std::array<float, kColumns> levels_{};

        void prepareColumns() {
            // half a column to each side
            const auto half = std::exp(.5 * std::log(SoundScale::columnToFreq(1) / SoundScale::columnToFreq(0)));
            for (size_t i = 0; i < kColumns; ++i) {
                const auto freq = SoundScale::columnToFreq(i);
                const auto find = [this](const double f) {
                    return static_cast<size_t>(std::distance(
                        freqs_.begin(), std::ranges::lower_bound(freqs_, static_cast<float>(f))));
                };
                auto& column = columns_[i];
                column = {};
                if (freq >= static_cast<double>(freqs_.back())) {
                    continue;
                }
                const auto low = find(freq / half), high = std::min(find(freq * half), freqs_.size());
                if (high >= low + 2) {
                    column.first = low;
                    column.last = high - 1;
                } else {
                    column.last = std::max(find(freq), size_t{1});
                    column.first = column.last - 1;
                    column.portion = std::clamp((static_cast<float>(freq) - freqs_[column.first])
                        / (freqs_[column.last] - freqs_[column.first]), 0.f, 1.f);
                }
            }
        }
    };
}
