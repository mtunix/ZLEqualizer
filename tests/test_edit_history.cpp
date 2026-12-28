// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "band_fixture.hpp"

namespace {
    using namespace zlpanel::sound;

    class EditHistoryTest final : public juce::UnitTest {
    public:
        EditHistoryTest() : juce::UnitTest("Edit history", "sound_view") {
        }

        void runTest() override {
            testSteps();
            testExactness();
            testLinkedSide();
            testAutomation();
            testLimits();
            testSessions();
        }

    private:
        void testSteps() {
            beginTest("One step for each drag, value and click");
            zltest::BandFixture f;
            std::vector<std::vector<float>> states{f.readAll()};
            const auto keep = [&] { states.push_back(f.readAll()); };
            f.edit.create({400.0, -9.0, .35});
            keep();
            f.edit.beginDrag();
            for (int i = 0; i < 10; ++i) {
                f.edit.set(0, Field::kFreq, 400.0 + 20.0 * i);
                f.edit.set(0, Field::kGain, -9.0 + i);
            }
            f.edit.endDrag();
            keep();
            f.edit.set(0, Field::kWidth, 1.5);
            keep();
            f.edit.setShape(0, Shape::kLowShelf);
            keep();
            f.edit.setDynamic(0, true);
            keep();
            f.edit.set(0, Field::kThreshold, -30.0);
            keep();
            f.edit.setOn(0, false);
            keep();
            f.edit.setDynamic(0, false);
            keep();
            f.edit.remove(0);
            keep();
            f.edit.beginDrag();
            f.edit.create({2000.0, 1.0});
            f.edit.set(0, Field::kGain, 6.0);
            f.edit.endDrag();
            keep();

            const auto last = states.size() - 1;
            for (int round = 0; round < 2; ++round) {
                for (size_t i = last; i > 0; --i) {
                    expect(f.edit.canUndo());
                    expect(f.edit.undo() == std::optional<size_t>(0));
                    expect(f.readAll() == states[i - 1], "undo to state " + juce::String(i - 1));
                }
                expect(!f.edit.canUndo());
                expect(!f.edit.undo().has_value());
                for (size_t i = 1; i <= last; ++i) {
                    expect(f.edit.canRedo());
                    f.edit.redo();
                    expect(f.readAll() == states[i], "redo to state " + juce::String(i));
                }
                expect(!f.edit.canRedo());
            }

            beginTest("A new step ends redo");
            f.edit.undo();
            f.edit.undo();
            expect(f.edit.canRedo());
            f.edit.set(0, Field::kFreq, 555.0);
            expect(!f.edit.canRedo());

            beginTest("No change, no step");
            const auto before = f.readAll();
            f.edit.undo();
            f.edit.set(0, Field::kFreq, f.edit.read(0).freq);
            f.edit.beginDrag();
            f.edit.endDrag();
            f.edit.beginDrag();
            const auto gain = f.edit.read(0).gain;
            f.edit.set(0, Field::kGain, 12.0);
            f.edit.set(0, Field::kGain, gain);
            f.edit.endDrag();
            expect(f.edit.canRedo());
            f.edit.redo();
            expect(f.readAll() == before);

            beginTest("Nothing can be undone in the middle of a drag");
            f.edit.beginDrag();
            f.edit.set(0, Field::kFreq, 777.0);
            expect(!f.edit.undo().has_value());
            expectWithinAbsoluteError(f.edit.read(0).freq, 777.0, .06);
            f.edit.endDrag();
            f.edit.undo();
            expect(f.readAll() == before);

            beginTest("The host sees one gesture for each parameter that comes back");
            f.edit.set(0, Field::kFreq, 777.0);
            zltest::HostLog host(f.processor);
            f.edit.undo();
            expect(host.isBalanced());
            expectEquals(host.get(BandPara::kFreq).begins, 1);
            expectEquals(host.get(BandPara::kGain).begins, 0);
        }

        void testExactness() {
            beginTest("Any values come back exactly");
            auto random = getRandom();
            for (int round = 0; round < 40; ++round) {
                zltest::BandFixture f;
                const auto band = static_cast<size_t>(random.nextInt(static_cast<int>(zlp::kBandNum)));
                for (size_t i = 0; i < kBandParas; ++i) {
                    f.parameters.get(band, static_cast<BandPara>(i)).setValueNotifyingHost(random.nextFloat());
                }
                f.automate(BandPara::kFilterStatus, zlp::kOn, band);
                const auto before = f.readAll();
                switch (round % 5) {
                case 0: f.edit.remove(band);
                    f.edit.create({});
                    if (f.edit.read(band).exists) {
                        f.edit.undo();
                    }
                    break;
                case 1: f.edit.beginDrag();
                    f.edit.set(band, Field::kFreq, 1234.0);
                    f.edit.set(band, Field::kGain, 1.5);
                    f.edit.set(band, Field::kWidth, 1.5);
                    f.edit.endDrag();
                    break;
                case 2: f.edit.setShape(band, round % 2 ? Shape::kBell : Shape::kHighCut);
                    break;
                case 3: f.edit.setDynamic(band, !f.edit.read(band).dynamic);
                    break;
                default: f.edit.setOn(band, false);
                    break;
                }
                while (f.edit.canUndo()) {
                    f.edit.undo();
                }
                const auto after = f.readAll();
                auto farthest = 0.f;
                for (size_t i = 0; i < before.size(); ++i) {
                    farthest = std::max(farthest, std::abs(after[i] - before[i]));
                }
                // a parameter keeps the value in its own unit, so writing what was read can change the last digit
                expect(farthest < 3e-7f, "round " + juce::String(round) + " is wrong by " + juce::String(farthest, 10));
            }
        }

        void testLinkedSide() {
            beginTest("A linked side filter comes back as it was");
            zltest::BandFixture f;
            f.edit.create({1000.0, 5.0, 1.0});
            f.automate(BandPara::kSideLink, 1.0);
            // sessions can hold a side filter somewhere else although it is linked
            f.automate(BandPara::kSideFreq, 200.0);
            f.automate(BandPara::kSideQ, 3.0);
            f.automate(BandPara::kSideFilterType, 2.0);
            f.history.clear();
            const auto before = f.readAll();
            const auto check = [&](const juce::String& what) {
                const auto after = f.readAll();
                f.edit.undo();
                expect(f.readAll() == before, "undo " + what);
                f.edit.redo();
                expect(f.readAll() == after, "redo " + what);
                f.edit.undo();
            };
            f.edit.set(0, Field::kFreq, 3000.0);
            expectWithinAbsoluteError(f.get(BandPara::kSideFreq), 3000.0, .5);
            check("frequency");
            f.edit.set(0, Field::kWidth, 2.0);
            check("width");
            // the engine leaves the side filter alone for a cut, but not on the way back
            f.edit.setShape(0, Shape::kLowCut);
            check("cut");
            f.edit.setShape(0, Shape::kHighShelf);
            check("shelf");
            f.edit.setDynamic(0, true);
            check("dynamic");
            f.edit.remove(0);
            check("delete");
        }

        void testAutomation() {
            beginTest("The host's automation makes no step");
            zltest::BandFixture f;
            f.automate(BandPara::kFreq, 500.0);
            f.automate(BandPara::kFilterStatus, zlp::kOn);
            expect(!f.edit.canUndo());
            f.edit.set(0, Field::kGain, 6.0);
            f.automate(BandPara::kFreq, 800.0);
            f.automate(BandPara::kFreq, 900.0, 5);
            f.edit.undo();
            expect(!f.edit.canUndo());
            expect(f.edit.canRedo());

            beginTest("Undo leaves alone what the host automates");
            expectWithinAbsoluteError(f.get(BandPara::kGain), 0.0, 1e-3);
            expectWithinAbsoluteError(f.get(BandPara::kFreq), 800.0, .06);
            f.edit.beginDrag();
            f.edit.set(0, Field::kGain, 3.0);
            f.automate(BandPara::kFreq, 850.0);
            f.edit.endDrag();
            f.edit.undo();
            expectWithinAbsoluteError(f.get(BandPara::kGain), 0.0, 1e-3);
            expectWithinAbsoluteError(f.get(BandPara::kFreq), 850.0, .06);

            beginTest("Original is not an edit");
            zltest::BandFixture g;
            g.edit.create({});
            auto* original = g.processor.parameters_.getParameter(zlp::PBypass::kID);
            original->beginChangeGesture();
            original->setValueNotifyingHost(1.f);
            original->endChangeGesture();
            g.edit.set(0, Field::kGain, 3.0);
            g.edit.undo();
            expectEquals(original->getValue(), 1.f);
            g.edit.undo();
            expect(!g.edit.canUndo());
            expectEquals(original->getValue(), 1.f);
        }

        void testLimits() {
            beginTest("Sixty steps");
            zltest::BandFixture f;
            f.edit.create({});
            for (int i = 1; i <= 70; ++i) {
                f.edit.set(0, Field::kFreq, 1000.0 + i);
            }
            int steps = 0;
            while (f.edit.undo()) {
                ++steps;
            }
            expectEquals(steps, static_cast<int>(EditHistory::kMaxSteps));
            expectWithinAbsoluteError(f.edit.read(0).freq, 1010.0, .06);
        }

        void testSessions() {
            beginTest("Loading a session empties the history");
            zltest::BandFixture f;
            f.edit.create({});
            f.edit.set(0, Field::kGain, 3.0);
            f.edit.undo();
            expect(f.edit.canUndo() && f.edit.canRedo());
            juce::MemoryBlock saved;
            f.processor.getStateInformation(saved);
            f.processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
            expect(!f.edit.canUndo());
            expect(!f.edit.canRedo());
            f.edit.set(0, Field::kGain, 5.0);
            expect(f.edit.canUndo());
        }
    };

    EditHistoryTest edit_history_test;
}
