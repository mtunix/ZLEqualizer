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
//     --show band        for the new interface, as if the pointer was there:
//                        band:      over the third band
//                        panel:     the panel of the second band is open (only its place, which stays empty)
//                        listening: holding still at 240 Hz
//     --measure          take no picture, but print how long painting and the worker need
//
// The editor only runs while it is visible, so a display is needed. Without one, use a virtual one:
//
//     xvfb-run -a UntitledEQ_Snapshot picture.png
//
// It shows whichever interface it was built with (ZL_NEW_INTERFACE). It keeps settings in a temporary folder and
// starts from the defaults. The sound is the same on every run, but animations follow the clock, so two pictures
// can differ by a frame.

#include <iostream>
#include <numeric>
#include <optional>

#include <juce_audio_formats/juce_audio_formats.h>

#include "PluginProcessor.hpp"
#include "panel/helper/juce_parameter_value.hpp"
#include "panel/sound_view/sound_view.hpp"

#include "../../tests/temporary_user_folder.hpp"
#include "test_sound.hpp"

namespace {
    struct Options {
        int width{1280}, height{800};
        double seconds{4.}, pause{0.};
        bool measure{false};
        juce::String scenario{"start"}, sound{"loop"}, show;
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
            } else if (arg == "--show") {
                options.show = value;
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
        if (!juce::StringArray{"", "band", "panel", "listening"}.contains(options.show)) {
            std::cerr << "Unknown thing to show " << options.show << std::endl;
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

    /**
     * plays the sound through the processor in real time while the message loop runs, then ends the loop
     */
    class Player final : private juce::Timer {
    public:
        Player(PluginProcessor& processor, const Sound& sound, const double seconds, const double pause) :
            processor_(processor), sound_(sound), pause_(pause),
            samples_to_play_(static_cast<juce::int64>(seconds * sound.sample_rate)),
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
        const double pause_;
        const juce::int64 samples_to_play_;
        juce::AudioBuffer<float> block_;
        juce::MidiBuffer midi_;
        juce::int64 played_{0};
        double start_{0.};

        void timerCallback() override {
            const auto seconds = (juce::Time::getMillisecondCounterHiRes() - start_) * .001;
            const auto due = juce::jmin(samples_to_play_, static_cast<juce::int64>(seconds * sound_.sample_rate));
            while (played_ + kBlockSize <= due) {
                playBlock();
            }
            if (due >= samples_to_play_ && seconds >= static_cast<double>(due) / sound_.sample_rate + pause_) {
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

    zlpanel::sound::SoundView* findSoundView(juce::Component& parent) {
        for (auto* child : parent.getChildren()) {
            if (auto* view = dynamic_cast<zlpanel::sound::SoundView*>(child)) {
                return view;
            }
            if (auto* view = findSoundView(*child)) {
                return view;
            }
        }
        return nullptr;
    }

    void showState(zlpanel::sound::SoundView& view, const juce::String& show) {
        const auto unit = view.getScale().getUnit();
        const auto& frame = view.getFrame();
        zlpanel::sound::ViewState state;
        if (show == "band") {
            const auto& dot = view.getDots()[2];
            state.lit = 2;
            state.pointer = {dot.x + 34.f * unit, dot.y + 23.f * unit};
            state.tag = zlpanel::sound::getBandTag(zlpanel::sound::getBandText(frame.bands[2]));
        } else if (show == "panel") {
            const auto& dot = view.getDots()[1];
            state.selected = state.lit = 1;
            state.covered = {dot.x + 24.f * unit, dot.y - 28.f * unit, 316.f * unit, 226.f * unit};
        } else if (show == "listening") {
            state.listening = 240.;
            state.pointer = {view.getScale().freqToX(240.), 560.f * unit};
            state.tag = zlpanel::sound::getListenTag(240.);
            state.tag_light = true;
            state.show_help = false;
        }
        view.setState(state);
    }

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

        Player(processor, *sound, options->seconds, options->pause).run();
        if (auto* view = findSoundView(*editor); view != nullptr && options->show.isNotEmpty()) {
            showState(*view, options->show);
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
