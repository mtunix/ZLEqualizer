// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "band_fixture.hpp"

#include <stdexcept>

#include "../source/panel/sound_view/band_panel.hpp"
#include "BinaryData.h"

namespace {
    using namespace zlpanel::sound;
    using Point = juce::Point<float>;

    /** the panel in a view of the usual size, with what the user would do to it */
    struct PanelFixture : zltest::BandFixture {
        juce::Component view;
        BandPanel panel{edit};
        int closes{0}, hears{0}, hear_ends{0};
        size_t heard_band{99};

        explicit PanelFixture(const int width = 1280, const int height = 800) {
            view.setSize(width, height);
            view.setVisible(true);
            view.addChildComponent(panel);
            panel.setScale(SoundScale(static_cast<float>(width), static_cast<float>(height)));
            panel.onClose = [this] { ++closes; };
            panel.onHear = [this](const size_t band) {
                ++hears;
                heard_band = band;
            };
            panel.onHearEnd = [this] { ++hear_ends; };
        }

        ~PanelFixture() { panel.onHearEnd = nullptr; }

        template <typename T>
        T& find(const juce::String& title) {
            for (auto* child : panel.getChildren()) {
                auto* c = dynamic_cast<T*>(child);
                const auto* button = dynamic_cast<juce::Button*>(child);
                if (c != nullptr && (child->getTitle() == title
                    || (button != nullptr && button->getButtonText() == title))) {
                    return *c;
                }
            }
            jassertfalse;
            throw std::runtime_error(title.toStdString());
        }

        juce::Button& button(const juce::String& name) { return find<juce::Button>(name); }

        PanelSlider& slider(const juce::String& name) { return find<PanelSlider>(name); }

        NumberBox& number(const juce::String& name) { return find<NumberBox>("Type " + name.toLowerCase()); }

        juce::ComboBox& shape() { return find<juce::ComboBox>("Shape"); }

        /** type into a number box and press a key */
        void type(const juce::String& name, const juce::String& text, const int key = juce::KeyPress::returnKey) {
            auto& box = number(name);
            box.focusGained(juce::Component::focusChangedByTabKey);
            box.setText(text, false);
            box.keyPressed(juce::KeyPress(key));
        }

        static juce::MouseEvent mouse(juce::Component& c, const Point position, const juce::ModifierKeys mods) {
            return {juce::Desktop::getInstance().getMainMouseSource(), position, mods, 0.f, 0.f, 0.f, 0.f, 0.f, &c, &c,
                    juce::Time::getCurrentTime(), position, juce::Time::getCurrentTime(), 1, false};
        }

        /** drag a slider in several moves */
        void drag(const juce::String& name, const std::vector<float>& distances, const int mods = 0) {
            auto& s = slider(name);
            const juce::ModifierKeys keys(juce::ModifierKeys::leftButtonModifier | mods);
            Point at(20.f, 10.f);
            s.mouseDown(mouse(s, at, keys));
            for (const auto distance : distances) {
                at.x += distance;
                s.mouseDrag(mouse(s, at, keys));
            }
            s.mouseUp(mouse(s, at, keys));
        }

        /** what lasts as long as it is held ends when nobody can see it */
        void showInWindow() {
            view.addToDesktop(juce::ComponentPeer::windowIsTemporary);
            view.setVisible(true);
        }

        /** long enough for a few looks at the mouse */
        static void letTimersRun() {
            for (int i = 0; i < 8; ++i) {
                juce::Thread::sleep(25);
                juce::Timer::callPendingTimersSynchronously();
            }
        }

        /** the distance from a point of the view to a control */
        float distance(juce::Component& c, const Point p) const {
            return getDistance(view.getLocalArea(&c, c.getLocalBounds()).toFloat(), p);
        }
    };

    class BandPanelTest final : public juce::UnitTest {
    public:
        BandPanelTest() : juce::UnitTest("Band panel", "sound_view") {
        }

        void runTest() override {
            testPlace();
            testSmallViews();
            testLayout();
            testDistance();
            testFollowing();
            testTyping();
            testAuto();
            testDragging();
            testKeys();
            testButtons();
            testHearing();
            testShapeMenu();
            testHostMenu();
            testAccessibility();
            testWindow();
            const auto folder = juce::SystemStats::getEnvironmentVariable("ZL_TEST_PICTURES", {});
            if (folder.isNotEmpty()) {
                takePictures(juce::File::getCurrentWorkingDirectory().getChildFile(folder));
            }
        }

    private:
        void testPlace() {
            beginTest("The panel opens beside the pointer, inside of its parent, with Delete nearest");
            for (const auto dynamic : {false, true}) {
                PanelFixture f;
                f.edit.create({6800.0, -8.0, .7});
                f.edit.setDynamic(0, dynamic);
                const auto height = dynamic ? 326.f : 226.f;
                for (const auto x : {8.f, 9.f, 300.f, 640.f, 931.f, 933.f, 1000.f, 1271.f, 1272.f}) {
                    for (const auto y : {66.f, 67.f, 300.f, 459.f, 461.f, 559.f, 561.f, 700.f, 757.f, 758.f}) {
                        const Point pointer(x, y);
                        const auto what = juce::String(x) + ", " + juce::String(y);
                        f.panel.open(0, pointer);
                        const auto box = f.panel.getBox();
                        expectWithinAbsoluteError(box.getWidth(), 316.f, 1e-3f, what);
                        expectWithinAbsoluteError(box.getHeight(), height, 1e-3f, what);
                        expect(juce::Rectangle<float>(8.f, 66.f, 1264.f, 692.f).expanded(1e-3f).contains(box), what);
                        expect(!box.contains(pointer), what);
                        expect(f.panel.getPlace().left == (x + 24.f + 316.f > 1272.f), what);
                        expect(f.panel.getPlace().up == (y - 28.f + height > 758.f), what);
                        auto& nearest = f.button("Delete");
                        const auto distance = f.distance(nearest, pointer);
                        expect(distance <= 40.f, what + ": " + juce::String(distance));
                        for (auto* child : f.panel.getChildren()) {
                            if (child->isVisible()) {
                                expect(child == &nearest || f.distance(*child, pointer) >= distance, what);
                                expect(f.panel.getLocalArea(&f.view, box).expanded(1.f)
                                        .contains(child->getBounds().toFloat()), what + ": " + child->getTitle());
                            }
                        }
                    }
                }
            }

            beginTest("The same places as in the mock");
            PanelFixture f;
            f.edit.create({400.0, -9.0, .35});
            // where screenshot 01 has it
            f.panel.open(0, {522.f, 510.f});
            expect(f.panel.getBox() == juce::Rectangle<float>(546.f, 482.f, 316.f, 226.f));
            expect(f.button("Delete").getX() < f.button("On").getX());
            f.edit.setDynamic(0, true);
            f.panel.open(0, {1079.f, 481.f});
            // and screenshot 04
            expect(f.panel.getBox() == juce::Rectangle<float>(739.f, 183.f, 316.f, 326.f));
            expect(f.button("Delete").getX() > f.button("On").getX());
            expect(f.button("Delete").getY() > f.slider("Gain").getY());
            expect(f.slider("Gain").getY() > f.slider("Threshold").getY());
            expect(f.slider("Frequency").getY() > f.slider("Gain").getY());
        }

        void testSmallViews() {
            beginTest("At every size the panel fits, and is not too small to read");
            for (const auto& [width, height] : {std::pair{600, 345}, {600, 1200}, {2000, 345}, {900, 560},
                                                {2560, 1600}, {3000, 1200}}) {
                PanelFixture f(width, height);
                f.edit.create({1000.0, 5.0});
                f.edit.setDynamic(0, true);
                const auto w = static_cast<float>(width), h = static_cast<float>(height);
                for (const auto x : {0.f, w * .25f, w * .5f, w * .75f, w}) {
                    for (const auto y : {h * .1f, h * .5f, h * .94f}) {
                        f.panel.open(0, {x, y});
                        const auto what = juce::String(width) + "x" + juce::String(height) + " at " + juce::String(x)
                            + ", " + juce::String(y);
                        expect(f.view.getLocalBounds().toFloat().contains(f.panel.getBox()), what);
                        expectGreaterOrEqual(f.panel.getPlace().unit, .74f, what);
                    }
                }
                expectWithinAbsoluteError(f.panel.getBox().getWidth(), 316.f * f.panel.getPlace().unit, .01f);
            }

            beginTest("The panel stays inside when the window changes its size");
            PanelFixture f;
            f.edit.create({});
            f.panel.open(0, {1200.f, 740.f});
            f.view.setSize(800, 500);
            f.panel.setScale(SoundScale(800.f, 500.f));
            expect(f.view.getLocalBounds().toFloat().contains(f.panel.getBox()));
            expect(f.panel.isOpen());
        }

        void testLayout() {
            beginTest("The panel grows and shrinks with Only when too loud, and keeps its side");
            PanelFixture f;
            f.edit.create({400.0, -9.0, .35});
            f.panel.open(0, {300.f, 540.f});
            expect(!f.panel.getPlace().up);
            expect(!f.slider("Threshold").isVisible());
            f.button("Only when too loud").onClick();
            expectWithinAbsoluteError(f.panel.getBox().getHeight(), 326.f, 1e-3f);
            expect(!f.panel.getPlace().up);
            // there is no room below, so the new rows are above and the others stay
            expectWithinAbsoluteError(f.panel.getBox().getBottom(), 738.f, 1e-3f);
            expect(f.slider("Threshold").isVisible());
            expectEquals(f.number("Threshold").getText(), juce::String("Auto"));
            f.button("Only when too loud").onClick();
            expectWithinAbsoluteError(f.panel.getBox().getY(), 512.f, 1e-3f);
            expect(!f.slider("Threshold").isVisible());

            beginTest("Only when too loud stays under the pointer, wherever it fits");
            for (const auto x : {300.f, 1100.f}) {
                for (auto y = 70.f; y < 758.f; y += 23.f) {
                    PanelFixture g;
                    g.edit.create({400.0, -9.0, .35});
                    g.panel.open(0, {x, y});
                    const auto what = juce::String(x) + ", " + juce::String(y);
                    auto& button = g.button("Only when too loud");
                    const auto get_places = [&g] {
                        std::vector<juce::Rectangle<int>> places;
                        for (const auto* name : {"Only when too loud", "Delete", "On", "Hold to hear"}) {
                            auto& b = g.button(name);
                            places.push_back(g.view.getLocalArea(&b, b.getLocalBounds()));
                        }
                        return places;
                    };
                    const auto places = get_places();
                    for (auto i = 0; i < 2; ++i) {
                        button.onClick();
                        expect(get_places() == places, what);
                        expect(juce::Rectangle<float>(8.f, 66.f, 1264.f, 692.f).expanded(.1f)
                                .contains(g.panel.getBox()), what);
                        for (auto* child : g.panel.getChildren()) {
                            expect(!child->isVisible() || g.panel.getLocalArea(&g.view, g.panel.getBox()).expanded(1.f)
                                    .contains(child->getBounds().toFloat()), what + ": " + child->getTitle());
                            for (auto* other : g.panel.getChildren()) {
                                // a slider and its number have the same row
                                expect(child == other || !child->isVisible() || !other->isVisible()
                                       || child->getBounds().getIntersection(other->getBounds()).getHeight() < 2
                                       || child->getBounds().getIntersection(other->getBounds()).getWidth() < 9, what);
                            }
                        }
                    }
                }
            }

            beginTest("Hold to hear can be pressed only while the EQ is heard");
            f.panel.setOriginal(true);
            expect(!f.button("Hold to hear").isEnabled());
            expect(f.button("Delete").isEnabled() && f.slider("Gain").isEnabled());
            f.panel.setOriginal(false);
            expect(f.button("Hold to hear").isEnabled());

            beginTest("The mouse goes through the shadow");
            const auto box = f.panel.getBox();
            expect(f.view.getComponentAt(box.getCentre().toInt()) != &f.view);
            for (const auto p : {box.getTopLeft().translated(-3.f, 20.f), box.getBottomLeft().translated(20.f, 3.f),
                                 box.getTopRight().translated(3.f, 20.f)}) {
                expect(f.view.getComponentAt(p.toInt()) == &f.view);
            }
        }

        void testDistance() {
            beginTest("The panel closes 150 px away");
            const juce::Rectangle<float> box(500.f, 200.f, 316.f, 226.f);
            expectEquals(getDistance(box, {600.f, 300.f}), 0.f);
            expectEquals(getDistance(box, {470.f, 160.f}), 50.f);
            expect(!isPointerFarFromPanel(box, {350.f, 300.f}, 1.f));
            expect(isPointerFarFromPanel(box, {349.f, 300.f}, 1.f));
            expect(!isPointerFarFromPanel(box, {500.f - 105.f, 200.f - 105.f}, 1.f));
            expect(isPointerFarFromPanel(box, {500.f - 107.f, 200.f - 107.f}, 1.f));
            expect(isPointerFarFromPanel(box, {400.f, 300.f}, .5f));
            // the place where it opened is never far
            PanelFixture f;
            f.edit.create({});
            f.panel.open(0, {1272.f, 758.f});
            expect(!f.panel.isFar({1272.f, 758.f}));
        }

        void testFollowing() {
            beginTest("Opening changes no parameter");
            PanelFixture f;
            f.automate(BandPara::kFilterStatus, zlp::kOn);
            f.automate(BandPara::kFilterType, zldsp::filter::kFlatTilt);
            f.automate(BandPara::kFreq, 100000.0);
            f.automate(BandPara::kGain, 30.0);
            f.automate(BandPara::kTargetGain, -30.0);
            f.automate(BandPara::kDynamicON, 1.0);
            f.automate(BandPara::kRelease, 5000.0);
            const auto before = f.readAll();
            zltest::HostLog host(f.processor);
            f.panel.open(0, {500.f, 400.f});
            expectEquals(f.shape().getText(), juce::String("Flat tilt"));
            expectEquals(f.shape().getSelectedId(), 0);
            expectEquals(f.number("Gain").getText(), juce::String::fromUTF8("−30.0 dB"));
            expectEquals(f.number("Frequency").getText(), juce::String("100.0 kHz"));
            expectEquals(f.number("Release").getText(), juce::String("5000 ms"));
            f.panel.refresh();
            f.number("Gain").focusGained(juce::Component::focusChangedByTabKey);
            f.number("Gain").focusLost(juce::Component::focusChangedByTabKey);
            // a slider that is already at its end does not pull an old value into the range
            f.drag("Gain", {-5.f, -5.f});
            f.drag("Frequency", {30.f});
            f.panel.close();
            expect(f.readAll() == before);
            expect(host.isEmpty());
            expect(!f.edit.canUndo());

            beginTest("The panel follows the host's automation and undo");
            f.edit.remove(0);
            f.edit.create({400.0, -9.0, .35});
            f.panel.open(0, {500.f, 400.f});
            expectEquals(f.number("Gain").getText(), juce::String::fromUTF8("−9.0 dB"));
            f.automate(BandPara::kGain, 3.0);
            f.panel.refresh();
            expectEquals(f.number("Gain").getText(), juce::String("+3.0 dB"));
            f.edit.set(0, Field::kFreq, 2500.0);
            f.panel.refresh();
            expectEquals(f.number("Frequency").getText(), juce::String("2.5 kHz"));
            f.edit.undo();
            f.panel.refresh();
            expectEquals(f.number("Frequency").getText(), juce::String("400 Hz"));
            f.closes = 0;
            f.edit.undo();
            f.panel.refresh();
            expect(!f.panel.isOpen(), "the band is gone");
            expectEquals(f.closes, 1);

            beginTest("A free band has no panel");
            f.panel.open(7, {500.f, 400.f});
            expect(!f.panel.isOpen());
        }

        void testTyping() {
            beginTest("Typed numbers");
            PanelFixture f;
            f.edit.create({400.0, -9.0, .35});
            f.panel.open(0, {500.f, 400.f});
            const auto check = [&](const juce::String& name, const juce::String& typed, const double value,
                                   const juce::String& shown) {
                f.type(name, typed);
                const auto v = f.edit.read(0);
                const auto actual = name == "Gain" ? v.gain : name == "Frequency" ? v.freq : v.getWidth();
                expectWithinAbsoluteError(actual, value, std::abs(value) * 1e-3 + 1e-3, name + " " + typed);
                expectEquals(f.number(name).getText(), shown);
            };
            check("Frequency", "2.5k", 2500.0, "2.5 kHz");
            check("Frequency", "80", 80.0, "80 Hz");
            check("Gain", juce::String::fromUTF8("−6"), -6.0, juce::String::fromUTF8("−6.0 dB"));
            check("Gain", "4,5", 4.5, "+4.5 dB");
            check("Width", "0,7", .7, "0.70 oct");
            check("Gain", "100", 24.0, "+24.0 dB");
            // nonsense is ignored
            check("Gain", "loud", 24.0, "+24.0 dB");
            check("Gain", "", 24.0, "+24.0 dB");

            beginTest("A frequency below the picture can be typed, but not reached with the mouse or a key");
            f.type("Frequency", "20");
            expectWithinAbsoluteError(f.edit.read(0).freq, 20.0, 1e-3);
            expectEquals(f.number("Frequency").getText(), juce::String("20 Hz"));
            f.slider("Frequency").keyPressed(juce::KeyPress(juce::KeyPress::leftKey));
            expectWithinAbsoluteError(f.edit.read(0).freq, 20.0, 1e-3);
            f.type("Frequency", "1,000 Hz");
            expectWithinAbsoluteError(f.edit.read(0).freq, 1000.0, 1e-3);
            for (int i = 0; i < 200; ++i) {
                f.slider("Frequency").keyPressed(juce::KeyPress(juce::KeyPress::leftKey));
            }
            expectWithinAbsoluteError(f.edit.read(0).freq, 28.0, 1e-2);

            beginTest("After typing nothing is selected, or it would be drawn a second time");
            for (const auto* text : {"", "24"}) {
                auto& box = f.number("Gain");
                box.focusGained(juce::Component::focusChangedByTabKey);
                box.selectAll();
                if (juce::String(text).isNotEmpty()) {
                    box.setText(text, false);
                    box.selectAll();
                }
                box.keyPressed(juce::KeyPress(juce::KeyPress::returnKey));
                expect(box.getHighlightedRegion().isEmpty());
            }

            beginTest("Escape and leaving");
            const auto before = f.readAll();
            f.type("Gain", "3", juce::KeyPress::escapeKey);
            expect(f.readAll() == before);
            expect(f.panel.isOpen());
            expectEquals(f.number("Gain").getText(), juce::String("+24.0 dB"));
            // the shown text is rounded, so leaving it alone must not take it as a new value
            f.automate(BandPara::kFreq, 1234.5);
            f.panel.refresh();
            const auto rounded = f.readAll();
            f.type("Frequency", f.number("Frequency").getText());
            expect(f.readAll() == rounded);
            auto& box = f.number("Gain");
            box.focusGained(juce::Component::focusChangedByTabKey);
            box.setText("5", false);
            expect(f.panel.isBusy());
            box.focusLost(juce::Component::focusChangedByMouseClick);
            expectWithinAbsoluteError(f.edit.read(0).gain, 5.0, 1e-3);
            expect(!f.panel.isBusy());

            beginTest("What is typed when the panel closes counts, for the right band");
            f.edit.create({3000.0, 1.0});
            box.focusGained(juce::Component::focusChangedByTabKey);
            box.setText("7", false);
            f.panel.open(1, {700.f, 400.f});
            expectWithinAbsoluteError(f.edit.read(0).gain, 7.0, 1e-3);
            expectWithinAbsoluteError(f.edit.read(1).gain, 1.0, 1e-3);
            expectEquals(box.getText(), juce::String("+1.0 dB"));

            beginTest("What is typed when the host takes the band away counts for nothing");
            for (const auto by_refresh : {true, false}) {
                PanelFixture g;
                g.edit.create({400.0, -9.0, .35});
                g.panel.open(0, {500.f, 400.f});
                g.number("Gain").focusGained(juce::Component::focusChangedByTabKey);
                g.number("Gain").setText("7", false);
                g.number("Frequency").focusGained(juce::Component::focusChangedByTabKey);
                g.number("Frequency").setText("2k", false);
                g.automate(BandPara::kFilterStatus, zlp::kOff);
                const auto removed = g.readAll();
                by_refresh ? g.panel.refresh() : g.panel.close();
                expect(!g.panel.isOpen());
                expectEquals(g.closes, 1);
                expect(g.readAll() == removed);
            }

            beginTest("Closing again while it closes does nothing");
            {
                PanelFixture g;
                g.edit.create({400.0, -9.0, .35});
                g.panel.open(0, {500.f, 400.f});
                g.panel.onClose = [&g] {
                    ++g.closes;
                    g.panel.close();
                    g.panel.refresh();
                };
                g.panel.onHearEnd = [&g] { g.panel.close(); };
                auto& hear = g.find<HoldButton>("Hold to hear");
                hear.mouseDown(PanelFixture::mouse(hear, {5.f, 5.f}, juce::ModifierKeys::leftButtonModifier));
                g.number("Gain").setText("7", false);
                g.panel.close();
                expectEquals(g.closes, 1);
                expectWithinAbsoluteError(g.edit.read(0).gain, 7.0, 1e-3);
            }

            beginTest("Automation does not disturb typing");
            box.focusGained(juce::Component::focusChangedByTabKey);
            box.setText("8", false);
            f.automate(BandPara::kGain, 2.0, 1);
            f.panel.refresh();
            expectEquals(box.getText(), juce::String("8"));
            box.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
            expectEquals(box.getText(), juce::String("+2.0 dB"));

            beginTest("Threshold");
            f.button("Only when too loud").onClick();
            f.type("Threshold", "35");
            expectEquals(f.number("Threshold").getText(), juce::String::fromUTF8("−35 dB"));
            expect(f.edit.read(1).threshold_kind == BandValues::Threshold::kAbsolute);
            f.type("Threshold", "auto");
            expectEquals(f.number("Threshold").getText(), juce::String("Auto"));
            f.type("Attack", "4");
            expectEquals(f.number("Attack").getText(), juce::String("4.0 ms"));
        }

        void testAuto() {
            beginTest("A double-click on the threshold, or on its number, makes it automatic again");
            PanelFixture f;
            f.edit.create({400.0, -9.0, .35});
            f.edit.setDynamic(0, true);
            f.panel.open(0, {300.f, 300.f});
            auto& slider = f.slider("Threshold");
            auto& number = f.number("Threshold");
            const juce::ModifierKeys left(juce::ModifierKeys::leftButtonModifier);
            f.type("Threshold", "-30");
            expect(number.getText() != "Auto", number.getText());
            slider.mouseDoubleClick(PanelFixture::mouse(slider, {20.f, 10.f}, left));
            expectEquals(number.getText(), juce::String("Auto"));
            expect(f.edit.read(0).threshold_kind == BandValues::Threshold::kAuto);
            f.edit.undo();
            f.panel.refresh();
            expect(number.getText() != "Auto", "it is one step for undo");
            number.focusGained(juce::Component::focusChangedByMouseClick);
            number.setText("-5", false);
            number.mouseDoubleClick(PanelFixture::mouse(number, {20.f, 10.f}, left));
            expectEquals(number.getText(), juce::String("Auto"));
            expect(f.edit.read(0).threshold_kind == BandValues::Threshold::kAuto);
            // it says so
            for (juce::SettableTooltipClient* c : {static_cast<juce::SettableTooltipClient*>(&slider),
                                                   static_cast<juce::SettableTooltipClient*>(&number)}) {
                expect(c->getTooltip().contains("Double-click"));
            }
            expect(slider.getDescription().contains("Double-click"));
            expect(number.getDescription().contains("Double-click"));
        }

        void testDragging() {
            beginTest("Sliders move with the pointer, finer with Shift");
            PanelFixture f;
            f.edit.create({400.0, 0.0, .9});
            f.panel.open(0, {500.f, 400.f});
            f.history.clear();
            // the track is 136 px long and 48 dB
            f.drag("Gain", {17.f, 17.f, 0.f});
            expectWithinAbsoluteError(f.edit.read(0).gain, 12.0, .06);
            expect(f.edit.undo().has_value());
            expect(!f.edit.canUndo(), "one step");
            expectWithinAbsoluteError(f.edit.read(0).gain, 0.0, 1e-3);
            f.panel.refresh();
            f.drag("Gain", {-34.f}, juce::ModifierKeys::shiftModifier);
            expectWithinAbsoluteError(f.edit.read(0).gain, -2.4, .06);
            f.drag("Frequency", {500.f});
            expectWithinAbsoluteError(f.edit.read(0).freq, 19000.0, 1.0);
            f.drag("Width", {-500.f});
            expectWithinAbsoluteError(f.edit.read(0).getWidth(), .1, 1e-3);

            beginTest("The host sees one beginning and one end");
            zltest::HostLog host(f.processor);
            f.drag("Gain", {3.f, 4.f, -5.f, 6.f});
            const auto counts = host.get(BandPara::kGain);
            expectEquals(counts.begins, 1);
            expectEquals(counts.values, 4);
            expectEquals(counts.ends, 1);

            beginTest("A click on a slider changes nothing");
            host.clear();
            f.drag("Gain", {});
            f.drag("Gain", {0.f});
            f.drag("Gain", {20.f}, juce::ModifierKeys::rightButtonModifier);
            expect(host.isEmpty());

            beginTest("A drag ends when the panel closes");
            auto& s = f.slider("Gain");
            const juce::ModifierKeys left(juce::ModifierKeys::leftButtonModifier);
            s.mouseDown(PanelFixture::mouse(s, {20.f, 5.f}, left));
            s.mouseDrag(PanelFixture::mouse(s, {40.f, 5.f}, left));
            expect(f.edit.isDragging());
            expect(f.panel.isBusy());
            f.panel.close();
            expect(!f.edit.isDragging());
            expect(host.isBalanced());

            beginTest("A drag ends when the system never says that the button went up");
            if (zltest::needsDisplay(*this, "a lost mouse button")) {
                zltest::FakeInput input;
                f.panel.open(0, {500.f, 400.f});
                f.showInWindow();
                const auto start = [&] {
                    input.buttons = left;
                    s.mouseDown(PanelFixture::mouse(s, {20.f, 5.f}, left));
                    s.mouseDrag(PanelFixture::mouse(s, {40.f, 5.f}, left));
                };
                start();
                PanelFixture::letTimersRun();
                expect(f.edit.isDragging());
                input.buttons = {};
                PanelFixture::letTimersRun();
                expect(!f.edit.isDragging());
                expect(!f.panel.isBusy());
                const auto gain = f.edit.read(0).gain;
                s.mouseDrag(PanelFixture::mouse(s, {60.f, 5.f}, left));
                expect(juce::exactlyEqual(f.edit.read(0).gain, gain), "it does not go on by itself");
                start();
                input.buttons = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier
                                                   | juce::ModifierKeys::rightButtonModifier);
                PanelFixture::letTimersRun();
                expect(!f.edit.isDragging(), "a second button");
                f.view.removeFromDesktop();
                f.panel.close();
                expect(host.isBalanced());
            }

            beginTest("Dragging an automatic threshold");
            f.panel.open(0, {500.f, 400.f});
            f.button("Only when too loud").onClick();
            f.drag("Threshold", {17.f});
            expectEquals(f.number("Threshold").getText(), juce::String::fromUTF8("−30 dB"));
            f.edit.undo();
            f.panel.refresh();
            expectEquals(f.number("Threshold").getText(), juce::String("Auto"));
        }

        void testKeys() {
            beginTest("Arrow keys on a slider");
            PanelFixture f;
            f.edit.create({400.0, 0.0, .9});
            f.panel.open(0, {500.f, 400.f});
            f.history.clear();
            for (int i = 0; i < 4; ++i) {
                f.slider("Gain").keyPressed(juce::KeyPress(juce::KeyPress::rightKey));
            }
            expectWithinAbsoluteError(f.edit.read(0).gain, 2.0, 1e-3);
            f.edit.undo();
            expectWithinAbsoluteError(f.edit.read(0).gain, 0.0, 1e-3);
            expect(!f.slider("Gain").keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)), "Space is for the host");

            beginTest("Escape closes");
            expect(f.panel.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
            expect(!f.panel.isOpen());
            expectEquals(f.closes, 1);
        }

        void testButtons() {
            beginTest("On, off and delete");
            PanelFixture f;
            f.edit.create({400.0, 0.0, .9});
            f.panel.open(0, {500.f, 400.f});
            auto& on = f.button("On");
            expect(on.getToggleState());
            on.onClick();
            expect(!f.edit.read(0).on);
            expectEquals(on.getButtonText(), juce::String("Off"));
            expect(!on.getToggleState());
            on.onClick();
            expect(f.edit.read(0).on);
            f.button("Delete").onClick();
            expect(!f.edit.read(0).exists);
            expect(!f.panel.isOpen());
            expectEquals(f.closes, 1);
            f.edit.undo();
            expect(f.edit.read(0).exists);

            beginTest("No button brings back a band that the host has just taken away");
            f.panel.open(0, {500.f, 400.f});
            f.automate(BandPara::kFilterStatus, zlp::kOff);
            const auto removed = f.readAll();
            on.onClick();
            f.panel.open(0, {500.f, 400.f});
            expect(f.readAll() == removed);
            for (const auto* name : {"On", "Only when too loud", "Delete"}) {
                f.automate(BandPara::kFilterStatus, zlp::kOn);
                f.panel.open(0, {500.f, 400.f});
                f.automate(BandPara::kFilterStatus, zlp::kOff);
                f.button(name).onClick();
                expect(f.readAll() == removed, name);
                expect(!f.panel.isOpen(), name);
            }
            f.automate(BandPara::kFilterStatus, zlp::kOn);

            beginTest("A right click presses no button");
            f.panel.open(0, {500.f, 400.f});
            auto& remove = f.find<PanelButton>("Delete");
            const auto right = PanelFixture::mouse(remove, {5.f, 5.f}, juce::ModifierKeys::rightButtonModifier);
            remove.mouseDown(right);
            remove.mouseUp(right);
            expect(f.edit.read(0).exists);
        }

        void testHearing() {
            beginTest("Hold to hear begins and ends");
            PanelFixture f;
            f.edit.create({});
            f.edit.create({});
            f.panel.open(1, {500.f, 400.f});
            auto& hear = f.find<HoldButton>("Hold to hear");
            const auto left = PanelFixture::mouse(hear, {5.f, 5.f}, juce::ModifierKeys::leftButtonModifier);
            const auto check = [&](const int hears, const int ends) {
                expectEquals(f.hears, hears);
                expectEquals(f.hear_ends, ends);
                expect(hear.getToggleState() == (hears > ends));
            };
            hear.mouseDown(left);
            check(1, 0);
            expectEquals(static_cast<int>(f.heard_band), 1);
            expect(f.panel.isBusy());
            hear.mouseUp(left);
            check(1, 1);
            const juce::KeyPress space(juce::KeyPress::spaceKey);
            expect(hear.keyPressed(space));
            // the system repeats a key that is held
            expect(hear.keyPressed(space));
            check(2, 1);
            // no key is really down
            hear.keyStateChanged(false);
            check(2, 2);

            beginTest("Hearing ends when something gets in the way");
            hear.mouseDown(left);
            hear.focusLost(juce::Component::focusChangedDirectly);
            check(3, 3);
            hear.mouseUp(left);
            check(3, 3);
            hear.mouseDown(left);
            f.panel.close();
            check(4, 4);
            f.panel.open(1, {500.f, 400.f});
            hear.mouseDown(left);
            f.edit.remove(1);
            f.panel.refresh();
            check(5, 5);
            f.panel.open(0, {500.f, 400.f});
            hear.mouseDown(left);
            f.view.removeChildComponent(&f.panel);
            check(6, 6);
            int ends = 0;
            {
                zltest::BandFixture g;
                g.edit.create({});
                BandPanel panel(g.edit);
                panel.onHearEnd = [&] { ++ends; };
                panel.open(0, {});
                for (auto* child : panel.getChildren()) {
                    if (auto* button = dynamic_cast<HoldButton*>(child)) {
                        button->mouseDown(left);
                    }
                }
            }
            expectEquals(ends, 1);
        }

        void testShapeMenu() {
            beginTest("The shape menu");
            PanelFixture f;
            f.edit.create({400.0, -9.0, .35});
            f.panel.open(0, {500.f, 400.f});
            expectEquals(f.shape().getNumItems(), 5);
            expectEquals(f.shape().getText(), juce::String("Bell"));
            f.shape().setSelectedId(4, juce::sendNotificationSync);
            expect(f.edit.read(0).getShape() == Shape::kLowCut);
            expect(!f.slider("Gain").isEnabled());
            expect(!f.slider("Width").isEnabled());
            expect(!f.button("Only when too loud").isEnabled());
            expect(f.slider("Frequency").isEnabled());
            expectEquals(f.number("Gain").getText(), juce::String::fromUTF8("–"));
            f.edit.undo();
            f.panel.refresh();
            expectEquals(f.shape().getText(), juce::String("Bell"));

            beginTest("From a type that is not in the menu to one that is");
            f.automate(BandPara::kFilterType, zldsp::filter::kNotch);
            f.panel.refresh();
            expectEquals(f.shape().getText(), juce::String("Notch"));
            expect(f.slider("Width").isEnabled());
            expect(!f.slider("Gain").isEnabled());
            f.shape().setSelectedId(1, juce::sendNotificationSync);
            expect(f.edit.read(0).getShape() == Shape::kBell);
        }

        void testHostMenu() {
            beginTest("A right click on a control finds its parameter");
            PanelFixture f;
            for (int i = 0; i < 4; ++i) {
                f.edit.create({6800.0, -8.0, .7});
            }
            f.panel.open(3, {500.f, 400.f});
            const auto check = [&](juce::Component& c, const juce::String& id) {
                auto* at = f.view.getComponentAt(f.view.getLocalPoint(&c, c.getLocalBounds().getCentre()));
                expect(at != nullptr);
                expectEquals(at == nullptr ? juce::String() : at->getComponentID(), id);
                expect(f.processor.parameters_.getParameter(id) != nullptr);
            };
            check(f.slider("Gain"), "gain3");
            check(f.number("Gain"), "gain3");
            check(f.slider("Frequency"), "freq3");
            check(f.number("Frequency"), "freq3");
            check(f.slider("Width"), "q3");
            check(f.shape(), "filter_type3");
            check(f.button("On"), "filter_status3");
            check(f.button("Only when too loud"), "dynamic_on3");
            f.button("Only when too loud").onClick();
            check(f.slider("Gain"), "target_gain3");
            check(f.number("Threshold"), "absolute_threshold3");
            check(f.slider("Attack"), "attack3");
            check(f.slider("Release"), "release3");
        }

        void testAccessibility() {
            beginTest("Names and values for screen readers");
            PanelFixture f;
            f.edit.create({400.0, -9.0, .35});
            f.panel.open(0, {500.f, 400.f});
            expectEquals(f.panel.getTitle(), juce::String("Band at 400 Hz"));
            for (auto* child : f.panel.getChildren()) {
                const auto* button = dynamic_cast<juce::Button*>(child);
                expect(child->getTitle().isNotEmpty() || (button != nullptr && button->getButtonText().isNotEmpty()));
            }
            // without a window there is no handler to ask, so make one
            struct Reader final : juce::Component {
            } window;
            window.setSize(1280, 800);
            window.addAndMakeVisible(f.view);
            if (!zltest::needsDisplay(*this, "the values for screen readers")) {
                return;
            }
            window.addToDesktop(juce::ComponentPeer::windowIsTemporary);
            window.setVisible(true);
            auto* handler = f.slider("Gain").getAccessibilityHandler();
            expect(handler != nullptr && handler->getValueInterface() != nullptr);
            if (handler != nullptr && handler->getValueInterface() != nullptr) {
                auto* value = handler->getValueInterface();
                expect(handler->getRole() == juce::AccessibilityRole::slider);
                expectEquals(handler->getTitle(), juce::String("Gain"));
                expectEquals(value->getCurrentValueAsString(), juce::String::fromUTF8("−9.0 dB"));
                value->setValue(3.0);
                expectWithinAbsoluteError(value->getCurrentValue(), 3.0, 1e-3);
                value->setValueAsString("-4 dB");
                expectWithinAbsoluteError(f.edit.read(0).gain, -4.0, 1e-3);
            }
            window.removeFromDesktop();
            window.removeChildComponent(&f.view);
        }

        /** the panel in a window, with the mouse and the keyboard as the system reports them */
        void testWindow() {
            beginTest("Clicking and typing in a window");
            if (!zltest::needsDisplay(*this, "clicking and typing")) {
                return;
            }
            PanelFixture f;
            f.edit.create({400.0, -9.0, .35});
            f.panel.setReducedMotion(true);
            f.view.addToDesktop(juce::ComponentPeer::windowIsTemporary);
            f.view.setVisible(true);
            f.panel.open(0, {500.f, 400.f});
            auto* peer = f.view.getPeer();
            juce::int64 time = juce::Time::currentTimeMillis();
            const juce::ModifierKeys none, left(juce::ModifierKeys::leftButtonModifier);
            const auto send = [&](const Point p, const juce::ModifierKeys mods) {
                peer->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, p, mods, 0.f, 0.f, time += 1000);
            };
            const auto centre = [&](juce::Component& c) {
                return f.view.getLocalArea(&c, c.getLocalBounds()).getCentre().toFloat();
            };

            // drag a slider
            const auto at = centre(f.slider("Gain"));
            send(at, none);
            send(at, left);
            send(at.translated(17.f, 0.f), left);
            expect(f.edit.isDragging());
            send(at.translated(34.f, 0.f), left);
            send(at.translated(34.f, 0.f), none);
            expect(!f.edit.isDragging());
            expectWithinAbsoluteError(f.edit.read(0).gain, 3.0, .06);

            // the right button is for the host's menu
            struct Listener final : juce::MouseListener {
                juce::String id;
                void mouseDown(const juce::MouseEvent& e) override { id = e.originalComponent->getComponentID(); }
            } listener;
            f.view.addMouseListener(&listener, true);
            const auto before = f.readAll();
            for (auto* child : f.panel.getChildren()) {
                if (child->getComponentID().isNotEmpty() && child->isVisible()) {
                    listener.id = {};
                    send(centre(*child), none);
                    send(centre(*child), juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier));
                    send(centre(*child), none);
                    expectEquals(listener.id, child->getComponentID());
                }
            }
            expect(f.readAll() == before);
            f.view.removeMouseListener(&listener);

            // hold to hear
            auto& hear = f.find<HoldButton>("Hold to hear");
            send(centre(hear), none);
            send(centre(hear), left);
            expectEquals(f.hears, 1);
            send(centre(hear), none);
            expectEquals(f.hear_ends, 1);

            // type a number; a window that cannot get the keyboard has nothing to type into
            auto& box = f.number("Gain");
            send(centre(box), none);
            send(centre(box), left);
            send(centre(box), none);
            if (zltest::needsKeyboard(*this, box.hasKeyboardFocus(true), "typing")) {
                expect(f.panel.isBusy());
                peer->handleKeyPress(juce::KeyPress('5', juce::ModifierKeys(), '5'));
                expectEquals(box.getText(), juce::String("5"), "the old number was selected");
                peer->handleKeyPress(juce::KeyPress(juce::KeyPress::returnKey));
                expectWithinAbsoluteError(f.edit.read(0).gain, 5.0, 1e-3);
                expect(f.panel.hasKeyboardFocus(false));
                expect(!f.panel.isBusy());
                peer->handleKeyPress(juce::KeyPress(juce::KeyPress::escapeKey));
                expect(!f.panel.isOpen());
            }
            f.view.removeFromDesktop();
        }

        // for looking at the panel; the places are those of the screenshots

        void takePictures(const juce::File& folder) {
            beginTest("Pictures");
            folder.createDirectory();
            juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypeface(
                juce::Typeface::createSystemTypefaceFor(BinaryData::InterSubsetMedium_ttf,
                                                        BinaryData::InterSubsetMedium_ttfSize));
            struct View final : juce::Component {
                Point dot;
                juce::Colour colour;
                void paint(juce::Graphics& g) override {
                    g.fillAll(look::kBackground);
                    g.setColour(look::kSoundStopped);
                    g.fillRect(getLocalBounds().withTop(getHeight() / 2));
                    g.setColour(colour);
                    g.fillEllipse(juce::Rectangle<float>(24.f, 24.f).withCentre(dot));
                }
            };
            const auto take = [&](const juce::String& name, const size_t band, const Point pointer,
                                  const std::function<void(BandEdit&)>& change, const int width = 1280,
                                  const int height = 800, const juce::String& state = {}) {
                zltest::BandFixture f;
                f.edit.create({38.0, 0.0, 1.0, Shape::kLowCut});
                f.edit.create({400.0, -9.0, .35});
                f.edit.create({2600.0, 4.0, 1.6});
                f.edit.create({6800.0, -8.0, .7});
                f.edit.setDynamic(3, true);
                f.edit.set(3, Field::kThreshold, -41.0);
                f.edit.set(3, Field::kAttack, 4.0);
                f.edit.set(3, Field::kRelease, 90.0);
                change(f.edit);
                View view;
                view.setSize(width, height);
                view.dot = pointer;
                view.colour = look::getBandColour(band);
                BandPanel panel(f.edit);
                view.addChildComponent(panel);
                panel.setScale(SoundScale(static_cast<float>(width), static_cast<float>(height)));
                panel.open(band, pointer);
                if (state.isNotEmpty()) {
                    panel.setReducedMotion(true);
                    view.addToDesktop(juce::ComponentPeer::windowIsTemporary);
                    view.setVisible(true);
                    panel.open(band, pointer);
                    for (auto* child : panel.getChildren()) {
                        if (child->getTitle() == state) {
                            child->grabKeyboardFocus();
                            panel.focusOfChildComponentChanged(juce::Component::focusChangedByTabKey);
                            if (auto* menu = dynamic_cast<juce::ComboBox*>(child)) {
                                menu->showPopup();
                            }
                        }
                    }
                }
                const auto image = view.createComponentSnapshot(view.getLocalBounds(), true, 1.f);
                juce::MemoryOutputStream png;
                expect(juce::PNGImageFormat().writeImageToStream(image, png));
                expect(folder.getChildFile(name + ".png").replaceWithData(png.getData(), png.getDataSize()));
            };
            const auto nothing = [](BandEdit&) {
            };
            take("plain", 1, {522.f, 510.f}, nothing);
            take("dynamic-flipped", 3, {1078.f, 480.f}, nothing);
            take("dynamic", 3, {500.f, 120.f}, nothing);
            take("auto", 1, {300.f, 120.f}, [](BandEdit& e) { e.setDynamic(1, true); });
            take("flipped-left", 2, {1260.f, 300.f}, nothing);
            take("flipped-up", 2, {300.f, 740.f}, nothing);
            take("cut", 0, {60.f, 394.f}, nothing);
            take("off", 1, {522.f, 510.f}, [](BandEdit& e) { e.setOn(1, false); });
            take("small", 3, {500.f, 200.f}, nothing, 600, 345);
            take("double", 1, {1044.f, 1020.f}, nothing, 2560, 1600);
            if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr) {
                take("typing", 1, {522.f, 510.f}, nothing, 1280, 800, "Type gain");
                take("focus", 1, {522.f, 510.f}, nothing, 1280, 800, "Frequency");
                take("menu", 1, {522.f, 510.f}, nothing, 1280, 800, "Shape");
            }
        }
    };

    BandPanelTest band_panel_test;
}
