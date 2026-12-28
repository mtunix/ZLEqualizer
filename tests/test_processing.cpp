// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "test_engine.hpp"

namespace {
    class ProcessingTest final : public juce::UnitTest {
    public:
        ProcessingTest() : juce::UnitTest("Processing", "ZL") {
        }

        void runTest() override {
            testFlat();
            testStereo();
            testBlockSize();
            testAutomation();
        }

    private:
        void testFlat() {
            for (const auto structure : zltest::kStructures) {
                beginTest("only delays the sound without bands: " + zltest::getName(structure));
                for (const auto sample_rate : {44100.0, 192000.0}) {
                    zltest::Engine engine{structure, sample_rate};
                    engine.prepare();
                    auto random = getRandom();
                    const auto input = zltest::makeNoise(random, 100000, 0.5);
                    const auto output = engine.process(input);
                    const auto latency = static_cast<size_t>(engine.getLatency());
                    double difference = 0.0;
                    // the first FIR frames fade in
                    for (size_t i = 2 * latency; i < input[0].size(); ++i) {
                        difference = std::max(difference, std::abs(output[0][i] - input[0][i - latency]));
                    }
                    expectLessThan(difference, latency == 0 ? 1e-15 : 1e-5);
                }
            }
        }

        void testStereo() {
            for (const auto structure : zltest::kStructures) {
                beginTest("a side band keeps a mono sound: " + zltest::getName(structure));
                zltest::Engine engine{structure};
                engine.setBand(0, {zldsp::filter::kPeak, 1000.0, 12.0, 1.0, 2, zlp::kSide});
                engine.prepare();
                auto random = getRandom();
                auto input = zltest::makeNoise(random, 60000, 0.5);
                input[1] = input[0];
                const auto output = engine.process(input);
                const auto latency = static_cast<size_t>(engine.getLatency());
                double difference = 0.0;
                for (size_t i = 2 * latency; i < input[0].size(); ++i) {
                    difference = std::max(difference, std::abs(output[0][i] - input[0][i - latency]));
                }
                expectLessThan(difference, 1e-5);
            }
        }

        void testBlockSize() {
            for (const auto structure : zltest::kStructures) {
                beginTest("the block size does not change the sound: " + zltest::getName(structure));
                const auto render = [&](const std::function<size_t()>& next_block) {
                    zltest::Engine engine{structure};
                    engine.setBand(0, {zldsp::filter::kHighPass, 40.0, 0.0, 0.707, 4});
                    engine.setBand(1, {zldsp::filter::kPeak, 700.0, -9.0, 4.0});
                    engine.setBand(2, {zldsp::filter::kPeak, 3000.0, 6.0, 1.0, 4, zlp::kMid});
                    engine.setBand(3, {zldsp::filter::kPeak, 6000.0, 0.0, 1.0, 2, zlp::kLeft, true, -9.0});
                    engine.prepare();
                    auto random = getRandom();
                    return engine.process(zltest::makeNoise(random, 48000, 0.3), next_block);
                };
                const auto expected = render([] { return size_t{512}; });
                expectGreaterThan(zltest::getPeak(expected[0]), 0.1);
                for (const size_t block : {size_t{16}, size_t{1024}}) {
                    expectLessThan(zltest::getMaxDifference(expected, render([block] { return block; })), 1e-9);
                }
                size_t count = 0;
                expectLessThan(zltest::getMaxDifference(expected, render([&count] {
                    constexpr std::array<size_t, 5> kBlocks{1, 333, 1000, 64, 17};
                    return kBlocks[count++ % kBlocks.size()];
                })), 1e-9);
            }
        }

        void testAutomation() {
            for (const auto structure : zltest::kStructures) {
                beginTest("stays stable while everything moves: " + zltest::getName(structure));
                zltest::Engine engine{structure};
                auto random = getRandom();
                const auto change = [&] {
                    constexpr std::array types{
                        zldsp::filter::kPeak, zldsp::filter::kLowShelf, zldsp::filter::kLowPass,
                        zldsp::filter::kHighShelf, zldsp::filter::kHighPass
                    };
                    constexpr std::array<size_t, 4> orders{2, 4, 8, 16};
                    const auto band = static_cast<size_t>(random.nextInt(4));
                    engine.setBand(band, {
                                       types[static_cast<size_t>(random.nextInt(static_cast<int>(types.size())))],
                                       20.0 * std::pow(1000.0, random.nextDouble()),
                                       24.0 * random.nextDouble() - 12.0,
                                       0.1 * std::pow(100.0, random.nextDouble()),
                                       orders[static_cast<size_t>(random.nextInt(static_cast<int>(orders.size())))],
                                       static_cast<zlp::FilterStereo>(random.nextInt(5)),
                                       random.nextBool(), 24.0 * random.nextDouble() - 12.0
                                   }, static_cast<zlp::FilterStatus>(random.nextInt(3)));
                };
                change();
                engine.prepare();
                const auto output = engine.process(zltest::makeNoise(random, 240000, 0.1),
                                                   [&] { return static_cast<size_t>(1 + random.nextInt(512)); }, change);
                expect(zltest::isFinite(output));
                // four bands with up to 12 dB, and resonances of the steep filters
                expectLessThan(std::max(zltest::getPeak(output[0]), zltest::getPeak(output[1])), 100.0);
            }
        }
    };

    ProcessingTest processing_test;
}
