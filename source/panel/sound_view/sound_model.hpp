// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <atomic>
#include <memory>

#include "../../PluginProcessor.hpp"
#include "../../dsp/filter/ideal_filter/ideal.hpp"
#include "../helper/tri_buffer.hpp"

#include "sound_frame.hpp"
#include "sound_spectrum.hpp"
#include "usual_level.hpp"

namespace zlpanel::sound {
    // only the first bands are used if the engine has fewer
    static_assert(zlp::kBandNum <= kMaxBands);

    /**
     * makes a SoundFrame from the sound and the parameters, on a worker thread of its own
     *
     * It is the only reader of the analyzer FIFO, so it must not exist together with the old panels. It asks the
     * parameters for their values in every round instead of listening to them, so only its own thread does any work.
     *
     * The message thread calls start() and stop(), wake() before every screen refresh, and pull() and getFrame().
     */
    class SoundModel final : private juce::Thread {
    public:
        /** the picture shows the sound of this moment until so long after the last sound */
        static constexpr double kPlayingSeconds = .3;

        explicit SoundModel(PluginProcessor& p);

        ~SoundModel() override;

        /** go on with what the processor remembers and start the worker thread */
        void start();

        /** stop the worker thread and let the processor remember what was learned */
        void stop();

        /** let the worker do one round */
        void wake() { notify(); }

        /**
         * one round of work; for tests, which call this instead of start()
         * @param seconds the time since the last round
         * @return whether there is a new frame
         */
        bool update(double seconds);

        /** take the newest frame, @return whether there is one that was not seen yet */
        bool pull() { return frames_->pull(); }

        /** the frame that was pulled last */
        [[nodiscard]] const SoundFrame& getFrame() const { return frames_->getReader(); }

        /** keep the before line still while the mouse is down or the panel is open */
        void setHeld(const bool held) { held_.store(held, std::memory_order::relaxed); }

        [[nodiscard]] bool isHeld() const { return held_.load(std::memory_order::relaxed); }

        /** go on with a memory; call these two only while the thread is stopped */
        void restore(const SoundMemory& memory);

        void save(SoundMemory& memory) const;

    private:
        static constexpr size_t kNumBands = zlp::kBandNum;
        /** the responses are also needed at the frequency of every handle */
        static constexpr size_t kNumPoints = kColumns + kNumBands;
        static constexpr size_t kNumModes = 5;
        static_assert(kNumBands >= 1);

        using Curve = std::array<float, kNumPoints>;

        // sound with a smaller peak than this is silence, -80 dB
        static constexpr float kSilence = 1e-4f;
        // so few samples are read at once, or the end of the sound would come in ever smaller pieces
        static constexpr int kSmallRead = 256;

        // the top of the range is chosen so that the loudest part of the before line is here, as in the mock,
        // but the after line and all handles are not above that, so that there is room for their labels
        static constexpr float kPeakLevel = .79f, kHighestLevel = .88f;
        /** the choice is made again when so many seconds of sound were heard, then it stays */
        static constexpr double kSettleSeconds = 3.0;
        /** unless one of the two is above this, or both are so much too low, for longer than that */
        static constexpr float kPeakTooHigh = .93f, kHighestTooHigh = .94f, kTooLow = -.29f;
        static constexpr double kTooHighSeconds = .6, kTooLowSeconds = 10.0;
        /**
         * what is learned in the last second tells early that it gets louder, before the line has come up
         *
         * It may be so much higher than the line, for music is not even.
         */
        static constexpr double kRecentSeconds = 1.0;
        static constexpr float kRecentHigher = .06f;

        /** the parameters of a band as they were in the last round */
        struct Values {
            std::array<float, 11> x{};

            bool operator==(const Values&) const = default;
        };

        enum ValueIdx {
            kStatus, kType, kOrder, kFreq, kGain, kQ, kMode, kScaleOn, kScale, kDynamic, kDynamicBypass
        };

        struct Band {
            std::array<std::atomic<float>*, 11> parameters{};
            std::atomic<float>* target_gain{nullptr};
            Values values{};
            float target{0.f};

            FrameBand info{};
            size_t mode{0};
            zldsp::filter::Ideal<float, zlp::Controller::kFilterSize> filter{};
            /** the response in dB with the gain at its largest, and with the gain of a dynamic band right now */
            Curve full{}, live{};
            float live_response_gain{0.f};
            /** the part of the change that is shown; it follows full or live */
            std::array<float, kColumns> shown{};
            /** nothing is shown and nothing is wanted */
            bool idle{true};
        };

        PluginProcessor& p_ref_;
        std::unique_ptr<TriBuffer<SoundFrame>> frames_{std::make_unique<TriBuffer<SoundFrame>>()};
        std::atomic<bool> held_{false};
        bool first_{true};

        // sound
        SoundSpectrum spectrum_;
        std::array<float, kColumns> tilt_{};
        UsualLevel usual_, recent_{kRecentSeconds};
        double usual_sample_rate_{0.0};
        float top_db_{SoundScale::kMockTopDb};
        /** seconds of sound, all of them and those of this round */
        double heard_{0.0}, heard_now_{0.0};
        double too_high_{0.0}, too_low_{0.0};
        double since_sound_{kPlayingSeconds};
        bool playing_{false};
        std::array<float, kColumns> levels_{}, eased_{};

        // bands
        std::array<Band, kNumBands> bands_{};
        std::atomic<float>& gain_scale_;
        std::atomic<float>& bypass_;
        float c_gain_scale_{0.f};
        bool c_mono_{false}, original_{false};
        /** seconds since a parameter was changed; after kEaseSeconds everything has come to rest */
        double since_change_{0.0};
        static constexpr double kEaseSeconds = .4;
        double c_sample_rate_{0.0};
        std::array<float, kNumPoints> ws_{};
        std::array<double, kNumBands> handle_freqs_{};
        std::array<float, kNumBands> handle_gains_{};

        std::array<std::array<float, kColumns>, kNumModes> sums_{};
        std::array<bool, kNumModes> used_modes_{};
        std::array<std::array<float, kColumns>, kNumBands> averaged_{};
        std::array<float, kColumns> change_{};
        /** the change in dB when every band that is on does all it can, also while the original is heard */
        std::array<float, kColumns> full_change_{};

        void run() override;

        // sound

        bool readSound(double seconds);

        void learn(double seconds, float peak);

        /** the highest places of the picture, in levels */
        struct Highest {
            float before{0.f}, after{0.f};
        };

        /** with a line and everything the bands can do to it */
        [[nodiscard]] Highest getHighest(const std::array<float, kColumns>& line) const;

        void updateRange(double seconds);

        void setTop(float top_db);

        // bands

        bool readBands();

        void updateResponses();

        void updateHandles();

        bool updateLive();

        bool updateChange(float portion);

        [[nodiscard]] static float average(float a, float b);

        /** the change of several bands together; nothing for a band without a curve */
        void addUp(const std::array<const float*, kNumBands>& curves, std::array<float, kColumns>& change);

        void publish();
    };
}
