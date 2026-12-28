// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>

#include "sound_scale.hpp"

namespace zlpanel::sound {
    /**
     * learns how loud the sound usually is at every column, and gives the line to draw
     *
     * the average is a mean over time that slowly forgets and favours loud moments
     * the line is what is shown: it follows the average, but stands still while it is held
     *
     * for every picture call add() with the new levels, if there are any, and then advance()
     * nothing here allocates; use it from one thread
     */
    class UsualLevel {
    public:
        /** how fast old sound is forgotten */
        static constexpr double kTimeConstant = 10.0;
        /** the picture ends at 1, but what is louder has to be known, too, to make room for it */
        static constexpr float kHighest = 2.f;
        /** the time the line takes to catch up after it was held */
        static constexpr double kEaseSeconds = .5;
        /** frames that are quieter than this do not count */
        static constexpr float kSilenceDb = -80.f;
        /** the line before any sound has arrived */
        static constexpr float kNeutralLevel = .5f;
        /** columns to each side that take part in the smoothing */
        static constexpr int kSmooth = 7;
        /** a single frame never counts for longer than this, however late it comes */
        static constexpr double kLongestFrame = .25;

        /** what was learned, to keep while the editor is closed */
        struct Memory {
            /** the average before smoothing, 0..kHighest */
            std::array<float, kColumns> level{};
            /** how much has been heard, from 0 (nothing) to 1; 0 makes the memory empty */
            double weight{0.0};
        };

        explicit UsualLevel(const double time_constant = kTimeConstant) :
            time_constant_(time_constant) {
            reset();
        }

        /** forget everything and show the flat line at once, e.g., when the sample rate changes */
        void reset() {
            mean_.fill(0.0);
            weight_ = 0.0;
            target_.fill(kNeutralLevel);
            line_.fill(kNeutralLevel);
            start_ = line_;
            ease_ = 1.0;
        }

        /**
         * learn from one frame; the line changes at the next advance()
         * @param level the level 0..kHighest of the sound before the EQ at every column
         * @param loudest_db how loud the frame is in dB, before the tilt, to skip silence; e.g. its peak
         * @param seconds the time this frame stands for
         */
        void add(const ColumnView level, const float loudest_db, const double seconds) {
            if (!(loudest_db >= kSilenceDb) || !(seconds > 0.0)) {
                return;
            }
            const auto first = !hasSound();
            const auto portion = 1.0 - std::exp(-std::min(seconds, kLongestFrame) / time_constant_);
            for (size_t i = 0; i < kColumns; ++i) {
                // anything that is not a number counts as nothing
                const auto x = level[i] > 0.f ? static_cast<double>(std::min(level[i], kHighest)) : 0.0;
                mean_[i] += (x * x * x * x - mean_[i]) * portion;
            }
            weight_ += (1.0 - weight_) * portion;
            updateTarget();
            if (first) {
                startEase();
            }
        }

        /** move the line on by some seconds; call this for every picture, with or without sound */
        void advance(const double seconds) {
            if (held_) {
                return;
            }
            if (ease_ < 1.0) {
                ease_ = std::min(ease_ + std::max(seconds, 0.0) / kEaseSeconds, 1.0);
            }
            if (ease_ >= 1.0) {
                line_ = target_;
                return;
            }
            const auto portion = static_cast<float>(ease_ * ease_ * (3.0 - 2.0 * ease_));
            for (size_t i = 0; i < kColumns; ++i) {
                line_[i] = start_[i] + (target_[i] - start_[i]) * portion;
            }
        }

        /** hold the line still while the mouse is down or the panel is open; learning goes on */
        void setHeld(const bool held) {
            if (held_ && !held) {
                startEase();
            }
            held_ = held;
        }

        [[nodiscard]] bool isHeld() const { return held_; }

        /** whether any sound was heard since the last reset */
        [[nodiscard]] bool hasSound() const { return weight_ > 0.0; }

        /** whether the line still moves without new sound, so that more pictures are needed */
        [[nodiscard]] bool isEasing() const { return !held_ && ease_ < 1.0; }

        /** the line to draw, 0..kHighest at every column */
        [[nodiscard]] const std::array<float, kColumns>& getLine() const { return line_; }

        /** where the line is going: what was learned so far, also while it is held */
        [[nodiscard]] const std::array<float, kColumns>& getTarget() const { return target_; }

        /**
         * move everything that was learned up or down, when the top of the range gets another level in dB
         *
         * the line follows as after it was held
         * what was at the very bottom stays there, for nobody knows how low it was
         * @param levels how much higher the same sound is from now on
         */
        void shift(const float levels) {
            if (!hasSound()) {
                return;
            }
            for (size_t i = 0; i < kColumns; ++i) {
                const auto level = getLevel(i);
                const auto portion = std::min(level * 20.f, 1.f);
                const auto x = static_cast<double>(std::clamp(level + levels * portion, 0.f, kHighest));
                mean_[i] = x * x * x * x * weight_;
            }
            updateTarget();
            startEase();
        }

        void save(Memory& memory) const {
            memory.weight = weight_;
            for (size_t i = 0; i < kColumns; ++i) {
                memory.level[i] = getLevel(i);
            }
        }

        /** go on from a memory and show its line at once; an empty memory is the same as reset() */
        void restore(const Memory& memory) {
            reset();
            if (!(memory.weight > 0.0)) {
                return;
            }
            weight_ = std::min(memory.weight, 1.0);
            for (size_t i = 0; i < kColumns; ++i) {
                const auto x = static_cast<double>(memory.level[i]);
                mean_[i] = x * x * x * x * weight_;
            }
            updateTarget();
            line_ = target_;
        }

    private:
        double time_constant_;
        /** the 4th powers so far; while weight_ is below 1 they are too small by that factor */
        std::array<double, kColumns> mean_{};
        double weight_{0.0};
        std::array<float, kColumns> target_{}, start_{}, line_{};
        /** how far the line has come from start_ to target_, 0..1 */
        double ease_{1.0};
        bool held_{false};

        void startEase() {
            start_ = line_;
            ease_ = 0.0;
        }

        [[nodiscard]] float getLevel(const size_t column) const {
            return weight_ > 0.0 ? static_cast<float>(std::sqrt(std::sqrt(mean_[column] / weight_))) : 0.f;
        }

        void updateTarget() {
            // the first and the last column go on outside
            constexpr auto kSide = static_cast<size_t>(kSmooth);
            std::array<float, kColumns + 2 * kSide> level;
            for (size_t i = 0; i < kColumns; ++i) {
                level[i + kSide] = getLevel(i);
            }
            for (size_t i = 0; i < kSide; ++i) {
                level[i] = level[kSide];
                level[kColumns + kSide + i] = level[kColumns + kSide - 1];
            }
            constexpr auto kTotal = static_cast<float>((kSmooth + 1) * (kSmooth + 1));
            target_.fill(0.f);
            for (size_t k = 0; k <= 2 * kSide; ++k) {
                const auto weight = static_cast<float>(std::min(k, 2 * kSide - k) + 1) / kTotal;
                for (size_t i = 0; i < kColumns; ++i) {
                    target_[i] += weight * level[i + k];
                }
            }
        }
    };
}
