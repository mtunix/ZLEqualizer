// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "render_sound.hpp"

#include <algorithm>
#include <complex>
#include <cstring>
#include <limits>

namespace {
    using zltest::Layout;
    using zltest::Sound;

    constexpr std::array kStructures{
        zlp::kMinimum, zlp::kSVF, zlp::kParallel, zlp::kMatched, zlp::kMixed, zlp::kZero
    };
    constexpr std::array kLayouts{Layout::kStereo, Layout::kStereoWithSide, Layout::kMono};

    /** the fade takes 20 ms; blocks begin where something is changed */
    constexpr int kFade = 960;

    class ListenSpotTest final : public juce::UnitTest {
    public:
        ListenSpotTest() : juce::UnitTest("Listen to a spot", "engine") {
        }

        void runTest() override {
            testSameAsBefore();
            testBypassAndSolo();
            testSpot();
            testFade();
            testSweep();
            testLatency();
        }

    private:
        static juce::String getName(const zlp::FilterStructure structure) {
            return zlp::PFilterStructure::kChoices[structure];
        }

        /** the first sample in a part of two sounds that is not the same to the last bit, or -1 */
        static int findDifference(const Sound& a, const Sound& b, const int from, const int to) {
            for (int i = from; i < to; ++i) {
                for (int channel = 0; channel < a.getNumChannels(); ++channel) {
                    const auto x = a.getSample(channel, i), y = b.getSample(channel, i);
                    if (std::memcmp(&x, &y, sizeof(double)) != 0) {
                        return i;
                    }
                }
            }
            return -1;
        }

        static double getLevel(const Sound& sound, const int from, const int to, const int channel = 0) {
            return juce::Decibels::gainToDecibels(sound.getRMSLevel(channel, from, to - from), -200.0);
        }

        /** the gain in dB of a spot for a sine */
        static double getSpotGain(PluginProcessor& p, const double sine, const double spot, const double q) {
            const auto input = zltest::makeSine(2, 1.0, sine, .5);
            const auto output = zltest::render(p, input, {}, [&](const int i) {
                if (i == 0) {
                    p.getController().setListenSpot(spot, q);
                }
            });
            return getLevel(output, 24000, 48000) - getLevel(input, 24000, 48000);
        }

        void testSameAsBefore() {
            beginTest("Before and after listening, the output is the same to the last bit");
            const auto input = zltest::makeNoise(4, 1.0, 3);
            for (const auto structure : kStructures) {
                for (const auto layout : kLayouts) {
                    const auto what = getName(structure) + ", " + zltest::getName(layout);
                    // this one never hears of listening, so it goes the way it always went
                    const auto untouched = zltest::makeProcessor(structure, layout);
                    const auto listened = zltest::makeProcessor(structure, layout);
                    zltest::addBands(*untouched);
                    zltest::addBands(*listened);
                    const auto expected = zltest::render(*untouched, input, {12000, 15000, 18000, 24000, 30000});
                    const auto actual = zltest::render(*listened, input, {12000, 15000, 18000, 24000, 30000},
                                                       [&](const int i) {
                        auto& controller = listened->getController();
                        if (i == 12000) {
                            controller.setListenSpot(700.0, 2.2);
                        } else if (i == 15000) {
                            controller.setListenSpot(5000.0, 2.2);
                        } else if (i == 18000 || i == 30000) {
                            controller.clearListenSpot();
                        }
                    });
                    expect(expected.getMagnitude(0, 48000) > .01, what);
                    expectEquals(findDifference(expected, actual, 0, 12000), -1, what + ", before");
                    expect(findDifference(expected, actual, 12000, 12100) >= 0, what + ", listening");
                    expect(findDifference(expected, actual, 18000, 18100) >= 0, what + ", fading out");
                    expectEquals(findDifference(expected, actual, 18000 + kFade + 1, 48000), -1, what + ", after");
                }
            }
        }

        void testBypassAndSolo() {
            const auto input = zltest::makeNoise(2, 1.0, 5);
            beginTest("Nothing is heard while the plugin is bypassed");
            for (const auto structure : {zlp::kMinimum, zlp::kZero}) {
                const auto untouched = zltest::makeProcessor(structure, Layout::kStereo);
                const auto listened = zltest::makeProcessor(structure, Layout::kStereo);
                for (auto* p : {untouched.get(), listened.get()}) {
                    zltest::addBands(*p);
                    zltest::setParameter(*p, zlp::PBypass::kID, 1.0);
                }
                listened->getController().setListenSpot(1000.0);
                expectEquals(findDifference(zltest::render(*untouched, input), zltest::render(*listened, input),
                                            0, 48000), -1);
            }

            beginTest("Bypass during listening fades out, and listening comes back afterwards");
            {
                const auto p = zltest::makeProcessor(zlp::kMinimum, Layout::kStereo);
                p->getController().setListenSpot(1000.0);
                const auto output = zltest::render(*p, input, {20000, 30000}, [&](const int i) {
                    if (i == 20000 || i == 30000) {
                        zltest::setParameter(*p, zlp::PBypass::kID, i == 20000 ? 1.0 : 0.0);
                    }
                });
                expect(findDifference(input, output, 19000, 20000) >= 0);
                expectEquals(findDifference(input, output, 20000 + kFade + 1, 30000), -1);
                expect(findDifference(input, output, 30000 + kFade, 30000 + kFade + 100) >= 0);
            }

            beginTest("Listening to a spot covers a solo, and the solo is there again afterwards");
            for (const auto structure : {zlp::kMinimum, zlp::kMatched}) {
                const auto solo = zltest::makeProcessor(structure, Layout::kStereo);
                const auto both = zltest::makeProcessor(structure, Layout::kStereo);
                const auto spot = zltest::makeProcessor(structure, Layout::kStereo);
                for (auto* p : {solo.get(), both.get(), spot.get()}) {
                    zltest::addBands(*p);
                    if (p != spot.get()) {
                        p->getController().setSoloWholeIdx(1);
                    }
                }
                const auto run = [&](PluginProcessor& p, const bool listen) {
                    return zltest::render(p, input, {10000, 25000}, [&, listen](const int i) {
                        if (listen && i == 10000) {
                            p.getController().setListenSpot(3000.0);
                        } else if (listen && i == 25000) {
                            p.getController().clearListenSpot();
                        }
                    });
                };
                const auto only_solo = run(*solo, false), only_spot = run(*spot, true), out = run(*both, true);
                expectEquals(findDifference(only_solo, out, 0, 10000), -1);
                expectEquals(findDifference(only_spot, out, 10000 + kFade + 1, 25000), -1);
                expectEquals(findDifference(only_solo, out, 25000 + kFade + 1, 48000), -1);
            }
        }

        void testSpot() {
            beginTest("What is heard is around the spot, whatever the bands do");
            for (const auto structure : kStructures) {
                // the analogue band pass with Q 2.2, one and two octaves away
                for (const auto& [ratio, gain] : {std::pair{1.0, 0.0}, {.5, -10.7}, {2.0, -10.7}, {.25, -18.4}}) {
                    const auto p = zltest::makeProcessor(structure, Layout::kStereo);
                    zltest::addBands(*p);
                    expectWithinAbsoluteError(getSpotGain(*p, 900.0 * ratio, 900.0, 2.2), gain, .5,
                                              getName(structure) + ", " + juce::String(ratio));
                }
            }
            for (const auto spot : {60.0, 400.0, 6000.0}) {
                const auto p = zltest::makeProcessor(zlp::kMinimum, Layout::kMono);
                expectWithinAbsoluteError(getSpotGain(*p, spot, spot, 2.2), 0.0, .1);
                const auto q = zltest::makeProcessor(zlp::kMinimum, Layout::kMono);
                expect(getSpotGain(*q, spot * 2.0, spot, 8.0) < -20.0);
            }

            beginTest("Most of a noise that is left is near the spot");
            const auto p = zltest::makeProcessor(zlp::kMinimum, Layout::kStereo);
            p->getController().setListenSpot(1000.0);
            const auto output = zltest::render(*p, zltest::makeNoise(2, 1.0, 9));
            constexpr int kSize = 4096;
            double around = 0.0, all = 0.0;
            for (int start = 8000; start + kSize < output.getNumSamples(); start += kSize) {
                for (int bin = 1; bin < kSize / 2; ++bin) {
                    const auto step = std::polar(1.0, juce::MathConstants<double>::twoPi * bin / kSize);
                    std::complex<double> sum, turn{1.0};
                    for (int i = 0; i < kSize; ++i) {
                        sum += output.getSample(1, start + i) * turn;
                        turn *= step;
                    }
                    const auto freq = bin * zltest::kRate / kSize;
                    all += std::norm(sum);
                    around += freq > 500.0 && freq < 2000.0 ? std::norm(sum) : 0.0;
                }
            }
            expectWithinAbsoluteError(around / all, .85, .04);

            beginTest("Numbers that are none are ignored");
            const auto a = zltest::makeProcessor(zlp::kMinimum, Layout::kStereo);
            a->getController().setListenSpot(std::numeric_limits<double>::quiet_NaN());
            a->getController().setListenSpot(1000.0, std::numeric_limits<double>::infinity());
            const auto noise = zltest::makeNoise(2, .1, 9);
            const auto b = zltest::makeProcessor(zlp::kMinimum, Layout::kStereo);
            expectEquals(findDifference(zltest::render(*b, noise), zltest::render(*a, noise), 0,
                                        noise.getNumSamples()), -1);
        }

        void testFade() {
            beginTest("The sound fades in and out over 20 ms, without steps");
            // a constant is not let through by any spot, so the output shows the fade itself
            Sound input(2, 48000);
            for (int channel = 0; channel < 2; ++channel) {
                std::fill_n(input.getWritePointer(channel), input.getNumSamples(), 1.0);
            }
            for (const auto structure : kStructures) {
                const auto what = getName(structure);
                const auto p = zltest::makeProcessor(structure, Layout::kStereo);
                const auto output = zltest::render(*p, input, {24000, 30000, 36000, 36300, 36500}, [&](const int i) {
                    if (i == 24000 || i == 36000 || i == 36500) {
                        p->getController().setListenSpot(2000.0);
                    } else if (i == 30000 || i == 36300) {
                        p->getController().clearListenSpot();
                    }
                });
                expectWithinAbsoluteError(output.getSample(0, 23999), 1.0, 1e-4, what);
                expectWithinAbsoluteError(output.getSample(0, 24000 + kFade / 2), .5, .1, what);
                expectWithinAbsoluteError(output.getSample(0, 24000 + kFade + 100), 0.0, .01, what);
                expectWithinAbsoluteError(output.getSample(0, 30000 + kFade / 2), .5, .1, what);
                expectWithinAbsoluteError(output.getSample(0, 30000 + kFade + 1), 1.0, 1e-4, what);
                auto largest = 0.0;
                for (int i = 23900; i < 40000; ++i) {
                    largest = std::max(largest, std::abs(output.getSample(1, i) - output.getSample(1, i - 1)));
                }
                // a straight fade has steps of 1 / 960
                expect(largest < 2.0 / kFade, what + ": " + juce::String(largest));
            }
        }

        void testSweep() {
            beginTest("Moving the spot does not click");
            const auto input = zltest::makeSine(2, 1.0, 1000.0, .5);
            const auto bend = [](const Sound& s, const int i) {
                return std::abs(s.getSample(0, i + 1) - 2.0 * s.getSample(0, i) + s.getSample(0, i - 1));
            };
            auto allowed = 0.0;
            for (int i = 1; i < 47999; ++i) {
                allowed = std::max(allowed, bend(input, i));
            }
            const auto p = zltest::makeProcessor(zlp::kMinimum, Layout::kStereo);
            std::vector<int> stops;
            for (int i = 4800; i < 40000; i += 800) {
                stops.push_back(i);
            }
            p->getController().setListenSpot(100.0);
            const auto output = zltest::render(*p, input, stops, [&](const int i) {
                if (std::ranges::find(stops, i) != stops.end()) {
                    // 60 times a second up to 10 kHz and down again, with one large jump
                    const auto portion = std::abs(std::sin(static_cast<double>(i) / 5000.0));
                    p->getController().setListenSpot(i == 20000 ? 8000.0 : 100.0 * std::pow(100.0, portion));
                }
            });
            auto largest = 0.0;
            for (int i = 1; i < 47999; ++i) {
                largest = std::max(largest, bend(output, i));
            }
            expect(largest < allowed * 1.25, juce::String(largest / allowed));
            expect(output.getMagnitude(4800, 35200) > .4);
        }

        void testLatency() {
            beginTest("The spot is as late as the plugin says, and is heard at once");
            for (const auto structure : kStructures) {
                const auto what = getName(structure);
                const auto p = zltest::makeProcessor(structure, Layout::kStereo);
                zltest::setParameter(*p, zlp::PLookahead::kID, 10.0);
                // so that the host is told the latency now, and not by a message
                p->prepareToPlay(zltest::kRate, 512);
                expect(p->getLatencySamples() >= 480, what);
                Sound input(2, 24000);
                input.clear();
                constexpr int kClick = 2000;
                input.setSample(0, kClick, 1.0);
                p->getController().setListenSpot(6000.0);
                const auto output = zltest::render(*p, input);
                int peak = 0;
                for (int i = 0; i < output.getNumSamples(); ++i) {
                    if (std::abs(output.getSample(0, i)) > std::abs(output.getSample(0, peak))) {
                        peak = i;
                    }
                }
                expectWithinAbsoluteError(peak - kClick, p->getLatencySamples(), 6, what);

                const auto q = zltest::makeProcessor(structure, Layout::kStereo);
                const auto sine = zltest::makeSine(2, 1.0, 1000.0, .5);
                const auto heard = zltest::render(*q, sine, {24000}, [&](const int i) {
                    if (i == 24000) {
                        q->getController().setListenSpot(1000.0);
                    }
                });
                expectWithinAbsoluteError(getLevel(heard, 24000 + kFade, 24000 + 2 * kFade), getLevel(sine, 0, 4800),
                                          .5, what);
            }
        }
    };

    ListenSpotTest listen_spot_test;
}
