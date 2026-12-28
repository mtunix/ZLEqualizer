// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "../source/panel/sound_view/usual_level.hpp"

#include <limits>
#include <memory>

#include <juce_core/juce_core.h>

namespace {
    using namespace zlpanel::sound;

    using Levels = std::array<float, kColumns>;

    constexpr auto kLoud = -20.f;
    constexpr auto kFrame = 1.0 / 60.0;

    Levels makeLevels(const float level) {
        Levels levels{};
        levels.fill(level);
        return levels;
    }

    /** play a steady sound for some seconds */
    void play(UsualLevel& usual, const Levels& levels, const double seconds, const double frame = kFrame) {
        const auto count = static_cast<int>(std::round(seconds / frame));
        for (int i = 0; i < count; ++i) {
            usual.add(levels, kLoud, frame);
            usual.advance(frame);
        }
    }

    class UsualLevelTest final : public juce::UnitTest {
    public:
        UsualLevelTest() : juce::UnitTest("Usual level", "sound_view") {
        }

        void runTest() override {
            testLearning();
            testSilence();
            testHold();
            testMemory();
        }

    private:
        void expectSameLine(const UsualLevel& a, const UsualLevel& b, const float error) {
            auto largest = 0.f;
            for (size_t i = 0; i < kColumns; ++i) {
                largest = std::max(largest, std::abs(a.getLine()[i] - b.getLine()[i]));
            }
            expectLessOrEqual(largest, error);
        }

        void expectFlat(const UsualLevel& usual, const float level, const float error) {
            const auto [low, high] = std::minmax_element(usual.getLine().begin(), usual.getLine().end());
            expectWithinAbsoluteError(*low, level, error);
            expectWithinAbsoluteError(*high, level, error);
        }

        void testLearning() {
            beginTest("A flat line in the middle before any sound");
            UsualLevel usual;
            usual.advance(1.0);
            expect(!usual.hasSound());
            expectFlat(usual, .5f, 0.f);

            beginTest("A steady sound shows its true level within a second and keeps it");
            play(usual, makeLevels(.7f), 1.0);
            expect(usual.hasSound());
            expectFlat(usual, .7f, 1e-4f);
            play(usual, makeLevels(.7f), 60.0);
            expectFlat(usual, .7f, 1e-4f);

            beginTest("The first sound does not make the line jump");
            usual.reset();
            usual.add(makeLevels(.9f), kLoud, kFrame);
            usual.advance(kFrame);
            expectFlat(usual, .5f, .01f);

            beginTest("Loud moments count more: the mean of the 4th powers");
            usual.reset();
            for (int i = 0; i < 6000; ++i) {
                usual.add(makeLevels(i % 4 == 0 ? .8f : .2f), kLoud, .01);
                usual.advance(.01);
            }
            const auto expected = std::pow((std::pow(.8, 4.0) + 3.0 * std::pow(.2, 4.0)) / 4.0, .25);
            expectFlat(usual, static_cast<float>(expected), .002f);

            beginTest("A drop of 20 dB is followed as fast as a time constant of 10 s allows");
            const auto before = .8f, after = .8f - 20.f / SoundScale::kRangeDb;
            usual.reset();
            play(usual, makeLevels(before), 60.0);
            play(usual, makeLevels(after), 20.0);
            const auto forgotten = std::exp(-2.0);
            const auto exact = std::pow(std::pow(before, 4.0) * forgotten + std::pow(after, 4.0) * (1.0 - forgotten),
                                        .25);
            expectFlat(usual, static_cast<float>(exact), .002f);
            // most of the way after 20 s, and all of it after a minute
            expectLessThan((usual.getLine()[0] - after) * SoundScale::kRangeDb, 6.f);
            play(usual, makeLevels(after), 40.0);
            expectLessThan((usual.getLine()[0] - after) * SoundScale::kRangeDb, .5f);

            beginTest("The frame rate makes no difference");
            UsualLevel slow, fast;
            for (int i = 0; i < 40; ++i) {
                const auto levels = makeLevels(i % 3 == 0 ? .75f : .35f);
                play(slow, levels, .5, 1.0 / 30.0);
                play(fast, levels, .5, 1.0 / 60.0);
                expectSameLine(slow, fast, 1e-4f);
            }

            beginTest("A peak is spread over seven columns to each side");
            auto peak = makeLevels(0.f);
            peak[200] = .8f;
            usual.reset();
            play(usual, peak, 2.0);
            expectWithinAbsoluteError(usual.getLine()[200], .1f, 1e-4f);
            expectWithinAbsoluteError(usual.getLine()[196], .05f, 1e-4f);
            expectWithinAbsoluteError(usual.getLine()[207], .0125f, 1e-4f);
            expectEquals(usual.getLine()[208], 0.f);
            expectEquals(usual.getLine()[192], 0.f);

            beginTest("Broken input cannot stay in the average");
            auto broken = makeLevels(.6f);
            broken[10] = std::numeric_limits<float>::quiet_NaN();
            broken[11] = std::numeric_limits<float>::infinity();
            usual.reset();
            play(usual, broken, 1.0);
            usual.add(makeLevels(.6f), std::numeric_limits<float>::quiet_NaN(), kFrame);
            usual.add(makeLevels(.6f), kLoud, -1.0);
            usual.advance(kFrame);
            for (const auto level : usual.getLine()) {
                expect(level >= 0.f && level <= 1.f);
            }
        }

        void testSilence() {
            beginTest("Silence changes nothing");
            UsualLevel usual;
            play(usual, makeLevels(.6f), 5.0);
            const auto line = usual.getLine();
            for (int i = 0; i < 3600; ++i) {
                usual.add(makeLevels(0.f), -90.f, kFrame);
                usual.advance(kFrame);
            }
            expect(usual.getLine() == line);

            beginTest("Silence before the first sound keeps the flat line");
            usual.reset();
            usual.add(makeLevels(0.f), -std::numeric_limits<float>::infinity(), kFrame);
            usual.advance(kFrame);
            expect(!usual.hasSound());
            expectFlat(usual, .5f, 0.f);

            beginTest("Quiet sound just above the gate counts");
            usual.add(makeLevels(.1f), -79.f, kFrame);
            expect(usual.hasSound());
        }

        void testHold() {
            beginTest("The line stands still while it is held, but learning goes on");
            UsualLevel usual, free;
            play(usual, makeLevels(.4f), 5.0);
            play(free, makeLevels(.4f), 5.0);
            const auto line = usual.getLine();
            usual.setHeld(true);
            play(usual, makeLevels(.8f), 5.0);
            play(free, makeLevels(.8f), 5.0);
            expect(usual.isHeld());
            expect(usual.getLine() == line);
            expect(!usual.isEasing());

            beginTest("After release it eases to what was learned in half a second");
            usual.setHeld(false);
            expect(usual.isEasing());
            expect(usual.getLine() == line);
            auto last = usual.getLine()[0];
            const auto goal = free.getLine()[0];
            for (int i = 0; i < 24; ++i) {
                usual.advance(.02);
                const auto now = usual.getLine()[0];
                expect(now > last && now < goal);
                expectLessThan(now - last, .08f * (goal - line[0]));
                last = now;
                if (i == 11) {
                    expectWithinAbsoluteError((now - line[0]) / (goal - line[0]), .4700f, .001f);
                }
            }
            usual.advance(.021);
            expect(!usual.isEasing());
            expectSameLine(usual, free, 1e-6f);

            beginTest("Holding again in the middle stops it there, and it goes on without a jump");
            usual.setHeld(true);
            play(usual, makeLevels(.2f), 10.0);
            usual.setHeld(false);
            usual.advance(.2);
            const auto middle = usual.getLine();
            usual.setHeld(true);
            usual.setHeld(true);
            usual.advance(1.0);
            expect(usual.getLine() == middle);
            usual.setHeld(false);
            usual.setHeld(false);
            expect(usual.getLine() == middle);
            usual.advance(.001);
            expectWithinAbsoluteError(usual.getLine()[0], middle[0], .001f);

            beginTest("Holding before any sound keeps the flat line");
            usual.setHeld(false);
            usual.reset();
            usual.setHeld(true);
            play(usual, makeLevels(.9f), 2.0);
            expectFlat(usual, .5f, 0.f);
            usual.setHeld(false);
            usual.advance(.5);
            expectFlat(usual, .9f, 1e-4f);
        }

        void testMemory() {
            beginTest("A memory shows the same line at once and learns on in the same way");
            Levels slope{};
            for (size_t i = 0; i < kColumns; ++i) {
                slope[i] = .2f + .001f * static_cast<float>(i);
            }
            UsualLevel usual;
            play(usual, slope, 3.0);
            const auto memory = std::make_unique<UsualLevel::Memory>();
            usual.save(*memory);
            UsualLevel reopened;
            reopened.restore(*memory);
            expectSameLine(usual, reopened, 1e-6f);
            play(usual, makeLevels(.9f), 2.0);
            play(reopened, makeLevels(.9f), 2.0);
            expectSameLine(usual, reopened, 1e-5f);

            beginTest("An empty memory and a reset both give the flat line");
            reopened.restore(UsualLevel::Memory{});
            expectFlat(reopened, .5f, 0.f);
            expect(!reopened.hasSound());
            usual.reset();
            expectFlat(usual, .5f, 0.f);
            play(usual, makeLevels(.3f), 1.0);
            expectFlat(usual, .3f, 1e-4f);
        }
    };

    UsualLevelTest usual_level_test;
}
