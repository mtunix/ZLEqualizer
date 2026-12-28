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
#include <cstring>

namespace {
    using zltest::Layout;
    using zltest::Sound;

    constexpr std::array kStructures{
        zlp::kMinimum, zlp::kSVF, zlp::kParallel, zlp::kMatched, zlp::kMixed, zlp::kZero
    };
    constexpr std::array kLayouts{Layout::kStereo, Layout::kStereoWithSide, Layout::kMono};

    /** in samples: listening takes 20 ms, the bypass 10 ms */
    constexpr int kFade = 960;
    constexpr int kBypassFade = 480;
    constexpr size_t kNoSolo = 2 * zlp::kBandNum;

    /** hearing a band and switching the bypass: no clicks, and nothing of it is left afterwards */
    class ListenFadesTest final : public juce::UnitTest {
    public:
        ListenFadesTest() : juce::UnitTest("Hear a band, and bypass", "engine") {
        }

        void runTest() override {
            testBandFade();
            testBandSine();
            testSideFade();
            testSameAfterwards();
            testBypassFade();
            testBypassAndListening();
            testRender();
        }

    private:
        static juce::String getName(const zlp::FilterStructure structure) {
            return zlp::PFilterStructure::kChoices[structure];
        }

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

        static double getLargestStep(const Sound& s, const int from, const int to) {
            auto largest = 0.0;
            for (int i = from; i < to; ++i) {
                for (int channel = 0; channel < s.getNumChannels(); ++channel) {
                    largest = std::max(largest, std::abs(s.getSample(channel, i) - s.getSample(channel, i - 1)));
                }
            }
            return largest;
        }

        static double getLargestBend(const Sound& s, const int from, const int to) {
            auto largest = 0.0;
            for (int i = from; i < to; ++i) {
                largest = std::max(largest, std::abs(s.getSample(0, i + 1) - 2.0 * s.getSample(0, i)
                                                     + s.getSample(0, i - 1)));
            }
            return largest;
        }

        /** the same value everywhere: no bell lets it through alone, so the output shows the fades themselves */
        static Sound makeConstant() {
            Sound sound(2, 48000);
            for (int channel = 0; channel < 2; ++channel) {
                std::fill_n(sound.getWritePointer(channel), sound.getNumSamples(), 1.0);
            }
            return sound;
        }

        static void setBand(PluginProcessor& p, const size_t band, const int type, const double freq,
                            const double gain) {
            const auto suffix = std::to_string(band);
            zltest::setParameter(p, zlp::PFilterType::kID + suffix, type);
            zltest::setParameter(p, zlp::PFreq::kID + suffix, freq);
            zltest::setParameter(p, zlp::PGain::kID + suffix, gain);
            zltest::setParameter(p, zlp::PQ::kID + suffix, 1.0);
            zltest::setParameter(p, zlp::PFilterStatus::kID + suffix, zlp::kOn);
        }

        void testBandFade() {
            beginTest("Hearing a band fades in and out over 20 ms, without steps");
            const auto input = makeConstant();
            for (const auto structure : kStructures) {
                const auto what = getName(structure);
                const auto p = zltest::makeProcessor(structure, Layout::kStereo);
                setBand(*p, 0, zldsp::filter::kPeak, 2000.0, -6.0);
                setBand(*p, 1, zldsp::filter::kPeak, 5000.0, 6.0);
                auto& c = p->getController();
                const std::vector stops{24000, 30000, 33000, 33300, 33500, 36000, 38000, 40000, 40100, 42000, 44000};
                const auto output = zltest::render(*p, input, stops, [&](const int i) {
                    switch (i) {
                    case 24000: return c.setSoloWholeIdx(0);
                    case 30000: return c.setSoloWholeIdx(kNoSolo);
                    // again while it still fades
                    case 33000: return c.setSoloWholeIdx(0);
                    case 33300: return c.setSoloWholeIdx(kNoSolo);
                    case 33500: return c.setSoloWholeIdx(0);
                    // another band, a spot and back
                    case 36000: return c.setSoloWholeIdx(1);
                    case 38000:
                        c.setSoloWholeIdx(kNoSolo);
                        return c.setListenSpot(2000.0);
                    case 40000:
                        c.clearListenSpot();
                        return c.setSoloWholeIdx(1);
                    case 40100: return c.setSoloWholeIdx(0);
                    // the band is taken away
                    case 42000: return zltest::setParameter(*p, std::string(zlp::PFilterStatus::kID) + "0", zlp::kOff);
                    case 44000: return c.setSoloWholeIdx(kNoSolo);
                    default: return;
                    }
                });
                expectWithinAbsoluteError(output.getSample(0, 23999), 1.0, 1e-4, what);
                expectWithinAbsoluteError(output.getSample(0, 24000 + kFade / 2), .5, .1, what);
                expectWithinAbsoluteError(output.getSample(0, 24000 + kFade + 100), 0.0, .01, what);
                expectWithinAbsoluteError(output.getSample(0, 30000 + kFade / 2), .5, .1, what);
                expectWithinAbsoluteError(output.getSample(0, 30000 + kFade + 1), 1.0, 1e-4, what);
                expectWithinAbsoluteError(output.getSample(0, 37500), 0.0, .01, what);
                expectWithinAbsoluteError(output.getSample(0, 43500), 1.0, 1e-3, what);
                const auto step = getLargestStep(output, 23900, 47000);
                // a straight fade has steps of 1 / 960; from a spot to a band there are two at once
                expect(step < 2.5 / kFade, what + ": " + juce::String(step));
            }
        }

        void testBandSine() {
            beginTest("From band to band there is no click in what is heard");
            const auto input = zltest::makeSine(2, 1.0, 1000.0, .5);
            for (const auto structure : kStructures) {
                const auto what = getName(structure);
                const auto p = zltest::makeProcessor(structure, Layout::kStereo);
                // both let the sine through, at another phase
                setBand(*p, 0, zldsp::filter::kPeak, 800.0, -6.0);
                setBand(*p, 1, zldsp::filter::kPeak, 1250.0, 6.0);
                auto& c = p->getController();
                std::vector<int> stops;
                for (int i = 20003; i < 46000; i += 1301) {
                    stops.push_back(i);
                }
                size_t turn = 0;
                const auto output = zltest::render(*p, input, stops, [&](const int i) {
                    if (std::ranges::find(stops, i) != stops.end()) {
                        const std::array<size_t, 4> order{0, 1, kNoSolo, 1};
                        c.setSoloWholeIdx(order[turn++ % order.size()]);
                    }
                });
                // with both bands the sine may be louder than on its own
                const auto all = zltest::makeProcessor(structure, Layout::kStereo);
                setBand(*all, 0, zldsp::filter::kPeak, 800.0, -6.0);
                setBand(*all, 1, zldsp::filter::kPeak, 1250.0, 6.0);
                const auto usual = zltest::render(*all, input, stops);
                const auto bend = getLargestBend(output, 20000, 47900)
                    / std::max(getLargestBend(input, 20000, 47900), getLargestBend(usual, 20000, 47900));
                expect(bend < 1.4, what + ": " + juce::String(bend));
                expect(output.getMagnitude(20000, 27000) > .4, what);
            }
        }

        void testSideFade() {
            beginTest("Hearing the side filter of a band, too");
            const auto input = makeConstant();
            for (const auto structure : kStructures) {
                const auto what = getName(structure);
                const auto p = zltest::makeProcessor(structure, Layout::kStereo);
                setBand(*p, 0, zldsp::filter::kPeak, 2000.0, 0.0);
                zltest::setParameter(*p, std::string(zlp::PSideLink::kID) + "0", 1.0);
                zltest::setParameter(*p, std::string(zlp::PDynamicON::kID) + "0", 1.0);
                const auto output = zltest::render(*p, input, {20000, 44000}, [&](const int i) {
                    if (i == 20000 || i == 44000) {
                        p->getController().setSoloWholeIdx(i == 20000 ? zlp::kBandNum : kNoSolo);
                    }
                });
                expectWithinAbsoluteError(output.getSample(0, 43000), 0.0, .01, what);
                expectWithinAbsoluteError(output.getSample(0, 46000), 1.0, 1e-3, what);
                const auto step = getLargestStep(output, 19900, 46000);
                expect(step < 1.5 / kFade, what + ": " + juce::String(step));
            }
        }

        void testSameAfterwards() {
            beginTest("Before and after hearing a band, the output is the same to the last bit");
            const auto input = zltest::makeNoise(4, 1.0, 3);
            for (const auto structure : kStructures) {
                for (const auto layout : kLayouts) {
                    const auto what = getName(structure) + ", " + zltest::getName(layout);
                    const auto untouched = zltest::makeProcessor(structure, layout);
                    const auto listened = zltest::makeProcessor(structure, layout);
                    zltest::addBands(*untouched);
                    zltest::addBands(*listened);
                    const std::vector stops{12000, 15000, 18000, 24000, 30000};
                    const auto expected = zltest::render(*untouched, input, stops);
                    const auto actual = zltest::render(*listened, input, stops, [&](const int i) {
                        auto& c = listened->getController();
                        if (i == 12000 || i == 15000) {
                            c.setSoloWholeIdx(i == 12000 ? 1 : 2);
                        } else if (i == 18000) {
                            c.setSoloWholeIdx(kNoSolo);
                        }
                    });
                    expectEquals(findDifference(expected, actual, 0, 12000), -1, what + ", before");
                    expect(findDifference(expected, actual, 12000, 12100) >= 0, what + ", listening");
                    expectEquals(findDifference(expected, actual, 18000 + kFade + 1, 48000), -1, what + ", after");
                    expectEquals(listened->getLatencySamples(), untouched->getLatencySamples(), what);
                }
            }
        }

        void testBypassFade() {
            beginTest("The bypass fades over 10 ms, without steps");
            Sound input(2, 144000);
            for (int channel = 0; channel < 2; ++channel) {
                std::fill_n(input.getWritePointer(channel), input.getNumSamples(), .5);
            }
            for (const auto structure : kStructures) {
                const auto what = getName(structure);
                const auto p = zltest::makeProcessor(structure, Layout::kStereo);
                // 6 dB more for a constant
                setBand(*p, 0, zldsp::filter::kLowShelf, 5000.0, 6.0);
                zltest::setParameter(*p, zlp::PPhaseFlip::kID, 1.0);
                const std::vector stops{48000, 96000, 96200, 120000};
                const auto output = zltest::render(*p, input, stops, [&](const int i) {
                    if (std::ranges::find(stops, i) != stops.end()) {
                        zltest::setParameter(*p, zlp::PBypass::kID, i == 48000 || i == 96200 ? 1.0 : 0.0);
                    }
                });
                expectWithinAbsoluteError(output.getSample(0, 47999), -.9976, 1e-3, what);
                expectWithinAbsoluteError(output.getSample(0, 48000 + kBypassFade + 1), .5, 1e-6, what);
                expectWithinAbsoluteError(output.getSample(0, 95999), .5, 1e-6, what);
                expectWithinAbsoluteError(output.getSample(0, 119999), .5, 1e-6, what);
                expectWithinAbsoluteError(output.getSample(0, 143999), -.9976, 1e-3, what);
                const auto step = getLargestStep(output, 47000, 144000);
                expect(step < 1.5 * 1.5 / kBypassFade, what + ": " + juce::String(step));
            }

            beginTest("Long after the fade, the bypass is what it always was");
            const auto noise = zltest::makeNoise(4, 3.0, 3);
            for (const auto structure : kStructures) {
                const auto always = zltest::makeProcessor(structure, Layout::kStereo);
                const auto later = zltest::makeProcessor(structure, Layout::kStereo);
                zltest::addBands(*always);
                zltest::addBands(*later);
                zltest::setParameter(*always, zlp::PBypass::kID, 1.0);
                const auto expected = zltest::render(*always, noise, {20000});
                const auto actual = zltest::render(*later, noise, {20000}, [&](const int i) {
                    if (i == 20000) {
                        zltest::setParameter(*later, zlp::PBypass::kID, 1.0);
                    }
                });
                expectEquals(findDifference(expected, actual, 100000, 144000), -1, getName(structure));
            }
        }

        void testBypassAndListening() {
            beginTest("The bypass covers what is listened to, and it comes back afterwards");
            const auto input = makeConstant();
            for (const auto structure : kStructures) {
                for (const auto is_spot : {false, true}) {
                    const auto what = getName(structure) + (is_spot ? ", spot" : ", band");
                    const auto p = zltest::makeProcessor(structure, Layout::kStereo);
                    setBand(*p, 0, zldsp::filter::kPeak, 2000.0, -6.0);
                    is_spot ? p->getController().setListenSpot(2000.0) : p->getController().setSoloWholeIdx(0);
                    const auto output = zltest::render(*p, input, {24000, 36000}, [&](const int i) {
                        if (i == 24000 || i == 36000) {
                            zltest::setParameter(*p, zlp::PBypass::kID, i == 24000 ? 1.0 : 0.0);
                        }
                    });
                    expectWithinAbsoluteError(output.getSample(0, 23999), 0.0, .01, what);
                    expectWithinAbsoluteError(output.getSample(0, 24000 + kBypassFade + 1), 1.0, 1e-6, what);
                    expectWithinAbsoluteError(output.getSample(0, 47000), 0.0, .01, what);
                    const auto step = getLargestStep(output, 23900, 47000);
                    expect(step < 1.5 / kBypassFade, what + ": " + juce::String(step));
                }
            }
        }

        void testRender() {
            beginTest("Listening is never in what the host renders");
            const auto input = zltest::makeNoise(4, 1.0, 3);
            for (const auto structure : kStructures) {
                for (const auto is_spot : {false, true}) {
                    const auto what = getName(structure) + (is_spot ? ", spot" : ", band");
                    const auto untouched = zltest::makeProcessor(structure, Layout::kStereo);
                    const auto listened = zltest::makeProcessor(structure, Layout::kStereo);
                    zltest::addBands(*untouched);
                    zltest::addBands(*listened);
                    auto& c = listened->getController();
                    is_spot ? c.setListenSpot(1000.0) : c.setSoloWholeIdx(1);
                    listened->setNonRealtime(true);
                    const auto expected = zltest::render(*untouched, input, {40000});
                    const auto actual = zltest::render(*listened, input, {40000}, [&](const int i) {
                        if (i == 40000) {
                            listened->setNonRealtime(false);
                        }
                    });
                    expectEquals(findDifference(expected, actual, 0, 40000), -1, what);
                    expect(findDifference(expected, actual, 40000, 48000) >= 0, what + ", afterwards");
                }
            }
        }
    };

    ListenFadesTest listen_fades_test;
}
