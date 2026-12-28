// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "band_fixture.hpp"

#include <limits>
#include <set>
#include <tuple>
#include <utility>

#include "panel/helper/band_helper.hpp"

namespace {
    using namespace zlpanel::sound;

    class BandEditTest final : public juce::UnitTest {
    public:
        BandEditTest() : juce::UnitTest("Band edit", "sound_view") {
        }

        void runTest() override {
            testUnits();
            testOrder();
            testCreate();
            testOldValues();
            testOneBand();
            testShapes();
            testDynamic();
            testThreshold();
            testGestures();
            testRuns();
        }

    private:
        void testUnits() {
            beginTest("Octaves and Q");
            for (auto octaves = .1; octaves <= 4.0; octaves += .1) {
                expectWithinAbsoluteError(qToOctaves(octavesToQ(octaves)), octaves, 1e-9);
            }
            // one octave between the points at half the gain in dB
            expectWithinAbsoluteError(octavesToQ(1.0), std::sqrt(2.0), 1e-9);
            expectWithinAbsoluteError(octavesToQ(2.0), 2.0 / 3.0, 1e-9);

            beginTest("Slider positions");
            for (const auto field : {Field::kGain, Field::kFreq, Field::kWidth,
                                     Field::kThreshold, Field::kAttack, Field::kRelease}) {
                const auto [low, high] = getFieldRange(field);
                expectWithinAbsoluteError(fieldToPosition(field, low), 0.0, 1e-12);
                expectWithinAbsoluteError(fieldToPosition(field, high), 1.0, 1e-12);
                expectEquals(fieldToPosition(field, high * 10.0 + 1.0), 1.0);
                for (auto position = 0.0; position <= 1.0; position += .125) {
                    expectWithinAbsoluteError(fieldToPosition(field, positionToField(field, position)), position, 1e-9);
                }
            }
            expectWithinAbsoluteError(positionToField(Field::kGain, .5), 0.0, 1e-12);
        }

        void testOrder() {
            beginTest("The list of parameters is complete");
            std::set<std::string> ours, theirs;
            for (const auto* id : kBandParaIDs) {
                ours.insert(id);
            }
            for (const auto* id : zlpanel::band_helper::kBandTransferParamIDs) {
                theirs.insert(id);
            }
            expect(ours == theirs);
            expectEquals(static_cast<int>(ours.size()), static_cast<int>(kBandParas));
        }

        void testCreate() {
            beginTest("A new band");
            zltest::BandFixture f;
            const auto band = f.edit.create({400.0, -9.0, .35});
            expect(band == std::optional<size_t>(0));
            const auto v = f.edit.read(0);
            expect(v.exists && v.on && !v.dynamic);
            expect(v.getShape() == Shape::kBell);
            expectWithinAbsoluteError(v.freq, 400.0, .06);
            expectWithinAbsoluteError(v.gain, -9.0, .006);
            expectWithinAbsoluteError(v.getWidth(), .35, .001);
            expectEquals(v.getSentence(), juce::String("Boxy: 9.0 dB quieter"));
            expect(f.edit.create({}) == std::optional<size_t>(1));
            expectWithinAbsoluteError(f.edit.read(1).getWidth(), .9, .001);

            beginTest("A new band forgets what its slot held before");
            f.edit.remove(0);
            expect(!f.edit.read(0).exists);
            for (size_t i = 0; i < kBandParas; ++i) {
                if (static_cast<BandPara>(i) != BandPara::kFilterStatus) {
                    f.parameters.get(0, static_cast<BandPara>(i)).setValueNotifyingHost(.9f);
                }
            }
            expect(f.edit.create({}) == std::optional<size_t>(0));
            const BandParameters& p = f.parameters;
            for (size_t i = 0; i < kBandParas; ++i) {
                const auto para = static_cast<BandPara>(i);
                const auto& a = p.get(0, para);
                // band 1 was made in a slot that was never used
                expectWithinAbsoluteError(a.convertFrom0to1(a.getValue()),
                                          static_cast<float>(p.getValue(1, para)), 1e-4f, a.paramID);
            }

            beginTest("The status comes last");
            struct StatusLast final : juce::AudioProcessorValueTreeState::Listener {
                juce::StringArray order;
                void parameterChanged(const juce::String& id, float) override { order.add(id); }
            } listener;
            const auto free = *f.edit.findFreeBand();
            for (const auto* id : kBandParaIDs) {
                f.processor.parameters_.addParameterListener(id + std::to_string(free), &listener);
            }
            f.edit.create({700.0, 3.0, 2.0, Shape::kHighShelf});
            expect(listener.order.size() > 3);
            expectEquals(listener.order[listener.order.size() - 1], "filter_status" + juce::String(free));
            for (const auto* id : kBandParaIDs) {
                f.processor.parameters_.removeParameterListener(id + std::to_string(free), &listener);
            }

            beginTest("There is an end to the bands");
            while (f.edit.create({})) {
            }
            expect(!f.edit.findFreeBand());
            for (size_t i = 0; i < zlp::kBandNum; ++i) {
                expect(f.edit.read(i).exists);
            }
        }

        void testOldValues() {
            beginTest("Reading changes nothing, and nothing is cut");
            zltest::BandFixture f;
            const auto set = [&](const BandPara para, const double value) { f.automate(para, value); };
            set(BandPara::kFilterStatus, zlp::kOn);
            set(BandPara::kFilterType, zldsp::filter::kPeak);
            set(BandPara::kFreq, 10.0);
            set(BandPara::kGain, -4.0);
            set(BandPara::kTargetGain, 30.0);
            set(BandPara::kQ, .025);
            set(BandPara::kOrder, 6);
            set(BandPara::kDynamicON, 1.0);
            set(BandPara::kThresholdMode, 0.0);
            set(BandPara::kThresholdReference, 1.0);
            set(BandPara::kAttack, 1000.0);
            const auto before = f.readAll();
            zltest::HostLog host(f.processor);
            const auto v = f.edit.read(0);
            expectWithinAbsoluteError(v.freq, 10.0, 1e-3);
            expectWithinAbsoluteError(v.gain, 30.0, 1e-3);
            expectWithinAbsoluteError(v.waiting_gain, -4.0, 1e-3);
            expectWithinAbsoluteError(v.getWidth(), 10.64, .05);
            expectEquals(v.format(Field::kThreshold), juce::String::fromUTF8("−10 dB rel"));
            expectEquals(v.format(Field::kGain), juce::String("+30.0 dB"));
            expect(f.readAll() == before);
            expect(host.isEmpty());

            beginTest("An old value stays until it is changed itself, and then it does not jump");
            f.edit.set(0, Field::kFreq, 100.0);
            expectWithinAbsoluteError(f.edit.read(0).gain, 30.0, 1e-3);
            expectWithinAbsoluteError(f.get(BandPara::kGain), -4.0, 1e-3);
            expectWithinAbsoluteError(f.edit.read(0).attack, 1000.0, 1e-2);
            f.edit.change(0, Field::kGain, .5);
            f.edit.finishRun();
            expectWithinAbsoluteError(f.edit.read(0).gain, 30.0, 1e-3);
            f.edit.beginDrag();
            f.edit.set(0, Field::kGain, 27.0);
            expectWithinAbsoluteError(f.edit.read(0).gain, 27.0, 1e-3);
            f.edit.set(0, Field::kGain, 29.0);
            f.edit.endDrag();
            expectWithinAbsoluteError(f.edit.read(0).gain, 29.0, 1e-3);
            f.edit.set(0, Field::kGain, 10.0);
            f.edit.set(0, Field::kGain, 29.0);
            expectWithinAbsoluteError(f.edit.read(0).gain, 24.0, 1e-3);

            beginTest("Types that the panel cannot choose");
            for (const auto& [type, name, sentence] : {
                     std::tuple{zldsp::filter::kNotch, "Notch", "Notch at 100 Hz"},
                     {zldsp::filter::kTiltShelf, "Tilt shelf", "Tilt shelf at 100 Hz: +24.0 dB, when too loud"},
                     {zldsp::filter::kFlatGain, "Flat gain", "Flat gain: +24.0 dB, when too loud"},
                     {zldsp::filter::kAllPass, "All pass", "All pass at 100 Hz"}
                 }) {
                f.automate(BandPara::kFilterType, type);
                const auto values = f.edit.read(0);
                expect(!values.getShape());
                expectEquals(getFilterTypeName(values.type), juce::String(name));
                expectEquals(values.getSentence(), juce::String(sentence));
            }
        }

        void testOneBand() {
            beginTest("On, off and delete");
            zltest::BandFixture f;
            f.edit.create({});
            f.edit.setOn(0, false);
            expectEquals(f.get(BandPara::kFilterStatus), static_cast<double>(zlp::kBypass));
            expect(f.edit.read(0).exists && !f.edit.read(0).on);
            expectEquals(f.edit.read(0).getSentence(), juce::String("Switched off"));
            f.edit.setOn(0, true);
            expectEquals(f.get(BandPara::kFilterStatus), static_cast<double>(zlp::kOn));

            zltest::BandFixture g;
            for (auto* x : {&f, &g}) {
                x->automate(BandPara::kPassScaleON, 1.0);
                x->automate(BandPara::kPassScaleV, 30.0);
            }
            g.edit.create({});
            f.edit.remove(0);
            zlpanel::band_helper::turnOffBand(g.processor, 0);
            expectEquals(f.get(BandPara::kFilterStatus), static_cast<double>(zlp::kOff));
            for (const auto para : {BandPara::kFilterStatus, BandPara::kPassScaleON, BandPara::kPassScaleV}) {
                expectEquals(f.get(para), g.get(para));
            }

            beginTest("Values that mean nothing for a band cannot be changed");
            f.edit.create({1000.0, 0.0, .9, Shape::kLowCut});
            const auto before = f.readAll();
            f.edit.set(0, Field::kGain, 5.0);
            f.edit.set(0, Field::kWidth, 2.0);
            f.edit.set(0, Field::kAttack, 20.0);
            f.edit.set(0, Field::kFreq, std::numeric_limits<double>::quiet_NaN());
            f.edit.setDynamic(0, true);
            expect(f.readAll() == before);
            const auto dash = juce::String::fromUTF8("–");
            expectEquals(f.edit.read(0).format(Field::kGain), dash);
            expectEquals(f.edit.read(0).format(Field::kWidth), dash);
        }

        void testShapes() {
            beginTest("Shapes and filter types");
            zltest::BandFixture f;
            f.edit.create({1000.0, 6.0, .35});
            for (const auto& [shape, type] : {std::pair{Shape::kLowShelf, 1}, {Shape::kHighShelf, 3},
                                              {Shape::kLowCut, 4}, {Shape::kHighCut, 2}, {Shape::kBell, 0}}) {
                f.edit.setShape(0, shape);
                expectEquals(juce::roundToInt(f.get(BandPara::kFilterType)), type);
                expect(f.edit.read(0).getShape() == shape);
                // a narrow bell must not become a cut with a resonance
                expectWithinAbsoluteError(f.edit.read(0).getWidth(),
                                          shape == Shape::kBell ? .35 : qToOctaves(.707), .001);
                expectWithinAbsoluteError(f.get(BandPara::kGain), 6.0, 1e-3);
            }

            beginTest("The width of a bell does not come back in another band");
            {
                const auto width = [&] { return f.edit.read(0).getWidth(); };
                const auto plain = qToOctaves(.707);
                // a session, while the band is a shelf
                f.edit.set(0, Field::kWidth, .35);
                f.edit.setShape(0, Shape::kLowShelf);
                juce::MemoryBlock saved;
                f.processor.getStateInformation(saved);
                f.processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
                f.edit.setShape(0, Shape::kBell);
                expectWithinAbsoluteError(width(), plain, .001, "a session");

                // the band is taken back, and undo brings an older one into its place
                f.edit.set(0, Field::kWidth, 2.0);
                f.edit.setShape(0, Shape::kLowShelf);
                f.edit.remove(0);
                f.edit.create({500.0, 3.0, .5});
                f.edit.setShape(0, Shape::kHighShelf);
                for (int i = 0; i < 3; ++i) {
                    f.edit.undo();
                }
                expect(f.edit.read(0).getShape() == Shape::kLowShelf);
                f.edit.setShape(0, Shape::kBell);
                expectWithinAbsoluteError(width(), 2.0, .001, "its own, not that of the band after it");

                // what else is undone does not matter
                f.edit.setShape(0, Shape::kLowShelf);
                f.edit.set(0, Field::kFreq, 700.0);
                f.edit.undo();
                f.edit.setShape(0, Shape::kBell);
                expectWithinAbsoluteError(width(), 2.0, .001, "undo of something else");

                f.edit.remove(0);
                f.edit.create({1000.0, 6.0, .35});
            }

            beginTest("A band that is not there cannot be changed");
            {
                zltest::BandFixture g;
                const auto before = g.readAll();
                g.edit.set(0, Field::kFreq, 200.0);
                g.edit.change(0, Field::kGain, 1.0);
                g.edit.setOn(0, true);
                g.edit.setShape(0, Shape::kHighCut);
                g.edit.setDynamic(0, true);
                g.edit.setThresholdAuto(0);
                g.edit.remove(0);
                expect(g.readAll() == before);
                expect(!g.edit.canUndo());
            }

            beginTest("A dynamic band is dynamic again after it was a cut");
            f.edit.setDynamic(0, true);
            f.edit.setShape(0, Shape::kHighCut);
            expect(!f.edit.read(0).dynamic);
            f.edit.setShape(0, Shape::kBell);
            expect(f.edit.read(0).dynamic);
            expectWithinAbsoluteError(f.edit.read(0).gain, 6.0, 1e-3);

            beginTest("A bell has at least 12 dB per octave");
            f.edit.setShape(0, Shape::kLowCut);
            f.automate(BandPara::kOrder, 0.0);
            f.edit.setShape(0, Shape::kHighCut);
            expectEquals(f.get(BandPara::kOrder), 0.0);
            f.edit.setShape(0, Shape::kBell);
            expectEquals(f.get(BandPara::kOrder), 1.0);
        }

        void testDynamic() {
            beginTest("Only when too loud, on and off");
            for (const auto gain : {-9.0, 0.0, 3.25, 24.0, -30.0}) {
                zltest::BandFixture f;
                f.edit.create({6800.0, 0.0, .7});
                f.automate(BandPara::kGain, gain);
                f.automate(BandPara::kLRMode, zlp::kMid);
                const auto stored = f.parameters.get(0, BandPara::kGain).getValue();

                f.edit.setDynamic(0, true);
                const auto v = f.edit.read(0);
                expect(v.dynamic);
                expectWithinAbsoluteError(v.gain, gain, 1e-3);
                expectWithinAbsoluteError(v.waiting_gain, 0.0, 1e-3);
                expect(v.threshold_kind == BandValues::Threshold::kAuto);
                expectEquals(v.format(Field::kThreshold), juce::String("Auto"));
                expectEquals(f.get(BandPara::kSideLRMode), static_cast<double>(zlp::kMid));
                expectEquals(f.get(BandPara::kSideLink), 1.0);
                expectEquals(f.get(BandPara::kDynamicBypass), 0.0);
                expectEquals(f.get(BandPara::kDynamicON), 1.0);
                // the side filter listens where the band is
                expectWithinAbsoluteError(f.get(BandPara::kSideFreq), 6800.0, 1.0);
                expectWithinAbsoluteError(f.get(BandPara::kSideQ), f.get(BandPara::kQ), 1e-3);

                // times that suit a harsh sound, instead of the engine's 100 and 500 ms
                expectWithinAbsoluteError(v.attack, 4.0, 1e-3);
                expectWithinAbsoluteError(v.release, 90.0, .05);

                f.edit.set(0, Field::kThreshold, -20.0);
                f.edit.set(0, Field::kAttack, 10.0);
                f.edit.setDynamic(0, false);
                expect(!f.edit.read(0).dynamic);
                expectEquals(f.parameters.get(0, BandPara::kGain).getValue(), stored);
            }

            beginTest("Off and on again brings everything back");
            {
                zltest::BandFixture g;
                g.edit.create({500.0, 5.0});
                g.edit.setDynamic(0, true);
                g.edit.set(0, Field::kThreshold, -23.0);
                g.edit.set(0, Field::kAttack, 12.0);
                g.edit.set(0, Field::kRelease, 240.0);
                g.automate(BandPara::kKneeW, 20.0);
                g.automate(BandPara::kDynamicRMSMix, 20.0);
                g.automate(BandPara::kGain, -2.0);
                g.automate(BandPara::kSideLRMode, zlp::kSide);
                const auto on = g.readAll();
                g.edit.setDynamic(0, false);
                const auto off = g.readAll();
                g.edit.setDynamic(0, true);
                expect(g.readAll() == on);

                // with undo and redo in between
                g.edit.undo();
                expect(g.readAll() == off);
                g.edit.undo();
                expect(g.readAll() == on);
                g.edit.redo();
                expect(g.readAll() == off);
                g.edit.set(0, Field::kGain, 8.0);
                g.edit.undo();
                g.edit.setDynamic(0, true);
                expect(g.readAll() == on);

                // an automatic one stays automatic
                g.edit.setThresholdAuto(0);
                g.edit.setDynamic(0, false);
                g.edit.setDynamic(0, true);
                expect(g.edit.read(0).threshold_kind == BandValues::Threshold::kAuto);
                expectWithinAbsoluteError(g.edit.read(0).attack, 12.0, 1e-3);

                // what somebody changed in between counts
                g.edit.setDynamic(0, false);
                g.automate(BandPara::kRelease, 700.0);
                g.edit.set(0, Field::kGain, 3.0);
                g.edit.setDynamic(0, true);
                expectWithinAbsoluteError(g.edit.read(0).attack, 12.0, 1e-3);
                expectWithinAbsoluteError(g.edit.read(0).release, 700.0, .1);
                expectWithinAbsoluteError(g.edit.read(0).gain, 3.0, 1e-3);

                // another band in its place knows nothing of it
                g.edit.setDynamic(0, false);
                g.edit.remove(0);
                g.edit.create({500.0, 5.0});
                g.edit.setDynamic(0, true);
                expectWithinAbsoluteError(g.edit.read(0).attack, 4.0, 1e-3);
            }

            beginTest("Times that were chosen before stay");
            zltest::BandFixture chosen;
            chosen.edit.create({500.0, 5.0});
            chosen.automate(BandPara::kRelease, 250.0);
            chosen.edit.setDynamic(0, true);
            expectWithinAbsoluteError(chosen.edit.read(0).attack, 100.0, 1e-2);
            expectWithinAbsoluteError(chosen.edit.read(0).release, 250.0, .1);

            beginTest("Off leaves the same as turnOnOffDynamic");
            zltest::BandFixture ours, theirs;
            for (auto* f : {&ours, &theirs}) {
                f->edit.create({500.0, 5.0});
                f->edit.setDynamic(0, true);
                f->automate(BandPara::kKneeW, 20.0);
                f->automate(BandPara::kDynamicRMSMix, 20.0);
                f->automate(BandPara::kAutoThresholdOffset, 3.0);
            }
            juce::AudioProcessorValueTreeState ui_state(theirs.processor.dummy_processor_, nullptr, "ui",
                                                        zlstate::getStateParameterLayout());
            zlgui::UIState base(ui_state);
            ours.edit.setDynamic(0, false);
            theirs.automate(BandPara::kGain, 5.0);
            zlpanel::band_helper::turnOnOffDynamic(theirs.processor, base, 0, false, 30.f);
            for (size_t i = 0; i < kBandParas; ++i) {
                const auto para = static_cast<BandPara>(i);
                expectWithinAbsoluteError(ours.get(para), theirs.get(para), 1e-4, kBandParaIDs[i]);
            }

            beginTest("A session with the dynamics bypassed shows the gain that is heard");
            zltest::BandFixture f;
            f.edit.create({500.0, 5.0});
            f.automate(BandPara::kTargetGain, -8.0);
            f.automate(BandPara::kDynamicON, 1.0);
            f.automate(BandPara::kDynamicBypass, 1.0);
            expect(!f.edit.read(0).dynamic);
            expectWithinAbsoluteError(f.edit.read(0).gain, 5.0, 1e-3);
        }

        void testThreshold() {
            beginTest("Changing an automatic threshold makes it manual");
            zltest::BandFixture f;
            f.edit.create({500.0, -5.0});
            f.edit.setDynamic(0, true);
            f.automate(BandPara::kThresholdReference, 1.0);
            f.edit.set(0, Field::kThreshold, -40.0);
            auto v = f.edit.read(0);
            expect(v.threshold_kind == BandValues::Threshold::kAbsolute);
            expectWithinAbsoluteError(f.get(BandPara::kAbsoluteThreshold), -40.0, 1e-3);
            expectEquals(f.get(BandPara::kThresholdReference), 0.0);
            expectEquals(f.get(BandPara::kThresholdMode), 0.0);
            expectEquals(v.format(Field::kThreshold), juce::String::fromUTF8("−40 dB"));
            f.edit.setThresholdAuto(0);
            expectEquals(f.edit.read(0).format(Field::kThreshold), juce::String("Auto"));

            beginTest("A manual threshold relative to the whole sound stays relative");
            f.automate(BandPara::kThresholdMode, 0.0);
            f.automate(BandPara::kThresholdReference, 1.0);
            f.edit.set(0, Field::kThreshold, -15.0);
            v = f.edit.read(0);
            expect(v.threshold_kind == BandValues::Threshold::kRelative);
            expectWithinAbsoluteError(f.get(BandPara::kRelativeThreshold), -15.0, 1e-3);
            expectWithinAbsoluteError(f.get(BandPara::kAbsoluteThreshold), -40.0, 1e-3);
        }

        void testGestures() {
            beginTest("One beginning and one end for each parameter of a drag");
            zltest::BandFixture f;
            f.edit.create({});
            zltest::HostLog host(f.processor);
            f.edit.beginDrag();
            for (int i = 1; i <= 20; ++i) {
                f.edit.set(0, Field::kFreq, 1000.0 + 50.0 * i);
                f.edit.set(0, Field::kGain, .5 * i);
            }
            expectEquals(host.get(BandPara::kFreq).ends, 0);
            f.edit.endDrag();
            for (const auto para : {BandPara::kFreq, BandPara::kGain}) {
                const auto counts = host.get(para);
                expectEquals(counts.begins, 1);
                expectEquals(counts.values, 20);
                expectEquals(counts.ends, 1);
            }
            expectEquals(host.get(BandPara::kQ).values, 0);

            beginTest("Making a band and dragging it is one drag");
            host.clear();
            f.edit.beginDrag();
            const auto band = *f.edit.create({300.0, 2.0});
            f.edit.set(band, Field::kGain, 3.0);
            f.edit.set(band, Field::kGain, 4.0);
            f.edit.endDrag();
            expect(host.isBalanced());
            expectEquals(host.get(BandPara::kGain, band).begins, 1);
            expectEquals(host.get(BandPara::kFilterStatus, band).begins, 1);

            beginTest("Nothing is sent if nothing changes");
            host.clear();
            f.edit.set(band, Field::kGain, 4.0);
            f.edit.set(band, Field::kFreq, f.edit.read(band).freq);
            f.edit.set(band, Field::kWidth, f.edit.read(band).getWidth());
            f.edit.setOn(band, true);
            f.edit.setShape(band, Shape::kBell);
            f.edit.setDynamic(band, false);
            expect(host.isEmpty());

            beginTest("An editor that goes away during a drag ends its gestures");
            {
                EditHistory history(f.processor.parameters_);
                BandEdit edit(f.processor.parameters_, history);
                edit.beginDrag();
                edit.set(0, Field::kGain, -3.0);
                expect(!host.isBalanced());
            }
            expect(host.isBalanced());
        }

        void testRuns() {
            beginTest("A run of the wheel is one step");
            zltest::BandFixture f;
            f.edit.create({1000.0, 0.0, 1.0});
            f.history.clear();
            zltest::HostLog host(f.processor);
            for (int i = 0; i < 12; ++i) {
                f.edit.change(0, Field::kWidth, 1.0 / 12.0);
            }
            expectWithinAbsoluteError(f.edit.read(0).getWidth(), 2.0, .02);
            // an edit of something else ends it
            f.edit.change(0, Field::kFreq, 1.0 / 24.0);
            expectEquals(host.get(BandPara::kQ).begins, 1);
            expectEquals(host.get(BandPara::kQ).ends, 1);
            expectEquals(host.get(BandPara::kFreq).ends, 0);
            f.edit.finishRun();
            expect(host.isBalanced());
            expectWithinAbsoluteError(f.edit.read(0).freq, 1000.0 * std::exp2(1.0 / 24.0), .06);
            expect(f.edit.undo() == std::optional<size_t>(0));
            expectWithinAbsoluteError(f.edit.read(0).getWidth(), 2.0, .02);
            f.edit.undo();
            expectWithinAbsoluteError(f.edit.read(0).getWidth(), 1.0, .001);
            expect(!f.edit.canUndo());

            beginTest("A run ends at the limits of the panel");
            for (int i = 0; i < 200; ++i) {
                f.edit.change(0, Field::kGain, -.5);
            }
            f.edit.finishRun();
            expectWithinAbsoluteError(f.edit.read(0).gain, -24.0, 1e-3);
        }
    };

    BandEditTest band_edit_test;
}
