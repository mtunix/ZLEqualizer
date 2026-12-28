// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <array>
#include <atomic>
#include <bitset>
#include <deque>
#include <optional>
#include <vector>

#include "band_parameters.hpp"

namespace zlpanel::sound {
    /** what a band had before a change that a parameter cannot keep, so that it gets it back when that is reversed */
    struct BandMemory {
        /** the Q of a bell that is another shape now */
        std::optional<float> bell_q;
        /** the parameters before "only when too loud" was switched off */
        std::optional<BandSnapshot> dynamic;
    };

    /**
     * undo and redo for the bands
     *
     * A step begins and ends with what the user does: a drag, a run of the wheel, a typed value, a click. It holds only
     * the parameters that were touched in between. The history never listens to parameters, so the host's automation
     * makes no step. Loading a session or a preset empties it.
     *
     * The memories of the bands belong to the steps too: undo brings back the one from that time.
     *
     * use it on the message thread; it can live longer than the editor
     */
    class EditHistory final : private juce::ValueTree::Listener {
    public:
        static constexpr size_t kMaxSteps = 60;

        explicit EditHistory(juce::AudioProcessorValueTreeState& parameters);

        ~EditHistory() override;

        /** start a step; inside of another step, this one becomes a part of it */
        void begin();

        /** say that a parameter is about to be changed by the user; needs an open step */
        void touch(size_t band, BandPara para);

        [[nodiscard]] const BandMemory& getMemory(size_t band);

        /** needs an open step that also changes a parameter of the band */
        void setMemory(size_t band, const BandMemory& memory);

        /** end the step; if nothing is different from before, there is no step */
        void end();

        [[nodiscard]] bool isOpen() const { return depth_ > 0; }

        [[nodiscard]] bool canUndo();

        [[nodiscard]] bool canRedo();

        /**
         * take back the last step; does nothing while a step is open
         * @return the first band that was changed, or nothing if there was no step
         */
        std::optional<size_t> undo();

        /** do it again */
        std::optional<size_t> redo();

        void clear();

        /** an open step as long as it exists */
        class ScopedStep {
        public:
            explicit ScopedStep(EditHistory& history) :
                history_(history) {
                history_.begin();
            }

            ~ScopedStep() { history_.end(); }

            ScopedStep(const ScopedStep&) = delete;

            ScopedStep& operator=(const ScopedStep&) = delete;

        private:
            EditHistory& history_;
        };

    private:
        struct BandChange {
            size_t band;
            std::bitset<kBandParas> touched;
            BandSnapshot before, after;
            BandMemory memory_before, memory_after;
        };

        using Step = std::vector<BandChange>;

        juce::AudioProcessorValueTreeState& state_;
        BandParameters parameters_;
        std::deque<Step> past_, future_;
        Step open_;
        int depth_{0};
        std::array<BandMemory, zlp::kBandNum> memories_{};
        // a host may load a session on any thread
        std::atomic<bool> is_outdated_{false};

        void forgetIfOutdated();

        /** the part of the open step for a band */
        BandChange& getChange(size_t band);

        std::optional<size_t> move(std::deque<Step>& from, std::deque<Step>& to, bool back);

        void valueTreeRedirected(juce::ValueTree&) override;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditHistory)
    };
}
