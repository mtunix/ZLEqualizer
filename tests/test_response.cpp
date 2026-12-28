// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include <complex>

#include "test_engine.hpp"

namespace {
    using Complex = std::complex<double>;

    /** magnitude of the analog prototype in dB; s is normalized to the filter frequency */
    double getAnalogDecibels(const zltest::Band& band, const double freq) {
        const Complex s{0.0, freq / band.freq};
        const auto a = std::pow(10.0, band.gain / 40.0);
        const auto root = std::sqrt(a);
        const auto s_q = s / band.q;
        Complex response{1.0};
        if (band.type == zldsp::filter::kPeak) {
            response = (s * s + s_q * a + 1.0) / (s * s + s_q / a + 1.0);
        } else if (band.type == zldsp::filter::kLowShelf) {
            response = a * (s * s + root * s_q + a) / (a * s * s + root * s_q + 1.0);
        } else if (band.type == zldsp::filter::kHighShelf) {
            response = a * (a * s * s + root * s_q + 1.0) / (s * s + root * s_q + a);
        } else if (band.type == zldsp::filter::kLowPass) {
            response = 1.0 / (s * s + s_q + 1.0);
        } else if (band.type == zldsp::filter::kHighPass) {
            response = s * s / (s * s + s_q + 1.0);
        } else {
            jassertfalse;
        }
        return 20.0 * std::log10(std::abs(response));
    }

    double getDecibels(const std::vector<double>& impulse_response, const double freq, const double sample_rate) {
        const auto step = std::polar(1.0, -2.0 * juce::MathConstants<double>::pi * freq / sample_rate);
        Complex sum{}, w{1.0};
        for (const auto x : impulse_response) {
            sum += x * w;
            w *= step;
        }
        return 20.0 * std::log10(std::abs(sum));
    }

    class ResponseTest final : public juce::UnitTest {
    public:
        ResponseTest() : juce::UnitTest("Response", "ZL") {
        }

        void runTest() override {
            using namespace zldsp::filter;
            const std::array<zltest::Band, 9> bands{{
                {kPeak, 1000.0, -9.0, 4.0},
                {kPeak, 5000.0, 6.0, 1.0},
                {kPeak, 10000.0, 12.0, 1.0},
                {kPeak, 16000.0, -12.0, 3.0},
                {kLowShelf, 200.0, 9.0},
                {kHighShelf, 8000.0, 9.0},
                {kHighShelf, 14000.0, 12.0},
                {kLowPass, 12000.0},
                {kHighPass, 200.0}
            }};
            for (const auto structure : zltest::kStructures) {
                // Parallel uses its own bell and shelf shapes
                if (structure == zlp::kParallel) {
                    continue;
                }
                beginTest("matches the analog response: " + zltest::getName(structure));
                const bool has_correction = structure != zlp::kMinimum && structure != zlp::kSVF;
                const auto tolerance = has_correction ? 0.1 : 0.7;
                for (const auto sample_rate : {44100.0, 96000.0}) {
                    for (const auto& band : bands) {
                        checkBand(structure, sample_rate, band, tolerance);
                    }
                }
            }

            beginTest("Parallel reaches the gain at the centre of a bell");
            zltest::Engine engine{zlp::kParallel};
            engine.setBand(0, {kPeak, 1000.0, 9.0, 1.0});
            engine.prepare();
            const auto output = engine.process(zltest::makeImpulse(48000, 0));
            expectWithinAbsoluteError(getDecibels(output[0], 1000.0, 48000.0), 9.0, 0.01);
        }

    private:
        void checkBand(const zlp::FilterStructure structure, const double sample_rate,
                       const zltest::Band& band, const double tolerance) {
            zltest::Engine engine{structure, sample_rate};
            engine.setBand(0, band);
            engine.prepare();
            // place the impulse at the center of a FIR frame
            const auto latency = static_cast<size_t>(engine.getLatency());
            const auto output = engine.process(zltest::makeImpulse(2 * latency + 32768, latency / 2));
            double max_error = 0.0, max_error_freq = 0.0;
            for (double freq = 200.0; freq < 20000.0; freq *= 1.06) {
                const auto wanted = getAnalogDecibels(band, freq);
                if (wanted < -40.0) {
                    continue;
                }
                const auto error = std::abs(getDecibels(output[0], freq, sample_rate) - wanted);
                if (error > max_error) {
                    max_error = error;
                    max_error_freq = freq;
                }
            }
            expectLessThan(max_error, tolerance,
                           "type " + juce::String(static_cast<int>(band.type)) + " at " + juce::String(band.freq)
                           + " Hz is off by " + juce::String(max_error, 3) + " dB at " + juce::String(max_error_freq, 0)
                           + " Hz, sample rate " + juce::String(sample_rate));
        }
    };

    ResponseTest response_test;
}
