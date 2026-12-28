// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "band_fixture.hpp"

#include "../source/panel/sound_view/sound_gestures.hpp"
#include "../source/panel/sound_view/sound_keys.hpp"
#include "../source/panel/sound_view/sound_look.hpp"

namespace {
    using namespace zlpanel::sound;
    using Point = juce::Point<float>;
    using Mode = SoundGestures::Mode;

    /**
     * a flat sound with real bands, and a clock that only runs in wait()
     *
     * The panel and listening are only written down here; that they really happen is tested in test_new_interface.cpp.
     */
    struct GestureFixture : zltest::BandFixture, SoundGestures::Scene {
        SoundScale scale{1280.f, 800.f};
        SoundGestures gestures{edit, *this};
        double now{1000.0}, gain_scale{1.0};
        bool can_hear{true};

        std::optional<size_t> panel;
        Point panel_at;
        bool panel_busy{false};
        int panels{0};

        int heard_band{kNoBand}, hears{0}, hear_ends{0};
        double heard_spot{0.0};
        int fulls{0};

        [[nodiscard]] float line() const { return scale.levelToY(.5f); }

        [[nodiscard]] Point dot(const size_t band) const {
            const auto v = edit.read(band);
            return {scale.freqToX(v.freq),
                    line() - scale.gainToHeight(static_cast<float>(v.gain * gain_scale))};
        }

        [[nodiscard]] Point at(const double freq, const float up = 0.f) const {
            return {scale.freqToX(freq), line() - up};
        }

        // what the user does

        void press(const Point p) { gestures.press(p, now); }

        /** time passes in small pieces, as with the real timer */
        void wait(const int milliseconds) {
            for (auto i = 0; i < milliseconds; i += 10) {
                now += 10.0;
                gestures.update(now);
            }
        }

        void click(const Point p) {
            press(p);
            wait(80);
            gestures.release(p);
        }

        void doubleClick(const Point p) {
            click(p);
            wait(100);
            click(p);
            gestures.doubleClick(p);
        }

        /** from one point to another in small moves */
        void moveTo(const Point from, const Point to) {
            for (auto i = 1; i <= 10; ++i) {
                gestures.drag(from + (to - from) * (static_cast<float>(i) * .1f));
            }
        }

        [[nodiscard]] int countBands() const {
            int count{0};
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                count += edit.read(band).exists ? 1 : 0;
            }
            return count;
        }

        int countSteps() {
            int count{0};
            while (edit.undo()) {
                ++count;
            }
            for (int i = 0; i < count; ++i) {
                edit.redo();
            }
            return count;
        }

        // SoundGestures::Scene

        const SoundScale& getScale() const override { return scale; }

        /** the dots, and a column of colour from the line to the dot */
        int findBandAt(const Point point) const override {
            if (const auto found = findDotAt(point); found != kNoBand) {
                return found;
            }
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                const auto d = dot(band);
                if (edit.read(band).exists && std::abs(point.x - d.x) < 30.f && std::abs(d.y - line()) >= 8.f
                    && point.y > std::min(d.y, line()) && point.y < std::max(d.y, line())) {
                    return static_cast<int>(band);
                }
            }
            return kNoBand;
        }

        int findDotAt(const Point point) const override {
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                if (edit.read(band).exists && dot(band).getDistanceFrom(point) < look::kDotReach * scale.getUnit()) {
                    return static_cast<int>(band);
                }
            }
            return kNoBand;
        }

        double getGainScale() const override { return gain_scale; }

        void showPanel(const size_t band, const Point point) override {
            panel = band;
            panel_at = point;
            ++panels;
        }

        void hidePanel() override { panel.reset(); }

        bool isPanelOpen() const override { return panel.has_value(); }

        bool isFarFromPanel(const Point point) const override { return point.getDistanceFrom(panel_at) > 150.f; }

        bool isPanelBusy() const override { return panel_busy; }

        bool hearBand(const size_t band) override {
            if (can_hear) {
                heard_band = static_cast<int>(band);
                ++hears;
            }
            return can_hear;
        }

        bool hearSpot(const double freq) override {
            if (can_hear) {
                hears += heard_spot > 0.0 ? 0 : 1;
                heard_spot = freq;
            }
            return can_hear;
        }

        void endHearing() override {
            heard_band = kNoBand;
            heard_spot = 0.0;
            ++hear_ends;
        }

        void sayFull() override { ++fulls; }

        [[nodiscard]] bool isHearing() const { return heard_band != kNoBand || heard_spot > 0.0; }
    };

    class SoundGesturesTest final : public juce::UnitTest {
    public:
        SoundGesturesTest() : juce::UnitTest("Sound gestures", "sound_view") {
        }

        void runTest() override {
            testHover();
            testClick();
            testDrag();
            testShelvesAndCuts();
            testPull();
            testDoubleClick();
            testHoldBand();
            testHoldSound();
            testWheel();
            testLeavingThePanel();
            testNoFreeBand();
            testCancel();
            testSizes();
            testKeys();
        }

    private:
        void testHover() {
            beginTest("Hover: moving changes nothing");
            GestureFixture f;
            f.edit.create({400.0, -9.0, .35});
            const auto before = f.readAll();
            f.gestures.move(f.at(200.0));
            f.gestures.move(f.dot(0));
            f.wait(2000);
            expect(!f.isHearing() && !f.gestures.isActive() && !f.panel);
            expect(f.gestures.getPointer() == f.dot(0));
            expectWithinAbsoluteError(f.gestures.getFreqAt(f.at(200.0)), 200.0, .1);
            f.gestures.leave();
            expect(!f.gestures.getPointer().has_value());
            // at the edge there is still a place with a name
            expectGreaterThan(f.gestures.getFreqAt({-50.f, 300.f}), 28.0);
            expectLessThan(f.gestures.getFreqAt({5000.f, 300.f}), 19000.0);
            expect(f.readAll() == before);
        }

        void testClick() {
            beginTest("Click on a dot or a colour: the panel opens at the pointer");
            GestureFixture f;
            f.edit.create({400.0, -9.0, .35});
            f.history.clear();
            zltest::HostLog host(f.processor);
            const auto before = f.readAll();
            const auto colour = f.at(400.0, -40.f);
            for (const auto p : {f.dot(0), f.dot(0).translated(15.f, 10.f), colour}) {
                f.gestures.move(p);
                f.press(p);
                expect(!f.panel, "it closes while the mouse is down");
                f.wait(100);
                f.gestures.release(p);
                expect(f.panel == std::optional<size_t>(0));
                expect(f.panel_at == p);
                expectEquals(f.gestures.getSelected(), 0);
            }

            beginTest("A hand that shakes by 3 px still clicks");
            f.press(colour);
            f.gestures.drag(colour.translated(2.f, 2.f));
            f.gestures.release(colour.translated(2.f, 2.f));
            expect(f.panel == std::optional<size_t>(0));

            beginTest("Click elsewhere: the panel closes");
            f.click(f.at(3000.0, 100.f));
            expect(!f.panel);
            f.click(f.at(3000.0, 100.f));
            expect(!f.panel);
            expect(f.readAll() == before);
            expect(host.isEmpty());
            expect(!f.edit.canUndo());
        }

        void testDrag() {
            beginTest("Drag from 4 px on: the band moves as the pointer does, from wherever it was taken");
            GestureFixture f;
            f.edit.create({400.0, -9.0, .35});
            f.history.clear();
            zltest::HostLog host(f.processor);
            const auto from = f.at(400.0, -40.f).translated(10.f, 0.f);
            f.press(from);
            f.gestures.drag(from.translated(0.f, 3.f));
            expect(host.isEmpty());
            expect(f.gestures.getMode() == Mode::kPressedBand);
            f.gestures.drag(from.translated(0.f, 5.f));
            expect(f.gestures.getMode() == Mode::kDragging);
            expectEquals(f.gestures.getHeldBand(), 0);
            expectWithinAbsoluteError(f.edit.read(0).gain, -9.0 - 5.0 / 11.0, .051);
            expectWithinAbsoluteError(f.edit.read(0).freq, 400.0, .06, "no jump to the pointer");
            f.moveTo(from.translated(0.f, 5.f), from.translated(100.f, -55.f));
            expectWithinAbsoluteError(f.edit.read(0).gain, -4.0, .051);
            expectWithinAbsoluteError(f.scale.freqToX(f.edit.read(0).freq), f.scale.freqToX(400.0) + 100.f, .2f);
            f.gestures.release(from.translated(100.f, -55.f));

            beginTest("Letting go opens the panel there; the drag is one step and one gesture for each parameter");
            expect(f.panel == std::optional<size_t>(0));
            expect(f.panel_at == from.translated(100.f, -55.f));
            expect(!f.gestures.isActive() && !f.edit.isDragging());
            expectEquals(host.get(BandPara::kGain).begins, 1);
            expectEquals(host.get(BandPara::kGain).ends, 1);
            expectEquals(host.get(BandPara::kFreq).begins, 1);
            expectEquals(host.get(BandPara::kFreq).ends, 1);
            expect(host.isBalanced());
            expectEquals(f.countSteps(), 1);
            f.edit.undo();
            expectWithinAbsoluteError(f.edit.read(0).gain, -9.0, 1e-3);
            expectWithinAbsoluteError(f.edit.read(0).freq, 400.0, .06);

            beginTest("Back to where it was taken is exactly the old value, and no step");
            const auto before = f.readAll();
            f.history.clear();
            f.press(f.dot(0));
            f.moveTo(f.dot(0), f.dot(0).translated(80.f, 40.f));
            f.gestures.drag(f.at(400.0, -99.f));
            f.gestures.release(f.at(400.0, -99.f));
            expect(f.readAll() == before);
            expect(!f.edit.canUndo());

            beginTest("A drag stops at the ends of the ranges");
            f.press(f.dot(0));
            f.gestures.drag({5000.f, -3000.f});
            expectWithinAbsoluteError(f.edit.read(0).gain, 24.0, 1e-3);
            expectWithinAbsoluteError(f.edit.read(0).freq, 19000.0, 1.0);
            f.gestures.drag({-5000.f, 3000.f});
            expectWithinAbsoluteError(f.edit.read(0).gain, -24.0, 1e-3);
            expectWithinAbsoluteError(f.edit.read(0).freq, 28.0, .1);
            f.gestures.release({-5000.f, 3000.f});

            beginTest("The gain follows the picture when all gains are scaled");
            GestureFixture half;
            half.edit.create({400.0, -8.0, .35});
            half.gain_scale = .5;
            const auto start = half.dot(0);
            half.press(start);
            half.moveTo(start, start.translated(0.f, 22.f));
            half.gestures.release(start);
            expectWithinAbsoluteError(half.edit.read(0).gain, -12.0, .051);

            beginTest("A dynamic band moves in what it does when too loud");
            GestureFixture d;
            d.edit.create({6800.0, -8.0, .7});
            d.edit.setDynamic(0, true);
            const auto p = d.dot(0);
            d.press(p);
            d.moveTo(p, p.translated(0.f, -33.f));
            d.gestures.release(p);
            expectWithinAbsoluteError(d.get(BandPara::kTargetGain), -5.0, .051);
            expectWithinAbsoluteError(d.get(BandPara::kGain), 0.0, 1e-3);
        }

        void testShelvesAndCuts() {
            beginTest("Shelves move twice as far in gain, because their line rises only half of it at the dot");
            for (const auto shape : {Shape::kLowShelf, Shape::kHighShelf}) {
                GestureFixture f;
                f.edit.create({1000.0, 2.0, .9, shape});
                const auto p = f.dot(0);
                f.press(p);
                f.moveTo(p, p.translated(0.f, -22.f));
                f.gestures.release(p);
                expectWithinAbsoluteError(f.edit.read(0).gain, 6.0, .051);
            }

            beginTest("Cuts only move sideways");
            GestureFixture f;
            f.edit.create({38.0, 0.0, 1.0, Shape::kLowCut});
            const auto gain = f.get(BandPara::kGain);
            const auto p = f.dot(0);
            f.press(p);
            f.moveTo(p, f.at(100.0, 80.f));
            f.gestures.release(f.at(100.0, 80.f));
            expectWithinAbsoluteError(f.edit.read(0).freq, 100.0, .2);
            expect(juce::exactlyEqual(f.get(BandPara::kGain), gain));
        }

        void testPull() {
            beginTest("Pull empty sound up by 8 px: a band of .9 octaves, which then follows the pointer");
            GestureFixture f;
            zltest::HostLog host(f.processor);
            const auto from = f.at(240.0, 20.f);
            f.press(from);
            f.gestures.drag(from.translated(60.f, -7.f));
            expect(host.isEmpty() && f.countBands() == 0, "sideways or too little is nothing");
            f.gestures.drag(from.translated(60.f, -9.f));
            expectEquals(f.countBands(), 1);
            const auto freq = f.edit.read(0).freq;
            expectWithinAbsoluteError(f.scale.freqToX(freq), from.x + 60.f, .2f, "where the pointer is now");
            expectWithinAbsoluteError(f.edit.read(0).gain, 9.0 / 11.0, .051);
            expectWithinAbsoluteError(f.edit.read(0).getWidth(), .9, .005);
            expect(f.edit.read(0).getShape() == Shape::kBell);
            f.moveTo(from.translated(60.f, -9.f), from.translated(120.f, -66.f));
            expectWithinAbsoluteError(f.edit.read(0).gain, 6.0, .051);
            expectWithinAbsoluteError(f.scale.freqToX(f.edit.read(0).freq), from.x + 120.f, .2f);
            f.gestures.release(from.translated(120.f, -66.f));
            expect(f.panel == std::optional<size_t>(0));
            expect(host.isBalanced());
            expectEquals(host.get(BandPara::kGain).begins, 1);
            expectEquals(host.get(BandPara::kFreq).begins, 1);
            expectEquals(f.countSteps(), 1);
            f.edit.undo();
            expectEquals(f.countBands(), 0);
            expect(f.gestures.isUsed());

            beginTest("Push it down");
            GestureFixture down;
            const auto p = down.at(3000.0, 50.f);
            down.press(p);
            down.moveTo(p, p.translated(0.f, 55.f));
            down.gestures.release(p.translated(0.f, 55.f));
            expectWithinAbsoluteError(down.edit.read(0).gain, -5.0, .051);

            beginTest("The pull has begun, so holding still afterwards is not listening");
            GestureFixture still;
            still.press(p);
            still.moveTo(p, p.translated(0.f, 30.f));
            still.wait(2000);
            expect(!still.isHearing() && still.hears == 0);
            still.gestures.release(p);
        }

        void testDoubleClick() {
            beginTest("Double-click on empty sound: a band without a change");
            GestureFixture f;
            const auto p = f.at(1500.0, 100.f);
            f.doubleClick(p);
            expectEquals(f.countBands(), 1);
            expectWithinAbsoluteError(f.edit.read(0).freq, 1500.0, 1.0);
            expectWithinAbsoluteError(f.edit.read(0).gain, 0.0, 1e-3);
            expect(f.panel == std::optional<size_t>(0) && f.panel_at == p);
            expectEquals(f.countSteps(), 1);

            beginTest("In a colour too, but not on a dot");
            f.edit.set(0, Field::kGain, 9.0);
            f.doubleClick(f.at(1500.0, 40.f));
            expectEquals(f.countBands(), 2);
            expect(f.panel == std::optional<size_t>(1));
            f.doubleClick(f.dot(0));
            expectEquals(f.countBands(), 2);
            expect(f.panel == std::optional<size_t>(0));

            beginTest("Not after a drag or listening");
            const auto low = f.at(100.0, 100.f);
            f.click(low);
            f.press(low);
            f.moveTo(low, low.translated(0.f, -40.f));
            f.gestures.release(low);
            f.gestures.doubleClick(low);
            expectEquals(f.countBands(), 3);
            const auto high = f.at(9000.0, 200.f);
            f.press(high);
            f.wait(500);
            f.gestures.release(high);
            f.gestures.doubleClick(high);
            expectEquals(f.countBands(), 3);
        }

        void testHoldBand() {
            beginTest("Hold still on a band for 380 ms: hear it");
            GestureFixture f;
            f.edit.create({400.0, -9.0, .35});
            const auto before = f.readAll();
            f.press(f.dot(0));
            f.wait(370);
            expect(!f.isHearing());
            f.wait(10);
            expectEquals(f.heard_band, 0);
            expect(f.gestures.isHearing());
            f.wait(3000);
            expectEquals(f.hears, 1);
            f.gestures.release(f.dot(0));
            expect(!f.isHearing() && f.hear_ends == 1);
            expect(f.panel.has_value(), "as after a click");
            expect(f.readAll() == before);

            beginTest("Moving on ends it and drags the band");
            f.press(f.dot(0));
            f.wait(500);
            expect(f.isHearing());
            const auto p = f.dot(0);
            f.gestures.drag(p.translated(0.f, 3.f));
            expect(f.isHearing());
            f.gestures.drag(p.translated(0.f, 11.f));
            expect(!f.isHearing());
            expectWithinAbsoluteError(f.edit.read(0).gain, -10.0, .051);
            f.wait(1000);
            expect(!f.isHearing());
            f.gestures.release(p);
        }

        void testHoldSound() {
            beginTest("Hold still on empty sound for 280 ms: hear the spot");
            GestureFixture f;
            const auto before = f.readAll();
            const auto p = f.at(240.0, 100.f);
            f.press(p);
            f.wait(270);
            expect(!f.isHearing());
            f.wait(10);
            expectWithinAbsoluteError(f.heard_spot, 240.0, .5);
            expect(f.gestures.getMode() == Mode::kHearingSpot);

            beginTest("Sideways sweeps, also with 15 px up and down");
            f.gestures.drag(f.at(1000.0, 115.f));
            expectWithinAbsoluteError(f.heard_spot, 1000.0, 2.0);
            f.gestures.drag(f.at(80.0, 85.f));
            expectWithinAbsoluteError(f.heard_spot, 80.0, .5);
            expectEquals(f.hears, 1);
            f.gestures.release(f.at(80.0, 85.f));
            expect(!f.isHearing() && f.hear_ends == 1);
            expect(!f.panel);
            expect(f.readAll() == before);

            beginTest("16 px up or down leaves listening and makes a band there");
            f.press(p);
            f.wait(300);
            f.gestures.drag(f.at(500.0, 100.f));
            expect(f.isHearing());
            f.gestures.drag(f.at(500.0, 122.f));
            expect(!f.isHearing());
            expectEquals(f.countBands(), 1);
            expectWithinAbsoluteError(f.edit.read(0).freq, 500.0, 1.0);
            expectWithinAbsoluteError(f.edit.read(0).gain, 2.0, .051);
            f.wait(1000);
            expect(!f.isHearing());
            f.gestures.release(f.at(500.0, 122.f));
            expect(f.panel.has_value());

            beginTest("When nothing can be heard now, holding still does nothing, and pulling still works");
            GestureFixture g;
            g.can_hear = false;
            g.press(p);
            g.wait(1000);
            expect(!g.gestures.isHearing() && g.hear_ends == 0);
            // not even if it would work a moment later
            g.can_hear = true;
            g.wait(1000);
            expect(!g.gestures.isHearing());
            g.gestures.drag(p.translated(0.f, -11.f));
            expectEquals(g.countBands(), 1);
            g.gestures.release(p);
        }

        void testWheel() {
            beginTest("The wheel changes the width while the panel is open, and a run is one step");
            GestureFixture f;
            f.edit.create({400.0, -9.0, 1.0});
            f.history.clear();
            zltest::HostLog host(f.processor);
            expect(!f.gestures.wheel(.2));
            expect(host.isEmpty());
            f.click(f.dot(0));
            expect(f.gestures.wheel(-.2));
            // a notch of a browser's wheel is about 100 px, and the mock multiplies with exp(.0015 * 100)
            expectWithinAbsoluteError(f.edit.read(0).getWidth(), std::exp(.15), .02);
            for (int i = 0; i < 6; ++i) {
                f.gestures.wheel(.2);
            }
            expectWithinAbsoluteError(f.edit.read(0).getWidth(), std::exp(-.75), .02);
            f.edit.finishRun();
            expectEquals(host.get(BandPara::kQ).begins, 1);
            expect(host.isBalanced());
            expectEquals(f.countSteps(), 1);
            for (int i = 0; i < 100; ++i) {
                f.gestures.wheel(1.0);
            }
            expectWithinAbsoluteError(f.edit.read(0).getWidth(), .1, .001);

            beginTest("A shelf has no width");
            f.edit.setShape(0, Shape::kLowShelf);
            expect(!f.gestures.wheel(.2));
        }

        void testLeavingThePanel() {
            beginTest("The panel closes when the pointer goes far away, but not while it is used");
            GestureFixture f;
            f.edit.create({400.0, -9.0, 1.0});
            f.click(f.dot(0));
            f.gestures.move(f.dot(0).translated(140.f, 0.f));
            expect(f.panel.has_value());
            f.panel_busy = true;
            f.gestures.move(f.dot(0).translated(300.f, 0.f));
            expect(f.panel.has_value());
            f.panel_busy = false;
            f.gestures.move(f.dot(0).translated(300.f, 0.f));
            expect(!f.panel);

            beginTest("A panel that opened elsewhere waits until the pointer has been near");
            const Point top(640.f, 60.f), place(700.f, 330.f);
            f.gestures.move(top);
            expect(f.gestures.addBand(1000.0, place));
            expectWithinAbsoluteError(f.edit.read(1).freq, 1000.0, .5);
            f.gestures.move(top.translated(0.f, 20.f));
            expect(f.panel == std::optional<size_t>(1));
            f.gestures.move(place.translated(20.f, 0.f));
            f.gestures.move(top);
            expect(!f.panel);
        }

        void testNoFreeBand() {
            beginTest("When all bands are in use, nothing is made, and nothing breaks");
            GestureFixture f;
            for (size_t i = 0; i < zlp::kBandNum; ++i) {
                f.edit.create({100.0});
            }
            f.history.clear();
            const auto before = f.readAll();
            zltest::HostLog host(f.processor);
            const auto p = f.at(3000.0, 100.f);
            f.press(p);
            expect(!f.gestures.isFull());
            f.moveTo(p, p.translated(0.f, -200.f));
            expect(f.gestures.isFull() && f.fulls > 0, "the reason is shown");
            f.wait(1000);
            expect(!f.isHearing(), "it was a pull");
            f.gestures.release(p.translated(0.f, -200.f));
            expect(!f.gestures.isFull());
            const auto fulls = f.fulls;
            f.doubleClick(p);
            expectEquals(f.fulls, fulls + 1);
            expect(!f.gestures.addBand(1000.0, p));
            expect(!f.panel);
            f.press(p);
            f.wait(300);
            f.gestures.drag(f.at(5000.0, 200.f));
            expectWithinAbsoluteError(f.heard_spot, 5000.0, 10.0, "one still sweeps");
            f.gestures.release(p);
            expect(!f.isHearing());
            expect(f.readAll() == before);
            expect(host.isEmpty() && !f.edit.canUndo());
        }

        void testCancel() {
            beginTest("Everything ends when it is cancelled, without a panel");
            GestureFixture f;
            f.edit.create({400.0, -9.0, 1.0});
            f.history.clear();
            zltest::HostLog host(f.processor);
            expect(!f.gestures.cancel());
            f.press(f.at(3000.0, 100.f));
            f.wait(300);
            expect(f.gestures.cancel());
            expect(!f.isHearing() && f.hear_ends == 1);
            // the mouse is still down, but this is over
            f.gestures.drag(f.at(200.0, 300.f));
            f.wait(1000);
            expect(!f.isHearing() && f.countBands() == 1);
            f.gestures.release(f.at(200.0, 300.f));
            f.gestures.doubleClick(f.at(200.0, 300.f));
            expect(!f.panel && f.countBands() == 1);

            f.press(f.dot(0));
            f.moveTo(f.dot(0), f.dot(0).translated(0.f, -22.f));
            expect(f.edit.isDragging());
            f.gestures.cancel();
            expect(!f.edit.isDragging() && host.isBalanced() && !f.panel);
            expectEquals(f.countSteps(), 1);

            beginTest("A press after a release that never came");
            f.press(f.at(3000.0, 100.f));
            f.wait(300);
            f.press(f.dot(0));
            expect(!f.isHearing());
            f.gestures.release(f.dot(0));

            beginTest("The band is taken away while it is held");
            f.press(f.dot(0));
            f.wait(400);
            expect(f.isHearing());
            f.automate(BandPara::kFilterStatus, zlp::kOff);
            f.wait(10);
            expect(!f.isHearing() && !f.gestures.isActive());
            f.automate(BandPara::kFilterStatus, zlp::kOn);
            const auto p = f.dot(0);
            f.press(p);
            f.gestures.drag(p.translated(0.f, 20.f));
            f.automate(BandPara::kFilterStatus, zlp::kOff);
            f.gestures.drag(p.translated(0.f, 40.f));
            expect(!f.gestures.isActive() && !f.edit.isDragging());
            f.gestures.release(p);
            expect(!f.panel);

            beginTest("It can be destroyed at any moment");
            GestureFixture g;
            g.edit.create({400.0, -9.0, 1.0});
            {
                SoundGestures gestures(g.edit, g);
                gestures.press(g.dot(0), 0.0);
                gestures.drag(g.dot(0).translated(30.f, 0.f));
                expect(g.edit.isDragging());
            }
            expect(!g.edit.isDragging());
        }

        void testSizes() {
            beginTest("At another size the distances are scaled, and a dB is as high as it is drawn");
            GestureFixture f;
            f.scale = SoundScale(2560.f, 1600.f);
            f.edit.create({400.0, -9.0, 1.0});
            const auto p = f.dot(0);
            f.press(p);
            f.gestures.drag(p.translated(0.f, 7.f));
            expect(f.gestures.getMode() == Mode::kPressedBand);
            f.gestures.drag(p.translated(0.f, 44.f));
            expectWithinAbsoluteError(f.edit.read(0).gain, -11.0, .051);
            f.gestures.release(p);
        }

        void testKeys() {
            beginTest("Keys");
            using Kind = KeyCommand::Kind;
            using juce::KeyPress;
            using juce::ModifierKeys;
            const auto get = [](const int code, const int mods = 0, const juce::juce_wchar text = 0) {
                return getKeyCommand(KeyPress(code, ModifierKeys(mods), text));
            };
            const auto is = [&](const std::optional<KeyCommand>& command, const Kind kind) {
                return command && command->kind == kind;
            };
            expect(is(get('o', 0, 'o'), Kind::kOriginal));
            // with Caps Lock
            expect(is(get('O', 0, 'O'), Kind::kOriginal));
            expect(is(get('n', 0, 'n'), Kind::kAddBand));
            expect(is(get('b', 0, 'b'), Kind::kOnOff));
            expect(is(get('d', 0, 'd'), Kind::kDynamic));
            expect(is(get('s', 0, 's'), Kind::kHear));
            expect(is(get(KeyPress::deleteKey), Kind::kDelete));
            expect(is(get(KeyPress::escapeKey), Kind::kClose));
            for (const auto& [text, shape] : {std::pair{'1', Shape::kBell}, {'2', Shape::kLowShelf},
                                              {'3', Shape::kHighShelf}, {'4', Shape::kLowCut},
                                              {'5', Shape::kHighCut}}) {
                const auto command = get(text, 0, static_cast<juce::juce_wchar>(text));
                expect(is(command, Kind::kShape) && command->shape == shape);
            }
            const auto cmd = static_cast<int>(ModifierKeys::commandModifier);
            const auto shift = static_cast<int>(ModifierKeys::shiftModifier);
            expect(is(get('z', cmd), Kind::kUndo));
            expect(is(get('Z', cmd), Kind::kUndo));
            expect(is(get('z', cmd | shift), Kind::kRedo));
            expect(is(get('y', cmd), Kind::kRedo));

            beginTest("All other keys belong to the host");
            const auto alt = static_cast<int>(ModifierKeys::altModifier);
            expect(!get(KeyPress::spaceKey, 0, ' '));
            for (const auto code : {KeyPress::returnKey, KeyPress::tabKey, KeyPress::leftKey, KeyPress::upKey,
                                    KeyPress::backspaceKey, KeyPress::F1Key, KeyPress::homeKey}) {
                expect(!get(code));
            }
            for (const auto letter : {'a', 'm', 'p', 'r', 'x', '6', '0', '+'}) {
                expect(!get(letter, 0, static_cast<juce::juce_wchar>(letter)));
            }
            for (const auto mods : {cmd, alt, shift, cmd | alt}) {
                expect(!get('s', mods, 's') && !get('o', mods, 'o') && !get('d', mods, 'd'));
            }
            expect(!get('z', cmd | alt));
        }
    };

    SoundGesturesTest sound_gestures_test;
}
