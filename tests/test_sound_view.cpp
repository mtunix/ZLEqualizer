// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "sound_rig.hpp"

#include "panel/sound_view/sound_view.hpp"

namespace {
    using namespace zlpanel::sound;
    using zltest::RigBand;
    using zltest::SoundRig;

    juce::Image takePicture(SoundView& view) {
        juce::Image image(juce::Image::ARGB, view.getWidth(), view.getHeight(), true, juce::SoftwareImageType());
        juce::Graphics g(image);
        view.paintEntireComponent(g, true);
        return image;
    }

    juce::Colour getPixel(const juce::Image& image, const float x, const float y) {
        return image.getPixelAt(static_cast<int>(x), static_cast<int>(y));
    }

    int getDifference(const juce::Colour a, const juce::Colour b) {
        return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                         std::abs(a.getBlue() - b.getBlue())});
    }

    class SoundViewTest final : public juce::UnitTest {
    public:
        SoundViewTest() : juce::UnitTest("Sound view", "sound_view") {
        }

        void runTest() override {
            testFont();
            testPlaces();
            testPainting();
            testState();
            testLabels();
            testLabelPlaces();
            testTagPlace();
            testHint();
        }

    private:
        /** the mock's start state on the flat line, which is what a new instance shows */
        struct Screen {
            std::unique_ptr<SoundRig> rig{std::make_unique<SoundRig>()};
            SoundView view{rig->model};

            explicit Screen(const std::vector<RigBand>& bands = zltest::getStartBands(),
                            const int width = 1280, const int height = 800) {
                view.setSize(width, height);
                rig->setBands(bands);
                rig->model.update(1.0);
                view.refresh();
            }
        };

        void testFont() {
            beginTest("Text has a width, also with a minus sign, which the font does not have");
            const juce::SharedResourcePointer<SoundFont> font;
            const auto minus = juce::String::charToString(static_cast<juce::juce_wchar>(0x2212));
            const auto plain = font->getLine("9 dB", 15.f, SoundFont::Weight::kSemiBold);
            const auto negative = font->getLine(minus + "9 dB", 15.f, SoundFont::Weight::kSemiBold);
            expectWithinAbsoluteError(plain.width, 34.f, 6.f);
            expectWithinAbsoluteError(negative.width - plain.width, 9.f, 1.5f);
            expectWithinAbsoluteError(plain.path.getBounds().getCentreY(), 0.f, 1.f);
            expect(font->getLine({}, 15.f, SoundFont::Weight::kRegular).path.isEmpty());
        }

        void testPlaces() {
            beginTest("Dots are on the after line, at the frequency of their band");
            Screen screen;
            const auto& view = screen.view;
            const auto& scale = view.getScale();
            const auto bands = zltest::getStartBands();
            for (size_t band = 0; band < bands.size(); ++band) {
                const auto& dot = view.getDots()[band];
                expect(dot.exists);
                expectWithinAbsoluteError(dot.x, scale.freqToX(bands[band].freq), .01f);
                const auto after = SoundScale::valueAtFreq(view.getFrame().after, bands[band].freq);
                expectWithinAbsoluteError(dot.y, scale.levelToY(after), .5f);
            }
            expect(!view.getDots()[4].exists);
            expectWithinAbsoluteError(view.getDots()[1].y, scale.levelToY(.5f) + 99.f, 1.5f);

            beginTest("The band under a point: dots, colours, empty sound");
            const auto line = scale.levelToY(.5f);
            for (size_t band = 0; band < bands.size(); ++band) {
                const auto& dot = view.getDots()[band];
                expectEquals(view.findBandAt({dot.x, dot.y}), static_cast<int>(band));
                expectEquals(view.findDotAt({dot.x + 21.f, dot.y}), static_cast<int>(band));
                expectEquals(view.findDotAt({dot.x, dot.y + 23.f}), kNoBand);
            }
            expectEquals(view.findBandAt({scale.freqToX(400.0), line + 30.f}), 1);
            expectEquals(view.findBandAt({scale.freqToX(2000.0), line - 10.f}), 2);
            expectEquals(view.findBandAt({scale.freqToX(6800.0), line + 20.f}), 3);
            expectEquals(view.findBandAt({scale.freqToX(29.0), line + 20.f}), 0);
            expectEquals(view.findBandAt({scale.freqToX(400.0), line - 30.f}), kNoBand);
            expectEquals(view.findBandAt({scale.freqToX(150.0), line}), kNoBand);

            beginTest("A new size needs no new frame, and everything keeps its place in it");
            const auto* frame = &view.getFrame();
            const auto dots = view.getDots();
            const auto before = frame->before, after = frame->after;
            screen.view.setSize(2560, 1600);
            expect(&view.getFrame() == frame && frame->before == before && frame->after == after);
            for (size_t band = 0; band < bands.size(); ++band) {
                expectWithinAbsoluteError(view.getDots()[band].x, 2.f * dots[band].x, .01f);
                expectWithinAbsoluteError(view.getDots()[band].y, 2.f * dots[band].y, .01f);
                expectEquals(view.findBandAt({2.f * dots[band].x, 2.f * dots[band].y}), static_cast<int>(band));
            }
            expect(!screen.view.refresh());

            beginTest("Bands outside of the picture have a dot that can be reached");
            const Screen wide({{zldsp::filter::kHighPass, 15.f}, {zldsp::filter::kLowPass, 21000.f}});
            expectWithinAbsoluteError(wide.view.getDots()[0].x, 8.f, .01f);
            expectWithinAbsoluteError(wide.view.getDots()[1].x, 1272.f, .01f);
        }

        void testPainting() {
            beginTest("Background, sound, lines and colours");
            Screen screen;
            const auto& scale = screen.view.getScale();
            const auto line = scale.levelToY(.5f);
            const auto picture = takePicture(screen.view);
            expect(getPixel(picture, 640.f, 200.f) == look::kBackground);
            expect(getPixel(picture, 640.f, 790.f) == look::kBackground);
            expect(getPixel(picture, 640.f, 700.f) == look::kSoundStopped);
            // where nothing changes the white line hides the dashes
            expect(getPixel(picture, scale.freqToX(150.0), line) == look::kAfterLine);
            const auto x = scale.freqToX(2000.0);
            const auto change = screen.view.getFrame().change[scale.xToColumn(x)];
            const auto added = getPixel(picture, x, line - scale.gainToHeight(change) * .5f);
            expectLessThan(getDifference(added, look::kSoundStopped.overlaidWith(
                look::getBandColour(2).withAlpha(look::kAddedAlpha))), 4);

            beginTest("Cuts are striped at 45 degrees, 8 px apart");
            const auto cut_x = scale.freqToX(6800.0) + 20.f, cut_y = line + 30.f;
            std::vector<int> brightness;
            for (auto i = 0; i < 16; ++i) {
                brightness.push_back(getPixel(picture, cut_x + static_cast<float>(i), cut_y).getRed());
            }
            const auto [dark, bright] = std::minmax_element(brightness.begin(), brightness.end());
            expectGreaterThan(*bright - *dark, 40);
            for (size_t i = 0; i < 8; ++i) {
                expectWithinAbsoluteError(brightness[i], brightness[i + 8], 6);
                const auto up = getPixel(picture, cut_x + static_cast<float>(i) + 5.f, cut_y - 5.f).getRed();
                expectWithinAbsoluteError(brightness[i], static_cast<int>(up), 6);
            }

            beginTest("Original shows no change, only faint dots");
            screen.rig->set(zlp::PBypass::kID, 1.f);
            screen.rig->wait(1.0);
            // wait() has pulled the frame already
            screen.view.resized();
            const auto original = takePicture(screen.view);
            expect(getPixel(original, x, line - 20.f) == look::kBackground);
            expect(getPixel(original, cut_x, line + 20.f) == look::kSoundStopped);
            const auto& dot = screen.view.getDots()[1];
            expectLessThan(getDifference(getPixel(original, dot.x, dot.y), look::kSoundStopped.overlaidWith(
                look::getBandColour(1).withAlpha(look::kDotOriginalAlpha))), 4);

            beginTest("While playing the sound of this moment is lighter than the rest");
            Screen playing({});
            playing.rig->play(playing.rig->makeNoise(1.0, .1f));
            playing.view.resized();
            const auto moment = takePicture(playing.view);
            expect(getPixel(moment, 900.f, 755.f) == look::kSoundNow);
        }

        void testState() {
            Screen screen;
            auto& view = screen.view;
            const auto line = view.getScale().levelToY(.5f);
            const auto x = view.getScale().freqToX(2000.0);

            beginTest("The band under the pointer is stronger");
            const auto normal = getPixel(takePicture(view), x, line - 12.f);
            ViewState state;
            state.lit = 2;
            view.setState(state);
            const auto lit = getPixel(takePicture(view), x, line - 12.f);
            expectGreaterThan(static_cast<int>(lit.getBlue()), normal.getBlue() + 20);

            beginTest("The selected band has a large dot with a white ring");
            state.selected = 2;
            view.setState(state);
            const auto dot = view.getDots()[2];
            expect(getPixel(takePicture(view), dot.x + 12.f, dot.y) == look::kFocus);

            beginTest("The tag is beside the pointer and stays inside");
            state.tag = "Harsh: 4.0 dB louder at 2.6 kHz";
            state.pointer = {600.f, 600.f};
            view.setState(state);
            expect(getPixel(takePicture(view), 621.f, 576.f) == look::kButton);
            state.pointer = {1275.f, 60.f};
            state.tag_light = true;
            view.setState(state);
            expect(getPixel(takePicture(view), 1266.f, 74.f) == look::kButtonPressed);

            beginTest("Listening makes the sound glow around the place");
            state.tag = {};
            state.listening = 150.0;
            view.setState(state);
            const auto glowing = takePicture(view);
            const auto place = view.getScale().freqToX(150.0);
            expectLessThan(getDifference(getPixel(glowing, place, 700.f), look::kSoundStopped.overlaidWith(
                look::kListen.withAlpha(look::kListenAlpha))), 6);
            expect(getPixel(glowing, place + 75.f, 700.f) == look::kSoundStopped);

            beginTest("Held is passed on");
            view.setHeld(true);
            expect(screen.rig->model.isHeld());
            view.setHeld(false);
            expect(!screen.rig->model.isHeld());
        }

        /** how many pixels in a rectangle have nearly this colour */
        static int count(const juce::Image& picture, const juce::Rectangle<float> area, const juce::Colour colour) {
            auto result = 0;
            const auto bound = area.toNearestInt().getIntersection(picture.getBounds());
            for (auto y = bound.getY(); y < bound.getBottom(); ++y) {
                for (auto x = bound.getX(); x < bound.getRight(); ++x) {
                    result += getDifference(picture.getPixelAt(x, y), colour) < 12 ? 1 : 0;
                }
            }
            return result;
        }

        void testLabels() {
            beginTest("A label is above a boost and below a cut");
            Screen screen;
            const auto colour = look::getBandColour(2);
            const auto dot = screen.view.getDots()[2];
            const auto above = juce::Rectangle<float>(70.f, 36.f).withCentre({dot.x, dot.y - 34.f});
            const auto below = juce::Rectangle<float>(70.f, 36.f).withCentre({dot.x, dot.y + 34.f});
            const auto picture = takePicture(screen.view);
            expectGreaterThan(count(picture, above, colour), 40);
            expectEquals(count(picture, below, colour), 0);

            beginTest("On a display with two pixels for one the label has all of them");
            juce::Image fine(juce::Image::ARGB, 2560, 1600, true, juce::SoftwareImageType());
            {
                juce::Graphics g(fine);
                g.addTransform(juce::AffineTransform::scale(2.f));
                screen.view.paintEntireComponent(g, true);
            }
            expectGreaterThan(count(fine, above * 2.f, colour), 3 * count(picture, above, colour));

            beginTest("The label of a dragged band is not shown");
            ViewState state;
            state.dragged = 2;
            screen.view.setState(state);
            expectEquals(count(takePicture(screen.view), above, colour), 0);

            beginTest("The label of the selected band moves to the side of the panel");
            state = {};
            state.selected = 2;
            state.covered = {dot.x - 20.f, dot.y - 120.f, 316.f, 226.f};
            screen.view.setState(state);
            const auto aside = juce::Rectangle<float>(90.f, 36.f).withCentre({dot.x - 20.f - 43.f, dot.y - 34.f});
            expectGreaterThan(count(takePicture(screen.view), aside, colour), 40);

            beginTest("Labels of bands at the same place are one below the other");
            Screen crowded({{zldsp::filter::kPeak, 1000.f, -6.f, 1.f}, {zldsp::filter::kPeak, 1010.f, -6.f, 1.f}});
            auto& view = crowded.view;
            const auto both = takePicture(view);
            const auto first = view.getDots()[0];
            const auto place = juce::Rectangle<float>(100.f, 36.f).withCentre({first.x, first.y + 34.f});
            expectGreaterThan(count(both, place, look::getBandColour(0)), 40);
            expectGreaterThan(count(both, place.translated(0.f, 40.f), look::getBandColour(1)), 40);
        }

        /** every band that is on has a label that can be read */
        void expectLabels(const Screen& screen, const juce::String& what, const bool alone = true) {
            const auto& view = screen.view;
            const auto& scale = view.getScale();
            const auto text = std::max(scale.getUnit(), look::kTextMinUnit);
            const auto area = juce::Rectangle<float>::leftTopRightBottom(
                0.f, scale.getPlotTop(), scale.getWidth(), scale.getBaseline());
            for (size_t band = 0; band < kMaxBands; ++band) {
                const auto& info = view.getFrame().bands[band];
                if (!info.exists || !info.on) {
                    expect(view.getLabelBox(band).isEmpty(), what);
                    continue;
                }
                const auto box = view.getLabelBox(band);
                const auto name = what + ", band " + juce::String(static_cast<int>(band)) + " at " + box.toString();
                expect(box.getHeight() >= 36.f * text && box.getWidth() >= 70.f * text, name);
                // the space beside the text may be outside
                expect(area.contains(box.reduced(.5f * look::kLabelSpace * text, 0.f)), name);
                expect(!box.intersects(view.getLegendBox()) && !box.intersects(view.getHelpBox()), name);
                expect(!box.intersects(view.getState().covered), name);
                const auto& dot = view.getDots()[band];
                expectLessThan(box.getConstrainedPoint({dot.x, dot.y}).getDistanceFrom({dot.x, dot.y}),
                               // a small window may be full with the panel
                               (scale.getHeight() < 400.f ? 300.f : 150.f) * text, name);
                if (alone) {
                    const auto radius = look::kDotRadius * scale.getUnit();
                    expect(!box.intersects(juce::Rectangle<float>(2.f * radius, 2.f * radius)
                                               .withCentre({dot.x, dot.y})), name);
                }
                for (size_t other = 0; other < band; ++other) {
                    expect(!box.intersects(view.getLabelBox(other)), name);
                }
            }
        }

        void testLabelPlaces() {
            using namespace zldsp::filter;
            for (const auto& [width, height] : {std::pair{1280, 800}, {1000, 625}, {600, 345}, {2560, 1600}}) {
                const auto size = juce::String(width) + "x" + juce::String(height);

                beginTest("A label stays in the picture and off all other text, at " + size);
                for (const auto freq : {28.f, 45.f, 90.f, 300.f, 1000.f, 4000.f, 11000.f, 19000.f}) {
                    for (const auto gain : {-24.f, -12.f, -6.f, 3.f, 12.f, 20.f, 24.f}) {
                        const auto what = size + ", " + juce::String(freq) + " Hz, " + juce::String(gain) + " dB";
                        expectLabels(Screen({{kPeak, freq, gain, 1.f}}, width, height), what);
                        // both together are over the top or below the bottom
                        expectLabels(Screen({{kPeak, freq, gain, 1.f}, {kPeak, freq, gain, 1.f}}, width, height),
                                     what + " twice", false);
                    }
                }

                beginTest("Also beside the open panel, at " + size);
                for (const auto freq : {28.f, 60.f, 400.f, 9000.f, 19000.f}) {
                    for (const auto gain : {-20.f, 6.f, 22.f}) {
                        for (const auto left : {false, true}) {
                            Screen screen({{kPeak, freq, gain, 1.f}}, width, height);
                            const auto dot = screen.view.getDots()[0];
                            const auto unit = std::max(screen.view.getScale().getUnit(), .75f);
                            ViewState state;
                            state.selected = 0;
                            state.covered = juce::Rectangle<float>(316.f * unit, 226.f * unit).withPosition(
                                left ? dot.x - 340.f * unit : dot.x + 24.f * unit, dot.y - 28.f * unit);
                            if (state.covered.getX() < 0.f
                                || state.covered.getRight() > screen.view.getScale().getWidth()) {
                                continue;
                            }
                            state.covered = state.covered.constrainedWithin(
                                screen.view.getLocalBounds().toFloat().withTrimmedTop(56.f * unit));
                            screen.view.setState(state);
                            expectLabels(screen, size + ", panel, " + juce::String(freq) + " Hz, "
                                             + juce::String(gain) + " dB");
                        }
                    }
                }
            }

            beginTest("Bands without a change use both sides");
            {
                const Screen flat({{kPeak, 1000.f, 0.f, 1.f}, {kPeak, 1300.f, 0.f, 1.f}});
                expectLabels(flat, "flat");
                expect(flat.view.getLabelBox(0).getY() > flat.view.getDots()[0].y);
                expect(flat.view.getLabelBox(1).getBottom() < flat.view.getDots()[1].y);
            }

            beginTest("Labels do not jump to and fro when the sound moves a little");
            Screen screen({{kPeak, 500.f, 6.f, 1.f}, {kPeak, 620.f, 6.f, 1.f}, {kPeak, 700.f, -6.f, 1.f}});
            auto jumps = 0;
            auto last = screen.view.getLabelBox(1);
            for (int i = 0; i < 40; ++i) {
                screen.rig->set(zlp::PGain::kID, 1, 6.f + (i % 2 == 0 ? .1f : -.1f));
                screen.rig->model.update(1.0);
                screen.view.refresh();
                const auto box = screen.view.getLabelBox(1);
                jumps += box.getCentre().getDistanceFrom(last.getCentre()) > 10.f ? 1 : 0;
                last = box;
            }
            expect(jumps <= 1, juce::String(jumps));
        }

        void testTagPlace() {
            beginTest("The tag covers neither the legend nor the line of help");
            for (const auto& [width, height] : {std::pair{1280, 800}, {600, 345}}) {
                Screen screen(zltest::getStartBands(), width, height);
                auto& view = screen.view;
                const auto w = static_cast<float>(width), h = static_cast<float>(height);
                expect(!view.getLegendBox().isEmpty());
                for (const auto original : {false, true}) {
                    for (auto x = 1.f; x < w; x += 23.f) {
                        for (auto y = view.getScale().getPlotTop(); y < h; y += 7.f) {
                            ViewState state;
                            state.original = original;
                            state.pointer = {x, y};
                            state.tag = "Harsh: 4.0 dB louder at 2.6 kHz";
                            view.setState(state);
                            const auto box = view.getTagBox();
                            const auto what = juce::String(x) + ", " + juce::String(y);
                            expect(!box.isEmpty() && juce::Rectangle<float>(w, h).contains(box), what);
                            expect(!box.intersects(view.getLegendBox()), what);
                            expect(!box.intersects(view.getHelpBox()), what);
                        }
                    }
                }
            }
        }

        void testHint() {
            beginTest("Original says that changes are not heard, at every size");
            for (const auto& [width, height] : {std::pair{1280, 800}, {1000, 625}, {600, 345}, {600, 1200}}) {
                Screen screen(zltest::getStartBands(), width, height);
                auto& view = screen.view;
                ViewState state;
                state.show_help = false;
                view.setState(state);
                expect(view.getHelpBox().isEmpty());
                state.original = true;
                view.setState(state);
                const auto box = view.getHelpBox();
                expect(!box.isEmpty() && view.getLocalBounds().toFloat().contains(box));
                expect(!box.intersects(view.getLegendBox()));
                expectGreaterThan(count(takePicture(view), box, look::kText), 10);
            }
        }
    };

    SoundViewTest sound_view_test;
}
