// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "../source/panel/sound_view/sound_scale.hpp"

#include <array>
#include <utility>

#include <juce_core/juce_core.h>

namespace {
    using zlpanel::sound::SoundScale;

    class SoundScaleTest final : public juce::UnitTest {
    public:
        SoundScaleTest() : juce::UnitTest("Sound scale", "sound_view") {
        }

        void runTest() override {
            const SoundScale design;

            beginTest("Frequencies are where the mock has them");
            for (const auto& [freq, x] : {
                     std::pair{28.0, 0.f}, {50.0, 113.82958f}, {100.0, 249.90776f}, {400.0, 522.06414f},
                     {1000.0, 701.94972f}, {2000.0, 838.02791f}, {10000.0, 1153.99168f}, {19000.0, 1280.f}
                 }) {
                expectWithinAbsoluteError(design.freqToX(freq), x, .001f);
            }
            expectWithinAbsoluteError(design.xToFreq(320.f), 142.90813, .001);
            expectWithinAbsoluteError(design.xToFreq(924.f), 3098.96080, .01);

            beginTest("Levels are where the mock has them");
            expectWithinAbsoluteError(design.getPlotTop(), 56.f, .001f);
            expectWithinAbsoluteError(design.getBaseline(), 762.f, .001f);
            expectWithinAbsoluteError(design.getPixelsPerDb(), 11.f, .0001f);
            expectWithinAbsoluteError(design.levelToY(0.f), 762.f, .001f);
            expectWithinAbsoluteError(design.levelToY(.5f), 410.f, .001f);
            expectWithinAbsoluteError(design.levelToY(1.f), 58.f, .001f);
            expectWithinAbsoluteError(design.dbToY(-84.f, SoundScale::kMockTopDb), 762.f, .001f);
            expectWithinAbsoluteError(design.dbToY(-20.f, SoundScale::kMockTopDb), 58.f, .001f);

            beginTest("A gain is as high as the same difference between two sounds");
            for (const auto& scale : {design, SoundScale(1920.f, 900.f), SoundScale(600.f, 345.f)}) {
                expectWithinAbsoluteError(scale.gainToHeight(6.f), scale.dbToY(-46.f, 0.f) - scale.dbToY(-40.f, 0.f),
                                          .001f);
                expectWithinAbsoluteError(scale.heightToGain(scale.gainToHeight(-7.5f)), -7.5f, .0001f);
            }

            beginTest("There and back at every size");
            for (const auto& scale : {design, SoundScale(1920.f, 900.f), SoundScale(600.f, 345.f)}) {
                for (auto freq = 28.0; freq < 19000.0; freq *= 1.37) {
                    expectWithinAbsoluteError(scale.xToFreq(scale.freqToX(freq)) / freq, 1.0, 1e-5);
                }
                for (auto level = 0.f; level <= 1.f; level += .125f) {
                    expectWithinAbsoluteError(scale.yToLevel(scale.levelToY(level)), level, 1e-5f);
                    const auto db = SoundScale::levelToDb(level, -6.f);
                    expectWithinAbsoluteError(SoundScale::dbToLevel(db, -6.f), level, 1e-5f);
                    expectWithinAbsoluteError(scale.dbToY(db, -6.f), scale.levelToY(level), .001f);
                    expectWithinAbsoluteError(scale.yToDb(scale.dbToY(db, -6.f), -6.f), db, .001f);
                }
                for (size_t i = 0; i < zlpanel::sound::kColumns; ++i) {
                    expectEquals(scale.xToColumn(scale.columnToX(i)), i);
                    expectWithinAbsoluteError(scale.freqToX(SoundScale::columnToFreq(i)), scale.columnToX(i), .01f);
                }
            }

            beginTest("The size of the component scales everything");
            const SoundScale twice(2560.f, 1600.f);
            expectWithinAbsoluteError(twice.freqToX(400.0), 2.f * design.freqToX(400.0), .001f);
            expectWithinAbsoluteError(twice.levelToY(.3f), 2.f * design.levelToY(.3f), .001f);
            expectWithinAbsoluteError(twice.getUnit(), 2.f, .0001f);
            expectWithinAbsoluteError(SoundScale(2560.f, 800.f).getUnit(), 1.f, .0001f);

            beginTest("Points outside of the picture belong to the outer columns");
            expectEquals(design.xToColumn(-50.f), size_t{0});
            expectEquals(design.xToColumn(1280.f), size_t{519});
            expectEquals(design.xToColumn(5000.f), size_t{519});

            beginTest("Values between columns");
            std::array<float, zlpanel::sound::kColumns> values{};
            for (size_t i = 0; i < values.size(); ++i) {
                values[i] = static_cast<float>(i);
            }
            expectWithinAbsoluteError(SoundScale::valueAtFreq(values, SoundScale::columnToFreq(100)), 100.f, .001f);
            expectWithinAbsoluteError(SoundScale::valueAtFreq(values, 400.0), 522.06414f / 1280.f * 520.f - .5f, .001f);
            expectWithinAbsoluteError(SoundScale::valueAtFreq(values, 1.0), 0.f, .001f);
            expectWithinAbsoluteError(SoundScale::valueAtFreq(values, 30000.0), 519.f, .001f);

            beginTest("The tilt is 3.2 dB per octave around 1 kHz");
            expectWithinAbsoluteError(SoundScale::getTiltDb(1000.0), 0.f, 1e-5f);
            expectWithinAbsoluteError(SoundScale::getTiltDb(4000.0), 6.4f, 1e-5f);
            expectWithinAbsoluteError(SoundScale::getTiltDb(500.0), -3.2f, 1e-5f);

            beginTest("Levels and lines stay in range");
            expectEquals(SoundScale::dbToLevel(20.f, 0.f), 1.f);
            expectEquals(SoundScale::dbToLevel(-200.f, 0.f), 0.f);
            expectWithinAbsoluteError(design.clampLineY(-100.f), 56.f, .001f);
            expectWithinAbsoluteError(design.clampLineY(900.f), 766.f, .001f);
            expectWithinAbsoluteError(design.clampHandleY(0.f), 70.f, .001f);
            expectWithinAbsoluteError(design.clampHandleY(900.f), 750.f, .001f);
        }
    };

    SoundScaleTest sound_scale_test;
}
