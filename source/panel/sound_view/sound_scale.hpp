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
#include <span>

namespace zlpanel::sound {
    /** the picture is drawn from this many columns, spread evenly over the width */
    inline constexpr size_t kColumns = 520;

    /** one value for every column; a view, nothing is copied */
    using ColumnView = std::span<const float, kColumns>;

    /**
     * the only place that knows where a frequency or a level is on the screen
     *
     * a level runs from 0 at the baseline to 1 at the top of the range, 64 dB higher
     * a value type that is cheap to copy: make a new one when the component changes its size
     */
    class SoundScale {
    public:
        static constexpr float kDesignWidth = 1280.f;
        static constexpr float kDesignHeight = 800.f;

        static constexpr double kMinFreq = 28.0;
        static constexpr double kMaxFreq = 19000.0;

        /** the whole vertical range in dB */
        static constexpr float kRangeDb = 64.f;
        static constexpr float kDesignPixelsPerDb = 11.f;
        static constexpr float kDesignPlotTop = 56.f;
        static constexpr float kDesignBaseline = 762.f;
        /** the level at the top of the range in the mock */
        static constexpr float kMockTopDb = -20.f;

        static constexpr float kTiltPerOctave = 3.2f;
        static constexpr double kTiltCentre = 1000.0;

        struct Tick {
            double freq;
            const char* text;
        };

        /** the frequency numbers under the sound */
        static constexpr std::array<Tick, 8> kTicks{{
            {50.0, "50"}, {100.0, "100"}, {200.0, "200"}, {500.0, "500"},
            {1000.0, "1k"}, {2000.0, "2k"}, {5000.0, "5k"}, {10000.0, "10k"}
        }};

        SoundScale() = default;

        SoundScale(const float width, const float height)
            : width_(std::max(width, 1.f)), height_(std::max(height, 1.f)) {
        }

        [[nodiscard]] float getWidth() const { return width_; }

        [[nodiscard]] float getHeight() const { return height_; }

        /** pixels per design pixel, for sizes that must keep their shape: dots, strokes, text, distances */
        [[nodiscard]] float getUnit() const {
            return std::min(width_ / kDesignWidth, height_ / kDesignHeight);
        }

        // frequency <-> x

        [[nodiscard]] float freqToX(const double freq) const {
            return static_cast<float>(std::log(freq / kMinFreq) / kLogRange) * width_;
        }

        [[nodiscard]] double xToFreq(const float x) const {
            return kMinFreq * std::exp(static_cast<double>(x / width_) * kLogRange);
        }

        // columns

        /** the frequency at the centre of a column; the same at every size */
        [[nodiscard]] static double columnToFreq(const size_t column) {
            return kMinFreq * std::exp((static_cast<double>(column) + .5) / static_cast<double>(kColumns) * kLogRange);
        }

        /** the x of the centre of a column */
        [[nodiscard]] float columnToX(const size_t column) const {
            return (static_cast<float>(column) + .5f) * width_ / static_cast<float>(kColumns);
        }

        /** the column that covers x; the first or last one outside of the picture */
        [[nodiscard]] size_t xToColumn(const float x) const {
            const auto position = x / width_ * static_cast<float>(kColumns);
            return static_cast<size_t>(std::clamp(position, 0.f, static_cast<float>(kColumns - 1)));
        }

        /** the value at a frequency, on a straight line between the two nearest columns */
        [[nodiscard]] static float valueAtFreq(const ColumnView values, const double freq) {
            const auto position = std::clamp(
                std::log(freq / kMinFreq) / kLogRange * static_cast<double>(kColumns) - .5,
                0.0, static_cast<double>(kColumns - 1));
            const auto left = std::min(static_cast<size_t>(position), kColumns - 2);
            const auto portion = static_cast<float>(position - static_cast<double>(left));
            return values[left] + (values[left + 1] - values[left]) * portion;
        }

        // level <-> y

        [[nodiscard]] float getPixelsPerDb() const { return kDesignPixelsPerDb * height_ / kDesignHeight; }

        [[nodiscard]] float getPlotTop() const { return kDesignPlotTop * height_ / kDesignHeight; }

        [[nodiscard]] float getBaseline() const { return kDesignBaseline * height_ / kDesignHeight; }

        [[nodiscard]] float levelToY(const float level) const {
            return getBaseline() - level * kRangeDb * getPixelsPerDb();
        }

        [[nodiscard]] float yToLevel(const float y) const {
            return (getBaseline() - y) / (kRangeDb * getPixelsPerDb());
        }

        /** the y of a level in dB when the top of the range stands for top_db */
        [[nodiscard]] float dbToY(const float db, const float top_db) const {
            return getBaseline() - (db - top_db + kRangeDb) * getPixelsPerDb();
        }

        [[nodiscard]] float yToDb(const float y, const float top_db) const {
            return (getBaseline() - y) / getPixelsPerDb() + top_db - kRangeDb;
        }

        /** the height of a change; positive is up, so subtract it from a y */
        [[nodiscard]] float gainToHeight(const float gain_db) const { return gain_db * getPixelsPerDb(); }

        [[nodiscard]] float heightToGain(const float height) const { return height / getPixelsPerDb(); }

        /** keeps the after line inside the plot; it may dip 4 px under the baseline, where it is hidden */
        [[nodiscard]] float clampLineY(const float y) const {
            return std::clamp(y, getPlotTop(), getBaseline() + 4.f * height_ / kDesignHeight);
        }

        /** keeps a handle where all of it can be seen */
        [[nodiscard]] float clampHandleY(const float y) const {
            const auto scale = height_ / kDesignHeight;
            return std::clamp(y, 70.f * scale, getBaseline() - 12.f * scale);
        }

        // dB <-> level

        /** the level 0..1 of a tilted dB value; everything outside of the range is cut */
        [[nodiscard]] static float dbToLevel(const float db, const float top_db, const float highest = 1.f) {
            return std::clamp((db - top_db + kRangeDb) / kRangeDb, 0.f, highest);
        }

        [[nodiscard]] static float levelToDb(const float level, const float top_db) {
            return (level - 1.f) * kRangeDb + top_db;
        }

        /** dB to add at a frequency, so that music looks roughly level */
        [[nodiscard]] static float getTiltDb(const double freq) {
            return kTiltPerOctave * static_cast<float>(std::log2(freq / kTiltCentre));
        }

    private:
        /** ln(kMaxFreq / kMinFreq); written out because std::log is not constexpr */
        static constexpr double kLogRange = 6.519989747973374;

        float width_{kDesignWidth}, height_{kDesignHeight};
    };
}
