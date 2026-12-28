// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

// Takes a picture of the editor, for looking at the interface without a host.
//
//     UntitledEQ_Snapshot [options] picture.png
//
//     --size 1280x800    the editor's size, 600x345 at least
//     --seconds 4        how long to play before the picture is taken, in real time
//     --scenario start   none:     no bands
//                        start:    the mock's four bands
//                        seven:    the seven bands of screenshot 05
//                        eight:    these and a high shelf
//                        original: the four bands, with the whole plugin bypassed
//     --sound loop       loop:     the mock's built-in loop
//                        silence:  nothing
//                        a path:   a WAV or AIFF file, repeated
//     --pause 1          how long to wait after the sound before the picture is taken
//     --do "..."         use the mouse and the keys before the picture is taken, see below
//     --measure          take no picture, but print how long painting and the worker need
//
// The actions of --do are separated by semicolons and happen after the seconds and the pause. Without a pause the sound
// goes on. What is still held at the end is held in the picture.
//
//     move P             put the pointer there; the way takes a fifth of a second, as everything with the pointer
//     down P, drag P, up press the left button, move with it, let go
//     click P, double P  press and let go, once or twice
//     wheel -0.2         turn the wheel, .2 is a notch away from you
//     key o              press a key and let go; "hold s" only presses it. "ctrl + z" and "delete" work too
//     wait 0.5           seconds
//
// P is a place: "640,300" in a window of 1280x800, whatever the size is; "@1" for the dot of band 1, counted from 0;
// "@1+10,-40" for a place beside it; or "[Undo]" for the button with this text. For example, screenshots 07 and 10:
//
//     --pause 1 --do "down 1150,437; drag 1150,357"
//     --do "down 250,300; wait 0.5"
//
// The editor only runs while it is visible, so a display is needed. Without one, use a virtual one:
//
//     xvfb-run -a UntitledEQ_Snapshot picture.png
//
// It shows whichever interface it was built with (ZL_NEW_INTERFACE). It keeps settings in a temporary folder and
// starts from the defaults. The sound is the same on every run, but animations follow the clock, so two pictures
// can differ by a frame.

#include <algorithm>
#include <functional>
#include <iostream>
#include <numeric>
#include <optional>

#include <juce_audio_formats/juce_audio_formats.h>

#include "PluginProcessor.hpp"
#include "panel/helper/juce_parameter_value.hpp"
#include "panel/sound_view/input_state.hpp"
#include "panel/sound_view/sound_view.hpp"

#include "../../tests/temporary_user_folder.hpp"
#include "test_sound.hpp"

namespace {
    struct Options {
        int width{1280}, height{800};
        double seconds{4.}, pause{0.};
        bool measure{false};
        juce::String scenario{"start"}, sound{"loop"}, actions;
        juce::File output;
    };

    struct Sound {
        juce::AudioBuffer<float> buffer;
        double sample_rate{zlsnapshot::TestSound::kSampleRate};
    };

    struct Band {
        int type;
        float freq;
        float gain{0.f};
        float octaves{0.f}; // 0 keeps the default width
        bool dynamic{false};
    };

    enum FilterType {
        kBell = 0, kHighShelf = 3, kLowCut = 4
    };

    std::optional<Options> parseOptions(const juce::StringArray& args) {
        Options options;
        for (int i = 0; i < args.size(); ++i) {
            const auto& arg = args[i];
            if (!arg.startsWith("--")) {
                options.output = juce::File::getCurrentWorkingDirectory().getChildFile(arg);
                continue;
            }
            if (arg == "--measure") {
                options.measure = true;
                continue;
            }
            const auto value = args[++i];
            if (arg == "--size") {
                options.width = value.upToFirstOccurrenceOf("x", false, true).getIntValue();
                options.height = value.fromFirstOccurrenceOf("x", false, true).getIntValue();
            } else if (arg == "--seconds") {
                options.seconds = value.getDoubleValue();
            } else if (arg == "--pause") {
                options.pause = value.getDoubleValue();
            } else if (arg == "--do") {
                options.actions = value;
            } else if (arg == "--scenario") {
                options.scenario = value;
            } else if (arg == "--sound") {
                options.sound = value;
            } else {
                std::cerr << "Unknown option " << arg << std::endl;
                return {};
            }
        }
        if (options.output == juce::File() && !options.measure) {
            std::cerr << "Name the picture to write" << std::endl;
            return {};
        }
        if (!juce::StringArray{"none", "start", "seven", "eight", "original"}.contains(options.scenario)) {
            std::cerr << "Unknown scenario " << options.scenario << std::endl;
            return {};
        }
        if (options.width <= 0 || options.height <= 0 || options.seconds <= 0.) {
            std::cerr << "The size and the seconds must be more than 0" << std::endl;
            return {};
        }
        return options;
    }

    std::optional<Sound> loadSound(const juce::String& name) {
        Sound sound;
        if (name == "loop") {
            const auto samples = zlsnapshot::TestSound::make();
            sound.buffer.setSize(2, static_cast<int>(samples.size()));
            for (int channel = 0; channel < 2; ++channel) {
                sound.buffer.copyFrom(channel, 0, samples.data(), static_cast<int>(samples.size()));
            }
            return sound;
        }
        if (name == "silence") {
            sound.buffer.setSize(2, 4096);
            sound.buffer.clear();
            return sound;
        }
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(name);
        const std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        if (reader == nullptr || reader->lengthInSamples <= 0
            || reader->lengthInSamples > std::numeric_limits<int>::max()) {
            std::cerr << "Could not read the sound " << name << std::endl;
            return {};
        }
        sound.sample_rate = reader->sampleRate;
        sound.buffer.setSize(2, static_cast<int>(reader->lengthInSamples));
        // a mono file is copied to both channels
        reader->read(&sound.buffer, 0, sound.buffer.getNumSamples(), 0, true, true);
        return sound;
    }

    void setParameter(PluginProcessor& processor, const std::string& id, const float value) {
        auto* para = processor.parameters_.getParameter(id);
        zlpanel::updateValue(para, para->convertTo0to1(value));
    }

    /** the mapping is in docs/new-interface/PLAN.md */
    void addBand(PluginProcessor& processor, const size_t index, const Band& band) {
        const auto set = [&processor, suffix = std::to_string(index)](const char* id, const float value) {
            setParameter(processor, id + suffix, value);
        };
        set(zlp::PFilterType::kID, static_cast<float>(band.type));
        set(zlp::PFreq::kID, band.freq);
        if (band.octaves > 0.f) {
            const auto ratio = std::exp2(band.octaves);
            set(zlp::PQ::kID, std::sqrt(ratio) / (ratio - 1.f));
        }
        if (band.dynamic) {
            // the band moves from gain to target_gain when the sound passes the threshold
            set(zlp::PGain::kID, 0.f);
            set(zlp::PTargetGain::kID, band.gain);
            set(zlp::PThresholdMode::kID, 0.f);
            set(zlp::PThresholdReference::kID, 0.f);
            set(zlp::PAbsoluteThreshold::kID, -41.f);
            set(zlp::PAttack::kID, 4.f);
            set(zlp::PRelease::kID, 90.f);
            set(zlp::PSideLRMode::kID, 0.f);
            set(zlp::PSideLink::kID, 1.f);
            set(zlp::PDynamicBypass::kID, 0.f);
            set(zlp::PDynamicON::kID, 1.f);
        } else {
            set(zlp::PGain::kID, band.gain);
        }
        // switch it on last, when everything else is set
        set(zlp::PFilterStatus::kID, static_cast<float>(zlp::FilterStatus::kOn));
    }

    void setScenario(PluginProcessor& processor, const juce::String& scenario) {
        if (scenario == "none") {
            return;
        }
        std::vector<Band> bands{{kLowCut, 38.f},
                                {kBell, 400.f, -9.f, .35f},
                                {kBell, 2600.f, 4.f, 1.6f},
                                {kBell, 6800.f, -8.f, .7f, true}};
        if (scenario == "seven" || scenario == "eight") {
            // read off the picture
            bands.insert(bands.end(), {{kBell, 90.f, 5.f, 1.f},
                                       {kBell, 190.f, -6.f, .8f},
                                       {kBell, 13000.f, 5.f, 1.2f}});
        }
        if (scenario == "eight") {
            bands.push_back({kHighShelf, 1200.f, -3.f});
        }
        for (size_t i = 0; i < bands.size(); ++i) {
            addBand(processor, i, bands[i]);
        }
        if (scenario == "original") {
            setParameter(processor, zlp::PBypass::kID, 1.f);
        }
    }

    template <typename T>
    T* find(juce::Component& parent, const std::function<bool(T&)>& condition = {}) {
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

    /** does what --do says, one small piece at a time; the events arrive where those of the system do */
    class Script {
    public:
        Script(juce::AudioProcessorEditor& editor, const juce::String& actions) :
            editor_(editor) {
            actions_.addTokens(actions, ";", {});
            actions_.trim();
            actions_.removeEmptyStrings();
            // the pointer of the system may be over the window, wherever that is
            pieces_.push_back([this] { send({-100.f, -100.f}, false); });
        }

        /**
         * go on; call this often
         * @return false if everything is done
         */
        bool run(const double seconds) {
            while (seconds >= wait_until_) {
                if (!pieces_.empty()) {
                    const auto piece = pieces_.front();
                    pieces_.erase(pieces_.begin());
                    piece();
                    wait_until_ = seconds + kPieceSeconds;
                } else if (next_ < actions_.size()) {
                    const auto action = actions_[next_++];
                    if (!start(action, seconds)) {
                        std::cerr << "Cannot do \"" << action << "\"" << std::endl;
                        failed_ = true;
                        next_ = actions_.size();
                    }
                } else {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] bool hasFailed() const { return failed_; }

    private:
        static constexpr double kPieceSeconds = .02;
        static constexpr int kPieces = 10;

        /** the system knows nothing of these buttons and keys */
        class Input final : public zlpanel::sound::InputState {
        public:
            juce::ModifierKeys buttons;
            std::vector<int> keys;

            juce::ModifierKeys getMouseButtons() const override { return buttons; }

            bool isKeyDown(const juce::KeyPress& key) const override {
                return std::ranges::find(keys, key.getKeyCode()) != keys.end();
            }
        };

        juce::AudioProcessorEditor& editor_;
        juce::StringArray actions_;
        int next_{0};
        bool failed_{false};
        std::vector<std::function<void()>> pieces_;
        double wait_until_{0.};
        juce::Point<float> pointer_;
        Input input_;
        zlpanel::sound::InputState::ScopedReplacement replacement_{input_};

        bool start(const juce::String& action, const double seconds) {
            const auto name = action.upToFirstOccurrenceOf(" ", false, false);
            const auto rest = action.fromFirstOccurrenceOf(" ", false, false).trim();
            if (name == "wait") {
                wait_until_ = seconds + rest.getDoubleValue();
                return true;
            }
            if (name == "up") {
                pieces_.push_back([this] { send(pointer_, false); });
                return true;
            }
            if (name == "wheel") {
                pieces_.push_back([this, distance = rest.getFloatValue()] {
                    juce::MouseWheelDetails wheel{};
                    wheel.deltaY = distance;
                    editor_.getPeer()->handleMouseWheel(juce::MouseInputSource::InputSourceType::mouse, pointer_,
                                                        juce::Time::currentTimeMillis(), wheel);
                });
                return true;
            }
            if (name == "key" || name == "hold") {
                // Ctrl is Cmd on a Mac, and the letters need their text
                auto key = juce::KeyPress::createFromDescription(rest);
                if (rest.length() == 1) {
                    key = juce::KeyPress(rest[0], juce::ModifierKeys(), rest[0]);
                }
                if (!key.isValid()) {
                    return false;
                }
                pieces_.push_back([this, key, release = name == "key"] { press(key, release); });
                return true;
            }
            const auto place = findPlace(rest);
            if (!place) {
                return false;
            }
            if (name == "drag") {
                go(*place, true);
                return true;
            }
            go(*place, false);
            for (int i = 0; i < (name == "down" || name == "click" ? 1 : name == "double" ? 2 : 0); ++i) {
                pieces_.push_back([this] { send(pointer_, true); });
                if (name != "down") {
                    pieces_.push_back([this] { send(pointer_, false); });
                }
            }
            return name == "move" || name == "down" || name == "click" || name == "double";
        }

        void go(const juce::Point<float> to, const bool pressed) {
            for (int i = 1; i <= kPieces; ++i) {
                pieces_.push_back([this, to, i, pressed] {
                    // the same share of what is left makes equal steps
                    send(pointer_ + (to - pointer_) / static_cast<float>(kPieces + 1 - i), pressed);
                });
            }
        }

        std::optional<juce::Point<float>> findPlace(const juce::String& text) {
            const auto x_unit = static_cast<float>(editor_.getWidth()) / 1280.f;
            const auto y_unit = static_cast<float>(editor_.getHeight()) / 800.f;
            const auto read = [&](const juce::String& numbers) {
                return juce::Point(numbers.upToFirstOccurrenceOf(",", false, false).getFloatValue() * x_unit,
                                   numbers.fromFirstOccurrenceOf(",", false, false).getFloatValue() * y_unit);
            };
            if (text.startsWithChar('[')) {
                const auto label = text.substring(1).upToFirstOccurrenceOf("]", false, false);
                auto* button = find<juce::Button>(editor_, [&](const juce::Button& b) {
                    return b.getButtonText() == label;
                });
                return button == nullptr ? std::nullopt
                    : std::optional(editor_.getLocalArea(button, button->getLocalBounds()).getCentre().toFloat());
            }
            if (text.startsWithChar('@')) {
                const auto* view = find<zlpanel::sound::SoundView>(editor_);
                const auto band = static_cast<size_t>(std::max(text.substring(1).getIntValue(), 0));
                if (view == nullptr || band >= view->getDots().size() || !view->getDots()[band].exists) {
                    return std::nullopt;
                }
                const auto offset = text.containsChar('+') ? read(text.fromFirstOccurrenceOf("+", false, false))
                    : juce::Point<float>();
                return juce::Point(view->getDots()[band].x, view->getDots()[band].y) + offset;
            }
            return text.containsChar(',') ? std::optional(read(text)) : std::nullopt;
        }

        void send(const juce::Point<float> place, const bool pressed) {
            pointer_ = place;
            input_.buttons = juce::ModifierKeys(pressed ? juce::ModifierKeys::leftButtonModifier : 0);
            editor_.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, place, input_.buttons,
                                                0.f, 0.f, juce::Time::currentTimeMillis());
        }

        void press(const juce::KeyPress& key, const bool release) {
            input_.keys.push_back(key.getKeyCode());
            auto* target = juce::Component::getCurrentlyFocusedComponent();
            if (target == nullptr) {
                // without a window manager the window may not get the keyboard
                target = find<juce::Component>(editor_, [](const juce::Component& c) {
                    return c.getWantsKeyboardFocus();
                });
            }
            for (auto* c = target; c != nullptr && !c->keyPressed(key); c = c->getParentComponent()) {
            }
            if (release) {
                input_.keys.pop_back();
            }
        }

        JUCE_DECLARE_NON_COPYABLE(Script)
    };

    /**
     * plays the sound through the processor in real time while the message loop runs, lets the script run, and ends the
     * loop
     */
    class Player final : private juce::Timer {
    public:
        Player(PluginProcessor& processor, const Sound& sound, const Options& options, Script& script) :
            processor_(processor), sound_(sound), script_(script), pause_(options.pause),
            samples_to_play_(static_cast<juce::int64>(options.seconds * sound.sample_rate)),
            block_(processor.getTotalNumInputChannels(), kBlockSize) {
        }

        void run() {
            start_ = juce::Time::getMillisecondCounterHiRes();
            startTimer(5);
            juce::MessageManager::getInstance()->runDispatchLoop();
        }

    private:
        static constexpr int kBlockSize = 512;

        PluginProcessor& processor_;
        const Sound& sound_;
        Script& script_;
        const double pause_;
        const juce::int64 samples_to_play_;
        juce::AudioBuffer<float> block_;
        juce::MidiBuffer midi_;
        juce::int64 played_{0};
        double start_{0.};

        void timerCallback() override {
            const auto seconds = (juce::Time::getMillisecondCounterHiRes() - start_) * .001;
            auto due = static_cast<juce::int64>(seconds * sound_.sample_rate);
            if (pause_ > 0.) {
                due = juce::jmin(samples_to_play_, due);
            }
            while (played_ + kBlockSize <= due) {
                playBlock();
            }
            if (seconds >= static_cast<double>(samples_to_play_) / sound_.sample_rate + pause_
                && !script_.run(seconds)) {
                stopTimer();
                juce::MessageManager::getInstance()->stopDispatchLoop();
            }
        }

        void playBlock() {
            block_.clear();
            const auto length = sound_.buffer.getNumSamples();
            for (int channel = 0; channel < juce::jmin(2, block_.getNumChannels()); ++channel) {
                for (int i = 0; i < kBlockSize; ++i) {
                    const auto position = static_cast<int>((played_ + i) % length);
                    block_.setSample(channel, i, sound_.buffer.getSample(channel, position));
                }
            }
            processor_.processBlock(block_, midi_);
            played_ += kBlockSize;
        }
    };

    /** play through a model and a view of their own, without a window, and look at the clock */
    void measure(PluginProcessor& processor, const Sound& sound, const Options& options) {
        constexpr int kBlock = 800;
        const auto model = std::make_unique<zlpanel::sound::SoundModel>(processor);
        zlpanel::sound::SoundView view(*model);
        view.setSize(options.width, options.height);
        processor.getController().setEditorON(true);
        juce::Image image(juce::Image::RGB, options.width, options.height, true, juce::SoftwareImageType());
        juce::AudioBuffer<float> block(processor.getTotalNumInputChannels(), kBlock);
        juce::MidiBuffer midi;
        std::vector<double> work, paint;
        const auto rounds = static_cast<int>(options.seconds * sound.sample_rate / kBlock);
        for (int round = 0; round < rounds; ++round) {
            block.clear();
            for (int channel = 0; channel < 2; ++channel) {
                for (int i = 0; i < kBlock; ++i) {
                    block.setSample(channel, i, sound.buffer.getSample(
                        channel, (round * kBlock + i) % sound.buffer.getNumSamples()));
                }
            }
            processor.processBlock(block, midi);
            const auto start = juce::Time::getMillisecondCounterHiRes();
            model->update(kBlock / sound.sample_rate);
            const auto middle = juce::Time::getMillisecondCounterHiRes();
            view.refresh();
            juce::Graphics g(image);
            view.paintEntireComponent(g, true);
            const auto end = juce::Time::getMillisecondCounterHiRes();
            // the first rounds make buffers and text
            if (round >= 10) {
                work.push_back(middle - start);
                paint.push_back(end - middle);
            }
        }
        processor.getController().setEditorON(false);
        for (auto [name, times] : {std::pair{"worker", &work}, std::pair{"painting", &paint}}) {
            if (times->empty()) {
                continue;
            }
            std::ranges::sort(*times);
            const auto sum = std::accumulate(times->begin(), times->end(), 0.);
            std::cout << name << ": " << sum / static_cast<double>(times->size()) << " ms on average, "
                << (*times)[times->size() / 2] << " in the middle, " << (*times)[times->size() * 99 / 100]
                << " for the slowest hundredth" << std::endl;
        }
    }

    bool writePicture(const juce::Image& image, const juce::File& file) {
        juce::MemoryOutputStream png;
        return juce::PNGImageFormat().writeImageToStream(image, png)
            && file.replaceWithData(png.getData(), png.getDataSize());
    }
}

int main(const int argc, char* argv[]) {
    const auto options = parseOptions(juce::StringArray(argv + 1, argc - 1));
    if (!options) {
        std::cerr << "The options are described at the top of tools/snapshot/main.cpp" << std::endl;
        return 1;
    }
    const auto sound = loadSound(options->sound);
    if (!sound) {
        return 1;
    }

    const juce::ScopedJuceInitialiser_GUI juce_initialiser;
    if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() == nullptr) {
        std::cerr << "There is no display. Try xvfb-run -a" << std::endl;
        return 1;
    }
    const zltest::TemporaryUserFolder user_folder;

    PluginProcessor processor;
    processor.setRateAndBufferSizeDetails(sound->sample_rate, 512);
    processor.prepareToPlay(sound->sample_rate, 512);
    setScenario(processor, options->scenario);

    if (options->measure) {
        measure(processor, *sound, *options);
        processor.releaseResources();
        return 0;
    }

    bool written = false;
    {
        const std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditorAndMakeActive());
        // a window manager leaves a temporary window at the size it asks for
        editor->addToDesktop(juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses);
        editor->setSize(options->width, options->height);
        editor->setVisible(true);
        if (editor->getWidth() != options->width || editor->getHeight() != options->height) {
            std::cerr << "The editor chose " << editor->getWidth() << "x" << editor->getHeight() << std::endl;
        }

        Script script(*editor, options->actions);
        Player(processor, *sound, *options, script).run();
        if (script.hasFailed()) {
            return 1;
        }
        written = writePicture(editor->createComponentSnapshot(editor->getLocalBounds()), options->output);
    }
    processor.releaseResources();

    if (!written) {
        std::cerr << "Could not write " << options->output.getFullPathName() << std::endl;
        return 1;
    }
    std::cout << "Wrote " << options->output.getFullPathName() << std::endl;
    return 0;
}
