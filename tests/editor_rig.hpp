// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <set>
#include <thread>

#include "band_fixture.hpp"

#include "../source/panel/sound_view/input_state.hpp"
#include "../source/panel/sound_view/new_main_panel.hpp"

namespace zltest {
    /** the mouse and the keys as the test holds them, and a clock that stands still in between */
    class FakeInput final : public zlpanel::sound::InputState {
    public:
        juce::ModifierKeys buttons;
        std::set<int> keys;
        double milliseconds{1000.0};

        juce::ModifierKeys getMouseButtons() const override { return buttons; }

        bool isKeyDown(const juce::KeyPress& key) const override { return keys.contains(key.getKeyCode()); }

        double getMilliseconds() const override { return milliseconds; }
    };

    /**
     * the real editor in a window, used with the mouse and the keys
     *
     * Mouse events go in where the system's events arrive, so they find their way through the real components. No
     * message loop runs: time passes only in wait(), so nothing depends on how fast the computer is.
     */
    class EditorRig {
    public:
        using Point = juce::Point<float>;

        static constexpr double kSampleRate = 48000.0;
        static constexpr int kBlock = 480;

        PluginProcessor processor;
        FakeInput input;
        Point pointer;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        zlpanel::sound::NewMainPanel* main{nullptr};
        zlpanel::sound::BandParameters parameters{processor.parameters_};

        [[nodiscard]] static bool hasDisplay() {
            return juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr;
        }

        explicit EditorRig(const int width = 1280, const int height = 800) {
            processor.setRateAndBufferSizeDetails(kSampleRate, kBlock);
            processor.prepareToPlay(kSampleRate, kBlock);
            open();
            editor->setSize(width, height);
        }

        ~EditorRig() { close(); }

        void open() {
            editor.reset(processor.createEditorAndMakeActive());
            main = find<zlpanel::sound::NewMainPanel>(*editor);
            editor->addToDesktop(juce::ComponentPeer::windowIsTemporary);
            editor->setVisible(true);
        }

        void close() {
            main = nullptr;
            if (editor != nullptr) {
                // the host's side does this
                processor.editorBeingDeleted(editor.get());
            }
            editor.reset();
        }

        // the bands

        size_t addBand(const zlpanel::sound::NewBand& band) {
            zlpanel::sound::EditHistory history(processor.parameters_);
            return *zlpanel::sound::BandEdit(processor.parameters_, history).create(band);
        }

        [[nodiscard]] zlpanel::sound::BandValues read(const size_t band) {
            zlpanel::sound::EditHistory history(processor.parameters_);
            return zlpanel::sound::BandEdit(processor.parameters_, history).read(band);
        }

        /** as the host does it when it plays automation */
        void automate(const juce::String& id, const float value) {
            auto* p = processor.parameters_.getParameter(id);
            p->setValueNotifyingHost(p->convertTo0to1(value));
        }

        [[nodiscard]] int countBands() {
            int count{0};
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                count += read(band).exists ? 1 : 0;
            }
            return count;
        }

        // the picture

        /** draw until the picture shows something, @return false if it never does */
        bool waitFor(const std::function<bool()>& condition) const {
            for (int i = 0; i < 5000; ++i) {
                main->repaintCallBack(0.0);
                if (condition()) {
                    return true;
                }
                // the worker needs a moment of real time
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            return false;
        }

        /** wait until the dots are where the parameters say, and nothing eases any more */
        bool settle() {
            std::array<float, zlpanel::sound::kColumns> last{};
            auto same = 0;
            return waitFor([&] {
                const auto& frame = view().getFrame();
                auto done = frame.after == last;
                last = frame.after;
                for (size_t band = 0; band < zlp::kBandNum; ++band) {
                    const auto v = read(band);
                    done = done && frame.bands[band].exists == v.exists
                        && (!v.exists || (std::abs(frame.bands[band].freq - v.freq) < .01 * v.freq
                                          && std::abs(static_cast<double>(frame.bands[band].gain) - v.gain) < .01
                                          && frame.bands[band].on == v.on));
                }
                same = done ? same + 1 : 0;
                return same > 20;
            });
        }

        [[nodiscard]] const zlpanel::sound::SoundView& view() const { return main->getView(); }

        [[nodiscard]] const zlpanel::sound::BandPanel& panel() const { return main->getBandPanel(); }

        [[nodiscard]] Point dot(const size_t band) const {
            return {view().getDots()[band].x, view().getDots()[band].y};
        }

        /** a point at a frequency, some pixels above the line before the EQ, which is flat without a sound */
        [[nodiscard]] Point at(const double freq, const float up) const {
            const auto& scale = view().getScale();
            return {scale.freqToX(freq), scale.levelToY(view().getFrame().before[0]) - up};
        }

        // the mouse and the keys

        void mouse(const Point p, const int buttons) {
            pointer = p;
            input.buttons = juce::ModifierKeys(buttons);
            editor->getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, p, input.buttons, 0.f,
                                                0.f, start_time_ + static_cast<juce::int64>(input.milliseconds));
        }

        void move(const Point p) { mouse(p, 0); }

        void press(const Point p) {
            move(p);
            mouse(p, kLeft);
        }

        void drag(const Point p) { mouse(p, kLeft); }

        void release(const Point p) { mouse(p, 0); }

        void click(const Point p) {
            press(p);
            wait(50);
            release(p);
            // so that the next one is not a double-click
            wait(1000);
        }

        void wheel(const Point p, const float distance) {
            juce::MouseWheelDetails details{};
            details.deltaY = distance;
            editor->getPeer()->handleMouseWheel(juce::MouseInputSource::InputSourceType::mouse, p,
                                                start_time_ + static_cast<juce::int64>(input.milliseconds), details);
        }

        /** the timer of the interface runs, as it does while something is held */
        void wait(const int milliseconds) {
            for (int i = 0; i < milliseconds; i += 10) {
                input.milliseconds += 10.0;
                main->checkInput();
            }
        }

        /** @return whether the interface has used the key */
        bool keyDown(const juce::KeyPress& key) {
            const auto is_new = input.keys.insert(key.getKeyCode()).second;
            auto* peer = editor->getPeer();
            if (is_new) {
                peer->handleKeyUpOrDown(true);
            }
            // without a window manager the window may not get the keyboard
            return juce::Component::getCurrentlyFocusedComponent() != nullptr ? peer->handleKeyPress(key)
                : main->keyPressed(key);
        }

        void keyUp(const juce::KeyPress& key) {
            input.keys.erase(key.getKeyCode());
            if (juce::Component::getCurrentlyFocusedComponent() != nullptr) {
                editor->getPeer()->handleKeyUpOrDown(false);
            } else {
                main->keyStateChanged(false);
            }
        }

        bool key(const juce::KeyPress& key) {
            const auto used = keyDown(key);
            keyUp(key);
            return used;
        }

        bool key(const char letter) { return key(letterKey(letter)); }

        static juce::KeyPress letterKey(const char letter) {
            return {letter, juce::ModifierKeys(), static_cast<juce::juce_wchar>(letter)};
        }

        /** the first component of a kind for which the condition is true */
        template <typename T>
        static T* find(juce::Component& parent, const std::function<bool(T&)>& condition = {}) {
            for (auto* child : parent.getChildren()) {
                if (auto* c = dynamic_cast<T*>(child); c != nullptr && (!condition || condition(*c))) {
                    return c;
                }
                if (auto* c = find<T>(*child, condition)) {
                    return c;
                }
            }
            return nullptr;
        }

        juce::Button& button(const juce::String& text) const {
            return *find<juce::Button>(*main, [&](const juce::Button& b) { return b.getButtonText() == text; });
        }

        [[nodiscard]] Point centre(juce::Component& c) const {
            return editor->getLocalArea(&c, c.getLocalBounds()).getCentre().toFloat();
        }

        // the sound

        /** how loud a tone comes out in dB, after what is heard has settled */
        float play(const double freq) {
            juce::AudioBuffer<float> block(processor.getTotalNumInputChannels(), kBlock);
            juce::MidiBuffer midi;
            auto in = 0.0, out = 0.0, phase = 0.0;
            for (int i = 0; i < 60; ++i) {
                block.clear();
                for (int n = 0; n < kBlock; ++n) {
                    const auto x = static_cast<float>(.1 * std::sin(phase));
                    phase += juce::MathConstants<double>::twoPi * freq / kSampleRate;
                    block.setSample(0, n, x);
                    block.setSample(1, n, x);
                }
                const auto power_in = block.getRMSLevel(0, 0, kBlock);
                processor.processBlock(block, midi);
                if (i >= 40) {
                    in += static_cast<double>(power_in * power_in);
                    out += static_cast<double>(block.getRMSLevel(0, 0, kBlock) * block.getRMSLevel(0, 0, kBlock));
                }
            }
            return static_cast<float>(10.0 * std::log10(std::max(out, 1e-20) / in));
        }

        static constexpr int kLeft = juce::ModifierKeys::leftButtonModifier;
        static constexpr int kRight = juce::ModifierKeys::rightButtonModifier;

    private:
        zlpanel::sound::InputState::ScopedReplacement replacement_{input};
        const juce::int64 start_time_{juce::Time::currentTimeMillis()};
    };
}
