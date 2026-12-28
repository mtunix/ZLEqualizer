// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

// The new interface as a whole: the real editor, with the mouse and the keys, down to the sound that comes out.

#if defined(ZL_NEW_INTERFACE) && ZL_NEW_INTERFACE

#include "editor_rig.hpp"

namespace {
    using namespace zlpanel::sound;
    using zltest::EditorRig;
    using zltest::HostLog;
    using Point = juce::Point<float>;

    /** something modal, like the host's parameter menu made by JUCE */
    struct Modal final : juce::Component {
        Modal() {
            setVisible(true);
            enterModalState(false);
        }

        ~Modal() override { exitModalState(0); }
    };

    class NewInterfaceTest final : public juce::UnitTest {
    public:
        NewInterfaceTest() : juce::UnitTest("New interface", "new_interface") {
        }

        void runTest() override {
            beginTest("The editor");
            if (!zltest::needsDisplay(*this, "the whole interface")) {
                return;
            }
            testPull();
            testEditing();
            testHover();
            testPanel();
            testListening();
            testListeningEnds();
            testHoldToHearEnds();
            testClosing();
            testTopBar();
            testKeys();
            testDots();
            testDynamic();
            testHost();
            testSize();
        }

    private:
        /** nothing is taken away from the sound, far from any band */
        void expectFullSound(EditorRig& rig, const juce::String& what) {
            expect(!rig.main->getListening().isActive(), what);
            expectWithinAbsoluteError(rig.play(12000.0), 0.f, .3f, what);
            expectWithinAbsoluteError(rig.play(60.0), 0.f, .3f, what);
        }

        void testPull() {
            beginTest("From the mouse to the parameters: pull up, let go, undo, redo");
            EditorRig rig;
            HostLog host(rig.processor);
            expect(rig.settle());
            expect(rig.view().getState().show_help);
            const auto from = rig.at(1000.0, 50.f);
            rig.press(from);
            rig.wait(30);
            rig.drag(from.translated(0.f, -20.f));
            rig.drag(from.translated(0.f, -66.f));
            expect(rig.waitFor([&] { return rig.view().getDots()[0].exists; }));
            expectEquals(rig.view().getState().dragged, 0);
            expect(rig.view().getState().tag == "Nasal: 6.0 dB louder at 1.0 kHz", rig.view().getState().tag);
            expect(rig.view().getState().tag_light);
            expect(!rig.view().getState().show_help);
            expect(rig.button("Undo").isEnabled());
            rig.release(from.translated(0.f, -66.f));

            const auto v = rig.read(0);
            expect(v.exists && v.on && v.getShape() == Shape::kBell);
            expectWithinAbsoluteError(v.freq, 1000.0, 1.0);
            expectWithinAbsoluteError(v.gain, 6.0, .06);
            expectWithinAbsoluteError(v.getWidth(), .9, .01);
            expect(rig.panel().isOpen() && rig.panel().getBand() == 0);
            expect(host.isBalanced());
            expectEquals(host.get(BandPara::kGain).begins, 1);
            expectWithinAbsoluteError(rig.play(1000.0), 6.f, .1f);

            const juce::KeyPress undo('z', juce::ModifierKeys::commandModifier, 0);
            expect(rig.key(undo));
            expectEquals(rig.countBands(), 0);
            expect(!rig.panel().isOpen());
            expect(!rig.processor.getEditHistory().canUndo());
            expectWithinAbsoluteError(rig.play(1000.0), 0.f, .1f);
            expect(rig.key(juce::KeyPress('z', juce::ModifierKeys(juce::ModifierKeys::commandModifier
                                                                   | juce::ModifierKeys::shiftModifier), 0)));
            expectWithinAbsoluteError(rig.read(0).gain, 6.0, .06);
            expect(rig.key(undo));
            expect(rig.key(juce::KeyPress('y', juce::ModifierKeys::commandModifier, 0)));
            expectEquals(rig.countBands(), 1);
        }

        void testEditing() {
            beginTest("Undo in the middle of a drag takes the drag back");
            {
                EditorRig rig;
                rig.addBand({400.0, -9.0, .5});
                expect(rig.settle());
                HostLog host(rig.processor);
                const auto p = rig.dot(0);
                const juce::KeyPress undo('z', juce::ModifierKeys::commandModifier, 0);
                rig.press(p);
                rig.drag(p.translated(0.f, -44.f));
                expectWithinAbsoluteError(rig.read(0).gain, -5.0, .06);
                expect(rig.key(undo));
                expectWithinAbsoluteError(rig.read(0).gain, -9.0, 1e-3);
                rig.drag(p.translated(0.f, -88.f));
                rig.release(p.translated(0.f, -88.f));
                expectWithinAbsoluteError(rig.read(0).gain, -9.0, 1e-3);
                expect(host.isBalanced());

                // a slider in the panel has to be let go first
                rig.wait(1000);
                rig.click(rig.dot(0));
                auto* gain = EditorRig::find<PanelSlider>(*rig.main, [](const PanelSlider& s) {
                    return s.getTitle() == "Gain";
                });
                const auto q = rig.centre(*gain);
                rig.press(q);
                rig.drag(q.translated(20.f, 0.f));
                const auto dragged = rig.read(0).gain;
                expect(std::abs(dragged + 9.0) > .1);
                rig.key(undo);
                expect(juce::exactlyEqual(rig.read(0).gain, dragged));
                rig.release(q.translated(20.f, 0.f));
                expect(host.isBalanced());
                rig.key(undo);
                expectWithinAbsoluteError(rig.read(0).gain, -9.0, 1e-3);
            }

            beginTest("Drag a dot, and an area of colour");
            EditorRig rig;
            rig.addBand({400.0, -9.0, .5});
            expect(rig.settle());
            const auto start = rig.dot(0);
            rig.press(start);
            for (int i = 1; i <= 5; ++i) {
                rig.drag(start.translated(static_cast<float>(i) * 10.f, static_cast<float>(i) * -4.4f));
            }
            rig.release(start.translated(50.f, -22.f));
            expectWithinAbsoluteError(rig.read(0).gain, -7.0, .06);
            expect(rig.settle());
            expectWithinAbsoluteError(rig.dot(0).x, start.x + 50.f, .5f);
            expectWithinAbsoluteError(rig.dot(0).y, start.y - 22.f, 1.5f);

            rig.wait(1000);
            const auto colour = rig.dot(0).translated(2.f, -40.f);
            expectEquals(rig.view().findDotAt(colour), kNoBand);
            expectEquals(rig.view().findBandAt(colour), 0);
            rig.press(colour);
            rig.drag(colour.translated(0.f, 33.f));
            rig.release(colour.translated(0.f, 33.f));
            expectWithinAbsoluteError(rig.read(0).gain, -10.0, .06);

            beginTest("Double-click");
            rig.wait(1000);
            rig.press(rig.at(5000.0, 100.f));
            rig.release(rig.at(5000.0, 100.f));
            expectEquals(rig.countBands(), 1);
            for (int i = 0; i < 2; ++i) {
                // three clicks still make one band
                rig.wait(100);
                rig.press(rig.at(5000.0, 100.f));
                rig.release(rig.at(5000.0, 100.f));
            }
            expectEquals(rig.countBands(), 2);
            expectWithinAbsoluteError(rig.read(1).freq, 5000.0, 5.0);
            expectWithinAbsoluteError(rig.read(1).gain, 0.0, 1e-3);

            beginTest("The right button does nothing to the sound");
            rig.wait(1000);
            const auto before = rig.countBands();
            rig.move(rig.at(5000.0, 100.f));
            rig.mouse(rig.at(5000.0, 100.f), EditorRig::kRight);
            rig.wait(1000);
            rig.mouse(rig.at(5000.0, 160.f), EditorRig::kRight);
            expect(!rig.main->getListening().isActive());
            rig.release(rig.at(5000.0, 160.f));
            expectEquals(rig.countBands(), before);
        }

        void testHover() {
            beginTest("Hover: the band is brought out, with a tag and another pointer");
            EditorRig rig;
            rig.addBand({2600.0, 4.0, 1.6});
            expect(rig.settle());
            const auto& state = rig.view().getState();
            rig.move(rig.dot(0).translated(5.f, 5.f));
            expectEquals(state.lit, 0);
            expectEquals(state.selected, kNoBand);
            expect(state.tag == "Harsh: 4.0 dB louder at 2.6 kHz", state.tag);
            expect(!state.tag_light);
            expect(rig.main->getMouseCursor() == juce::MouseCursor::PointingHandCursor);
            rig.move(rig.at(240.0, 100.f));
            expectEquals(state.lit, kNoBand);
            expect(state.tag == "Mud, 240 Hz", state.tag);
            expect(rig.main->getMouseCursor() == juce::MouseCursor::CrosshairCursor);
            // over the bar
            rig.move({500.f, 20.f});
            expect(state.tag.isEmpty());

            beginTest("The picture shows scaled gains, and so does the tag");
            rig.automate(zlp::PGainScale::kID, 50.f);
            rig.move(rig.dot(0));
            expect(state.tag == "Harsh: 2.0 dB louder at 2.6 kHz", state.tag);
        }

        void testPanel() {
            beginTest("Click: the panel opens at the pointer, and closes on a click elsewhere, far away and on Escape");
            EditorRig rig;
            rig.addBand({400.0, -9.0, .35});
            expect(rig.settle());
            const auto dot = rig.dot(0);
            rig.click(dot);
            expect(rig.panel().isOpen());
            expectWithinAbsoluteError(rig.panel().getBox().getX(), dot.x + 24.f, .6f);
            expectWithinAbsoluteError(rig.panel().getBox().getY(), dot.y - 28.f, .6f);
            expectEquals(rig.view().getState().selected, 0);
            expect(rig.view().getState().covered == rig.panel().getBox());
            expect(rig.view().getState().tag.isEmpty());
            rig.click(rig.at(100.0, 200.f));
            expect(!rig.panel().isOpen());
            rig.click(dot);
            rig.move(dot.translated(-100.f, 0.f));
            expect(rig.panel().isOpen());
            rig.move(dot.translated(-200.f, 0.f));
            expect(!rig.panel().isOpen());
            rig.click(dot);
            expect(rig.key(juce::KeyPress(juce::KeyPress::escapeKey)));
            expect(!rig.panel().isOpen());
            expect(!rig.key(juce::KeyPress(juce::KeyPress::escapeKey)), "now it is the host's");

            beginTest("The wheel over the picture and over the panel");
            rig.click(dot);
            rig.wheel(dot, -.2f);
            const auto width = rig.read(0).getWidth();
            expectGreaterThan(width, .38);
            rig.wheel(rig.centre(rig.button("Delete")), -.2f);
            expectGreaterThan(rig.read(0).getWidth(), width * 1.1);

            beginTest("Buttons in the panel");
            rig.click(rig.centre(rig.button("On")));
            expect(!rig.read(0).on);
            expect(rig.panel().isOpen());
            rig.click(rig.centre(rig.button("Off")));
            expect(rig.read(0).on);
            rig.click(rig.centre(rig.button("Delete")));
            expect(!rig.panel().isOpen() && rig.countBands() == 0);

            beginTest("A left-handed mouse");
            {
                const auto exchange = [](const int flags) {
                    return zlpanel::sound::InputState::exchangeLeftAndRight(juce::ModifierKeys(flags)).getRawFlags();
                };
                constexpr int left = juce::ModifierKeys::leftButtonModifier;
                constexpr int right = juce::ModifierKeys::rightButtonModifier;
                constexpr int middle = juce::ModifierKeys::middleButtonModifier;
                expectEquals(exchange(left), right);
                expectEquals(exchange(right | middle), left | middle);
                expectEquals(exchange(left | right), left | right);
                expectEquals(exchange(0), 0);
            }

            beginTest("Letters in a number are typed");
            rig.addBand({400.0, -9.0, .35});
            expect(rig.settle());
            rig.click(rig.dot(0));
            auto* box = EditorRig::find<NumberBox>(*rig.main, [](const NumberBox& b) {
                return b.getTitle() == "Type frequency";
            });
            rig.click(rig.centre(*box));
            if (zltest::needsKeyboard(*this, box->hasKeyboardFocus(true), "typing letters")) {
                for (const auto letter : {'5', 'o', 's', 'n', 'b', 'd'}) {
                    rig.key(letter);
                }
                expect(!rig.main->getListening().isActive());
                expectEquals(rig.countBands(), 1);
                expect(rig.read(0).on && !rig.read(0).dynamic);
                expectEquals(rig.processor.parameters_.getRawParameterValue(zlp::PBypass::kID)->load(), 0.f);
                expectEquals(box->getText(), juce::String("5osnbd"));
                const auto before = rig.read(0).gain;
                rig.key(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0));
                rig.key(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0));
                expect(juce::exactlyEqual(rig.read(0).gain, before));

                // the button takes the number first, and then takes that back
                box->setText("2k", false);
                rig.click(rig.centre(rig.button("Undo")));
                expectWithinAbsoluteError(rig.read(0).freq, 400.0, .1);
                rig.click(rig.centre(rig.button("Redo")));
                expectWithinAbsoluteError(rig.read(0).freq, 2000.0, .1);
            }
        }

        void testListening() {
            beginTest("Hold still on a band: only its range is heard, and nothing changes");
            EditorRig rig;
            rig.addBand({400.0, -9.0, .5});
            expect(rig.settle());
            const auto before = rig.processor.getParameters().size();
            juce::MemoryBlock saved, saved_while_heard;
            rig.processor.getStateInformation(saved);
            rig.press(rig.dot(0));
            rig.wait(370);
            expect(!rig.main->getListening().isActive());
            rig.wait(20);
            expectEquals(rig.main->getListening().getBand(), 0);
            expectWithinAbsoluteError(rig.play(400.0), 0.f, .5f, "the sound before the EQ");
            expectLessThan(rig.play(5000.0), -20.f);
            expectWithinAbsoluteError(rig.view().getState().listening, 400.0, .5);
            rig.processor.getStateInformation(saved_while_heard);
            expect(saved == saved_while_heard, "listening is never saved");
            expectEquals(rig.processor.getParameters().size(), before);
            rig.release(rig.dot(0));
            expectFullSound(rig, "after holding a band");

            beginTest("Hold still on empty sound: the spot, and sweeping");
            const auto p = rig.at(3000.0, 100.f);
            rig.press(p);
            rig.wait(300);
            expectWithinAbsoluteError(rig.main->getListening().getSpot(), 3000.0, 5.0);
            expectWithinAbsoluteError(rig.play(3000.0), 0.f, .5f);
            expectLessThan(rig.play(100.0), -20.f);
            expect(rig.view().getState().tag == "Hearing harsh, 3.0 kHz", rig.view().getState().tag);
            rig.drag(rig.at(200.0, 105.f));
            expectWithinAbsoluteError(rig.play(200.0), 0.f, .5f);
            expectLessThan(rig.play(5000.0), -20.f);
            rig.release(rig.at(200.0, 105.f));
            expectFullSound(rig, "after a spot");
            expectEquals(rig.countBands(), 1);

            beginTest("Moving a band ends hearing it");
            rig.press(rig.dot(0));
            rig.wait(500);
            expect(rig.main->getListening().isActive());
            rig.drag(rig.dot(0).translated(20.f, 0.f));
            expectFullSound(rig, "while dragging");
            rig.release(rig.dot(0).translated(20.f, 0.f));
        }

        /** every way in which listening ends without letting go of the mouse */
        void testListeningEnds() {
            struct Way {
                juce::String name;
                std::function<void(EditorRig&)> happen;
                /** it only means something to a window with the keyboard */
                bool needs_keyboard{false};
            };
            const std::vector<Way> ways{
                {"the system never says that the button went up", [](EditorRig& r) {
                    r.input.buttons = {};
                    r.wait(150);
                }},
                {"a second button", [](EditorRig& r) {
                    r.mouse(r.pointer, EditorRig::kLeft | EditorRig::kRight);
                    r.wait(10);
                }},
                {"a second button while moving", [](EditorRig& r) {
                    r.mouse(r.pointer.translated(-90.f, 60.f), EditorRig::kLeft | EditorRig::kRight);
                }},
                {"the window loses the keyboard", [](EditorRig& r) {
                    r.editor->getPeer()->handleFocusLoss();
                }, true},
                {"another part of the editor takes the keyboard", [](EditorRig& r) {
                    juce::Component other;
                    other.setWantsKeyboardFocus(true);
                    r.editor->addAndMakeVisible(other);
                    other.grabKeyboardFocus();
                }, true},
                {"the editor is hidden", [](EditorRig& r) { r.editor->setVisible(false); }},
                {"the editor is taken off the screen", [](EditorRig& r) {
                    r.editor->removeFromDesktop();
                    r.wait(10);
                }},
                {"Original from the host", [](EditorRig& r) {
                    r.automate(zlp::PBypass::kID, 1.f);
                    r.wait(10);
                    r.automate(zlp::PBypass::kID, 0.f);
                }},
                {"Original from the host, at the next picture", [](EditorRig& r) {
                    r.automate(zlp::PBypass::kID, 1.f);
                    r.main->repaintCallBack(0.0);
                    r.automate(zlp::PBypass::kID, 0.f);
                }},
                {"Original with a key", [](EditorRig& r) {
                    r.key('o');
                    r.key('o');
                }},
                {"undo", [](EditorRig& r) { r.key(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)); }},
                {"Escape", [](EditorRig& r) { r.key(juce::KeyPress(juce::KeyPress::escapeKey)); }},
                {"a new band with a key", [](EditorRig& r) { r.key('n'); }},
                {"a modal menu", [](EditorRig& r) {
                    const Modal modal;
                    r.wait(10);
                }}
            };
            for (const auto on_band : {true, false}) {
                for (const auto& way : ways) {
                    beginTest(juce::String(on_band ? "Hearing a band" : "Hearing a spot") + " ends: " + way.name);
                    EditorRig rig;
                    rig.addBand({400.0, -9.0, .5});
                    expect(rig.settle());
                    const auto p = on_band ? rig.dot(0) : rig.at(3000.0, 100.f);
                    rig.press(p);
                    rig.wait(500);
                    expect(rig.main->getListening().isActive());
                    if (way.needs_keyboard && !zltest::needsKeyboard(*this, rig.main->hasKeyboardFocus(true),
                                                                     "listening ends: " + way.name)) {
                        continue;
                    }
                    way.happen(rig);
                    expectFullSound(rig, way.name);

                    // it does not begin again, whatever the held mouse does now
                    if (rig.editor->isShowing()) {
                        rig.input.buttons = juce::ModifierKeys(EditorRig::kLeft);
                        rig.wait(1000);
                        rig.drag(p.translated(60.f, 0.f));
                        rig.wait(1000);
                        expect(!rig.main->getListening().isActive());
                        rig.release(p);
                    }
                    expectWithinAbsoluteError(rig.read(0).gain, -9.0, 1e-3);
                }
            }

            beginTest("Hearing a band ends: the band is deleted, by a key, the host or a session");
            for (const auto how : {0, 1, 2, 3}) {
                EditorRig rig;
                juce::MemoryBlock empty;
                rig.processor.getStateInformation(empty);
                rig.addBand({400.0, -9.0, .5});
                expect(rig.settle());
                rig.press(rig.dot(0));
                rig.wait(500);
                expect(rig.main->getListening().isActive());
                if (how == 0) {
                    expect(rig.key(juce::KeyPress(juce::KeyPress::deleteKey)));
                } else if (how == 3) {
                    rig.processor.setStateInformation(empty.getData(), static_cast<int>(empty.getSize()));
                } else {
                    rig.automate(zlp::PFilterStatus::kID + std::to_string(0), 0.f);
                }
                if (how == 1) {
                    rig.main->repaintCallBack(0.0);
                } else if (how != 0) {
                    rig.wait(10);
                }
                expectEquals(rig.countBands(), 0);
                expectFullSound(rig, juce::String(how));
                rig.release(rig.at(400.0, 0.f));
                expect(!rig.panel().isOpen());
            }
        }

        void testHoldToHearEnds() {
            beginTest("Hold to hear in the panel, and S");
            EditorRig rig;
            rig.addBand({400.0, -9.0, .5});
            expect(rig.settle());
            rig.click(rig.dot(0));
            auto& hear = rig.button("Hold to hear");
            const auto p = rig.centre(hear);
            const auto s = EditorRig::letterKey('s');
            rig.press(p);
            expectEquals(rig.main->getListening().getBand(), 0);
            expectLessThan(rig.play(5000.0), -20.f);
            rig.move(p);
            rig.release(p);
            expectFullSound(rig, "after the button");

            expect(rig.keyDown(s));
            expectEquals(rig.main->getListening().getBand(), 0);
            expect(hear.getToggleState(), "the button shows it");
            expect(rig.keyDown(s), "the key repeats");
            rig.wait(1000);
            expect(rig.main->getListening().isActive());
            rig.keyUp(s);
            expectFullSound(rig, "after S");
            expect(!hear.getToggleState());

            beginTest("They end like holding still does");
            const std::vector<std::pair<juce::String, std::function<void()>>> ways{
                {"Original", [&] {
                    rig.automate(zlp::PBypass::kID, 1.f);
                    rig.wait(10);
                    rig.automate(zlp::PBypass::kID, 0.f);
                    // the next picture shows the button as usual again
                    rig.main->repaintCallBack(0.0);
                }},
                {"undo", [&] { rig.key(juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)); }},
                {"a modal menu", [&] {
                    const Modal modal;
                    rig.wait(10);
                }},
                {"a second button", [&] {
                    // it does nothing to a key
                    rig.mouse(rig.pointer.translated(1.f, 0.f), EditorRig::kLeft | EditorRig::kRight);
                    rig.keyUp(s);
                }},
                {"hidden", [&] {
                    rig.editor->setVisible(false);
                    rig.editor->setVisible(true);
                }}
            };
            for (const auto& [name, happen] : ways) {
                for (const auto with_key : {true, false}) {
                    if (!rig.panel().isOpen()) {
                        expect(rig.settle());
                        rig.click(rig.dot(0));
                    }
                    with_key ? static_cast<void>(rig.keyDown(s)) : rig.press(rig.centre(hear));
                    expect(rig.main->getListening().isActive(), name);
                    happen();
                    expectFullSound(rig, name);
                    if (with_key && rig.input.keys.empty()) {
                        rig.release(rig.pointer);
                    } else if (with_key) {
                        expect(rig.keyDown(s), "it repeats");
                        expect(!rig.main->getListening().isActive(), name);
                        rig.keyUp(s);
                    } else {
                        rig.release(rig.centre(hear));
                    }
                }
            }

            beginTest("The key goes up and nobody says so");
            rig.keyDown(s);
            expect(rig.main->getListening().isActive());
            rig.input.keys.clear();
            rig.wait(10);
            expectFullSound(rig, "S");

            beginTest("Nothing is heard alone while Original is on");
            rig.automate(zlp::PBypass::kID, 1.f);
            rig.keyDown(s);
            expect(!rig.main->getListening().isActive());
            rig.keyUp(s);
            rig.press(rig.at(3000.0, 100.f));
            rig.wait(1000);
            expect(!rig.main->getListening().isActive());
            rig.release(rig.at(3000.0, 100.f));
        }

        void testClosing() {
            beginTest("Closing the editor while listening, dragging and typing");
            EditorRig rig;
            rig.addBand({400.0, -9.0, .5});
            HostLog host(rig.processor);
            for (const auto on_band : {true, false}) {
                expect(rig.settle());
                rig.press(on_band ? rig.dot(0) : rig.at(3000.0, 100.f));
                rig.wait(500);
                expect(rig.main->getListening().isActive());
                rig.close();
                expectWithinAbsoluteError(rig.play(12000.0), 0.f, .3f);
                expectWithinAbsoluteError(rig.play(60.0), 0.f, .3f);
                rig.open();
            }
            expect(rig.settle());
            const auto p = rig.dot(0);
            rig.press(p);
            rig.drag(p.translated(0.f, -22.f));
            rig.close();
            expect(host.isBalanced());

            beginTest("Undo is still there when the editor opens again");
            rig.open();
            expect(rig.settle());
            expect(rig.button("Undo").isEnabled());
            rig.click(rig.centre(rig.button("Undo")));
            expectWithinAbsoluteError(rig.read(0).gain, -9.0, 1e-3);
            expect(!rig.button("Undo").isEnabled() && rig.button("Redo").isEnabled());

            beginTest("A session has no undo from before");
            juce::MemoryBlock saved;
            rig.processor.getStateInformation(saved);
            rig.processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
            rig.main->repaintCallBack(0.0);
            expect(!rig.button("Redo").isEnabled());

            beginTest("What an earlier editor or anybody else left on is off in a new one");
            rig.close();
            rig.processor.getController().setSoloWholeIdx(0);
            rig.open();
            expectFullSound(rig, "solo");
            rig.close();
            rig.processor.getController().setListenSpot(1000.0);
            rig.open();
            expectFullSound(rig, "spot");
        }

        void testTopBar() {
            beginTest("Add band, Original, Undo, Redo");
            EditorRig rig;
            expect(rig.settle());
            auto& original = rig.button("Original");
            auto& undo = rig.button("Undo");
            expect(!undo.isEnabled() && !rig.button("Redo").isEnabled() && !original.getToggleState());
            rig.click(rig.centre(rig.button("Add band")));
            expectEquals(rig.countBands(), 1);
            expectWithinAbsoluteError(rig.read(0).freq, 1000.0, .5);
            expect(rig.panel().isOpen());
            rig.move({640.f, 70.f});
            expect(rig.panel().isOpen(), "the pointer is still on its way to it");
            expect(undo.isEnabled());
            rig.click(rig.centre(undo));
            expectEquals(rig.countBands(), 0);

            HostLog host(rig.processor);
            rig.click(rig.centre(original));
            expect(original.getToggleState());
            expectEquals(rig.processor.parameters_.getRawParameterValue(zlp::PBypass::kID)->load(), 1.f);
            expect(host.isBalanced());
            expect(!rig.processor.getEditHistory().canUndo());
            rig.automate(zlp::PBypass::kID, 0.f);
            rig.main->repaintCallBack(0.0);
            expect(!original.getToggleState(), "it follows the host");

            for (size_t i = 0; i < zlp::kBandNum; ++i) {
                rig.addBand({100.0});
            }
            rig.main->repaintCallBack(0.0);
            expect(!rig.button("Add band").isEnabled());
        }

        void testKeys() {
            beginTest("Add band finds a free place, and a click on a dot opens the band that is seen");
            {
                EditorRig many;
                for (size_t i = 0; i < zlp::kBandNum; ++i) {
                    many.click(many.centre(many.button("Add band")));
                    expectEquals(many.countBands(), static_cast<int>(i) + 1);
                    expect(many.panel().isOpen() && many.panel().getBand() == i);
                    many.key(juce::KeyPress(juce::KeyPress::escapeKey));
                }
                expectWithinAbsoluteError(many.read(0).freq, 1000.0, .5);
                expectWithinAbsoluteError(std::abs(std::log2(many.read(1).freq / 1000.0)), .33, .05);
                expect(many.settle());
                for (size_t i = 0; i < zlp::kBandNum; ++i) {
                    for (size_t k = 0; k < i; ++k) {
                        expectGreaterThan(std::abs(many.dot(i).x - many.dot(k).x), 43.f);
                    }
                }
                many.click(many.dot(5));
                expect(many.panel().isOpen() && many.panel().getBand() == 5);
                many.key(juce::KeyPress(juce::KeyPress::escapeKey));

                const auto says_full = [&many] {
                    return many.view().getState().tag == "All 24 bands are in use";
                };
                const auto empty = many.at(300.0, 200.f);
                many.press(empty);
                expect(!says_full());
                many.drag(empty.translated(0.f, -30.f));
                expect(says_full(), many.view().getState().tag);
                many.wait(3000);
                expect(says_full());
                many.release(empty.translated(0.f, -30.f));
                many.wait(3000);
                expect(!says_full());
                many.press(empty);
                many.release(empty);
                many.press(empty);
                many.release(empty);
                expect(says_full());
                many.wait(1000);
                expect(says_full());
                many.wait(2000);
                expect(!says_full());
                expectEquals(many.countBands(), 24);

                EditorRig stacked;
                stacked.addBand({1000.0, 6.0, .5});
                stacked.addBand({1000.0, 6.0, .5});
                stacked.addBand({1020.0, 6.0, .5});
                expect(stacked.settle());
                stacked.click(stacked.dot(0));
                expect(stacked.panel().isOpen());
                expectEquals(static_cast<int>(stacked.panel().getBand()), 2);
            }

            beginTest("While Original is on, it says that nothing is heard");
            {
                EditorRig off;
                off.addBand({400.0, -9.0, .5});
                expect(off.settle());
                off.click(off.dot(0));
                expect(off.button("Hold to hear").isEnabled() && !off.view().getState().original);
                off.key('o');
                expect(!off.button("Hold to hear").isEnabled() && off.view().getState().original);
                expect(!off.view().getHelpBox().isEmpty());
                off.key('o');
                expect(off.button("Hold to hear").isEnabled() && !off.view().getState().original);
            }

            beginTest("Keys, each only once while it is held");
            EditorRig rig;
            expect(rig.settle());
            for (const auto letter : {'b', 'd', '2', 's'}) {
                expect(!rig.key(letter), "there is no band to work on, so the host gets it");
            }
            expect(!rig.key(juce::KeyPress(juce::KeyPress::deleteKey)));
            const auto n = EditorRig::letterKey('n');
            expect(rig.keyDown(n) && rig.keyDown(n) && rig.keyDown(n));
            rig.keyUp(n);
            expectEquals(rig.countBands(), 1);
            expect(rig.panel().isOpen());
            expect(rig.key('b'));
            expect(!rig.read(0).on);
            expect(rig.key('b'));
            expect(rig.read(0).on);
            expect(rig.key('d'));
            expect(rig.read(0).dynamic);
            expect(rig.key('d'));
            expect(!rig.read(0).dynamic);
            for (const auto& [letter, shape] : {std::pair{'2', Shape::kLowShelf}, {'3', Shape::kHighShelf},
                                                {'4', Shape::kLowCut}, {'5', Shape::kHighCut},
                                                {'1', Shape::kBell}}) {
                expect(rig.key(letter));
                expect(rig.read(0).getShape() == shape);
            }
            expect(rig.key(juce::KeyPress(juce::KeyPress::deleteKey)));
            expectEquals(rig.countBands(), 0);
            expect(!rig.panel().isOpen());
            expect(!rig.key(juce::KeyPress(juce::KeyPress::deleteKey)));

            beginTest("A key that does nothing is the host's");
            {
                EditorRig other;
                expect(other.settle());
                const juce::KeyPress undo('z', juce::ModifierKeys::commandModifier, 0);
                const juce::KeyPress redo('y', juce::ModifierKeys::commandModifier, 0);
                expect(!other.key(undo) && !other.key(redo));
                expect(other.key('n'));
                expect(!other.key(redo));
                expect(other.key(undo) && other.key(redo));
                expect(!other.key(redo));
                expect(other.key('4'));
                expect(!other.key('d'), "a cut has no gain");
                other.automate(zlp::PBypass::kID, 1.f);
                expect(!other.key('s'), "nothing is heard alone while Original is on");
                other.automate(zlp::PBypass::kID, 0.f);
                expect(other.key('s'));
                other.key(juce::KeyPress(juce::KeyPress::escapeKey));
                while (other.countBands() < static_cast<int>(zlp::kBandNum) - 1) {
                    other.addBand({100.0});
                }
                expect(other.key('n'));
                expect(!other.key('n'));
                expect(other.panel().isOpen(), "and the panel stays");
            }

            beginTest("Space and other keys are not used");
            for (const auto code : {juce::KeyPress::spaceKey, juce::KeyPress::returnKey, juce::KeyPress::leftKey,
                                    juce::KeyPress::upKey}) {
                expect(!rig.key(juce::KeyPress(code)));
            }
            rig.click(rig.centre(rig.button("Add band")));
            expect(!rig.key(juce::KeyPress(juce::KeyPress::spaceKey)), "after a click on a button, too");
            expectEquals(rig.countBands(), 1);
        }

        void testDots() {
            beginTest("Dots can have the keyboard, and have names");
            EditorRig rig;
            rig.addBand({400.0, -9.0, .5});
            rig.addBand({38.0, 0.0, 1.0, Shape::kLowCut});
            expect(rig.settle());
            std::vector<DotFocus*> dots;
            for (auto* child : rig.main->getChildren()) {
                if (auto* dot = dynamic_cast<DotFocus*>(child); dot != nullptr && dot->isVisible()) {
                    dots.push_back(dot);
                }
            }
            expectEquals(static_cast<int>(dots.size()), 2);
            expect(dots[0]->getTitle() == juce::String::fromUTF8("Boxy, 400 Hz, −9.0 dB"), dots[0]->getTitle());
            expect(dots[1]->getTitle() == "Rumble, 38 Hz, low cut", dots[1]->getTitle());
            expect(rig.centre(*dots[0]).getDistanceFrom(rig.dot(0)) < 1.f);
            const auto press = [&](const int code) { return dots[0]->keyPressed(juce::KeyPress(code)); };
            expect(press(juce::KeyPress::upKey) && press(juce::KeyPress::upKey));
            expectWithinAbsoluteError(rig.read(0).gain, -8.0, 1e-3);
            expect(press(juce::KeyPress::rightKey));
            expectWithinAbsoluteError(rig.read(0).freq, 400.0 * std::exp2(1.0 / 24.0), .1);
            expect(press(juce::KeyPress::leftKey) && press(juce::KeyPress::downKey));
            expect(!press(juce::KeyPress::spaceKey) && !press('q'));
            expect(press(juce::KeyPress::returnKey));
            expect(rig.panel().isOpen() && rig.panel().getBand() == 0);
            expect(press(juce::KeyPress::backspaceKey));
            expectEquals(rig.countBands(), 1);
            expect(!rig.panel().isOpen());
            dots[1]->grabKeyboardFocus();
            if (zltest::needsKeyboard(*this, dots[1]->hasKeyboardFocus(false), "keys on a dot")) {
                expect(rig.key('o'), "the other keys work there, too");
                rig.key('o');
                expect(!rig.key(juce::KeyPress(juce::KeyPress::spaceKey)));
            }

            beginTest("Everything one can use has a name");
            const std::function<void(juce::Component&)> check = [&](juce::Component& parent) {
                for (auto* child : parent.getChildren()) {
                    if (child->isVisible() && child->isAccessible()) {
                        const auto* handler = child->getAccessibilityHandler();
                        if (handler != nullptr && child->getWantsKeyboardFocus()) {
                            expect(handler->getTitle().isNotEmpty(), typeid(*child).name());
                        }
                        check(*child);
                    }
                }
            };
            rig.click(rig.dot(1));
            check(*rig.main);
        }

        void testDynamic() {
            beginTest("Only when too loud: more rows, and the label says what happens now");
            EditorRig rig;
            rig.addBand({6800.0, -8.0, .7});
            expect(rig.settle());
            rig.click(rig.dot(0));
            expectWithinAbsoluteError(rig.panel().getBox().getHeight(), 226.f, .1f);
            rig.click(rig.centre(rig.button("Only when too loud")));
            expect(rig.read(0).dynamic);
            expectWithinAbsoluteError(rig.panel().getBox().getHeight(), 326.f, .1f);
            rig.automate(zlp::PThresholdMode::kID + std::to_string(0), 0.f);
            rig.automate(zlp::PAbsoluteThreshold::kID + std::to_string(0), -50.f);
            const auto get_label = [&] {
                const auto& frame = rig.view().getFrame();
                return getBandLabel(getBandText(frame.bands[0]), frame.bands[0].live_gain).second;
            };
            // a tone as loud as in play(), but the pictures have to come while it sounds
            expect(rig.waitFor([&] {
                rig.play(6800.0);
                return rig.view().getFrame().playing && get_label().startsWith("now ");
            }));
            expect(get_label().contains("8.0 dB"), get_label());
            expect(rig.waitFor([&] {
                rig.play(100.0);
                return rig.view().getFrame().playing && get_label() == "waiting";
            }));
            expectWithinAbsoluteError(rig.view().getFrame().bands[0].gain, -8.f, .01f);

            beginTest("Undo and automation are seen everywhere");
            rig.click(rig.centre(rig.button("Undo")));
            expect(!rig.read(0).dynamic);
            expectWithinAbsoluteError(rig.panel().getBox().getHeight(), 226.f, .1f);
            expect(rig.waitFor([&] { return !rig.view().getFrame().bands[0].dynamic; }));
            rig.automate(zlp::PFreq::kID + std::to_string(0), 2000.f);
            expect(rig.settle());
            expectWithinAbsoluteError(rig.dot(0).x, rig.view().getScale().freqToX(2000.0), .5f);
        }

        void testHost() {
            beginTest("The host finds the parameter under the pointer for its menu");
            EditorRig rig;
            rig.addBand({6800.0, -8.0, .7});
            expect(rig.settle());
            const auto get = [&](juce::Component& c) {
                const auto i = rig.editor->getControlParameterIndex(c);
                return i < 0 ? juce::String()
                    : dynamic_cast<juce::RangedAudioParameter*>(rig.processor.getParameters()[i])->paramID;
            };
            expectEquals(get(rig.button("Original")), juce::String(zlp::PBypass::kID));
            rig.click(rig.dot(0));
            const auto get_slider = [&](const juce::String& name) {
                auto* slider = EditorRig::find<PanelSlider>(*rig.main, [&](const PanelSlider& s) {
                    return s.getTitle() == name;
                });
                return get(*slider);
            };
            expectEquals(get_slider("Gain"), juce::String(zlp::PGain::kID) + "0");
            expectEquals(get_slider("Frequency"), juce::String(zlp::PFreq::kID) + "0");
            // the right button itself opens nothing without a host, and changes nothing
            const auto p = rig.centre(rig.button("On"));
            rig.move(p);
            rig.mouse(p, EditorRig::kRight);
            rig.release(p);
            expect(rig.read(0).on && rig.panel().isOpen());
        }

        void testSize() {
            beginTest("The first window is large enough to read, and fits on the display");
            {
                using zlpanel::sound::getFirstSize;
                expect(getFirstSize({1920, 1080}) == juce::Point(1000, 625));
                expect(getFirstSize({1000, 700}) == juce::Point(896, 560), getFirstSize({1000, 700}).toString());
                expect(getFirstSize({640, 480}) == juce::Point(600, 360), getFirstSize({640, 480}).toString());
                expect(getFirstSize({400, 300}) == juce::Point(600, 345));
                const auto file = zlstate::getUserFolder().getChildFile("ui.xml");
                file.deleteFile();
                PluginProcessor processor;
                const auto get_size = [&processor] {
                    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditorAndMakeActive());
                    const juce::Point size(editor->getWidth(), editor->getHeight());
                    processor.editorBeingDeleted(editor.get());
                    return size;
                };
                expect(get_size() == getFirstSize());
                // whatever was saved stays, also if it is small
                for (const auto& [width, height] : {std::pair{600, 371}, {1280, 800}}) {
                    const auto text = "<UISettings><PARAM id=\"window_w\" value=\"" + juce::String(width)
                        + "\"/><PARAM id=\"window_h\" value=\"" + juce::String(height) + "\"/></UISettings>";
                    expect(file.replaceWithText(text.replace("UISettings", zlstate::schema::kUISettings)));
                    expect(get_size() == juce::Point(width, height), get_size().toString());
                }
                file.deleteFile();
            }

            beginTest("Another size: everything keeps its place, and the size is remembered");
            EditorRig rig;
            rig.addBand({400.0, -9.0, .5});
            expect(rig.settle());
            for (const auto& [width, height] : {std::pair{600, 345}, {900, 700}, {1600, 1000}}) {
                rig.editor->setSize(width, height);
                const auto bounds = rig.main->getLocalBounds();
                expectEquals(bounds.getWidth(), width);
                expect(rig.settle());
                juce::Rectangle<int> last;
                for (const auto* name : {"Add band", "Original", "Undo", "Redo"}) {
                    const auto area = rig.main->getLocalArea(&rig.button(name), rig.button(name).getLocalBounds());
                    expect(bounds.contains(area) && !area.intersects(last), name);
                    expect(static_cast<float>(area.getBottom()) <= rig.view().getScale().getPlotTop() + 1.f, name);
                    last = area;
                }
                rig.click(rig.dot(0));
                expect(rig.panel().isOpen());
                expect(bounds.toFloat().contains(rig.panel().getBox()));
                rig.key(juce::KeyPress(juce::KeyPress::escapeKey));
            }
            rig.close();
            rig.open();
            expectEquals(rig.editor->getWidth(), 1600);
            expectEquals(rig.editor->getHeight(), 1000);
            rig.editor->setSize(1280, 800);
        }
    };

    NewInterfaceTest new_interface_test;
}

#endif
