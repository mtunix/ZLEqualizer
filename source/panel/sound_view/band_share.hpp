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

#include "sound_look.hpp"
#include "sound_scale.hpp"

namespace zlpanel::sound {
    /** as many as the engine has; code that knows both should check that this equals zlp::kBandNum */
    inline constexpr size_t kMaxBands = 24;

    /** stands for "no band" where a band index is returned */
    inline constexpr int kNoBand = -1;

    /**
     * which band causes how much of the change in every column
     *
     * drawing and clicking both ask this, so a click always finds the band whose colour is seen
     * the size is fixed: it can be part of a frame, and neither filling nor copying it allocates
     */
    class BandShare {
    public:
        /** the share of every band in one column: they add up to 1, or are all 0 */
        using Shares = std::array<float, kMaxBands>;

        /** bands count as pushing no harder than this, so that a notch or a steep cut has a finite share */
        static constexpr float kMaxDb = 60.f;

        void clear() {
            for (auto& shares : shares_) {
                shares.fill(0.f);
            }
            strongest_.fill(kNoBand);
        }

        /**
         * share out the change of every column; only bands that push the same way as the whole change count
         * @param change the whole change in dB; only its sign matters
         * @param responses what each band does in dB, kColumns values each; nullptr for a band that is off
         */
        void update(const ColumnView change, const std::span<const float* const> responses) {
            const auto num_bands = std::min(responses.size(), kMaxBands);
            for (size_t i = 0; i < kColumns; ++i) {
                auto& shares = shares_[i];
                shares.fill(0.f);
                strongest_[i] = kNoBand;

                const auto direction = change[i] > 0.f ? 1.f : change[i] < 0.f ? -1.f : 0.f;
                std::array<double, kMaxBands> power{};
                double sum{0.0};
                for (size_t band = 0; band < num_bands; ++band) {
                    if (responses[band] == nullptr) {
                        continue;
                    }
                    const auto push = responses[band][i] * direction;
                    if (push > 0.f) {
                        const auto x = static_cast<double>(std::min(push, kMaxDb));
                        power[band] = x * x;
                        sum += power[band];
                        if (strongest_[i] == kNoBand || power[band] > power[static_cast<size_t>(strongest_[i])]) {
                            strongest_[i] = static_cast<int>(band);
                        }
                    }
                }
                if (sum > 0.0) {
                    for (size_t band = 0; band < num_bands; ++band) {
                        shares[band] = static_cast<float>(power[band] / sum);
                    }
                }
            }
        }

        [[nodiscard]] const Shares& getShares(const size_t column) const { return shares_[column]; }

        /** the band with the largest share, or kNoBand; the lower one if two are equal */
        [[nodiscard]] int getStrongest(const size_t column) const { return strongest_[column]; }

        /**
         * the colour to fill a column with: the colours of the bands, mixed by their shares
         * @param alpha look::kTakenAwayAlpha, look::kStripeAlpha or look::kAddedAlpha
         * @param lit the band to bring out, or kNoBand
         * @return transparent if no band has a share
         */
        [[nodiscard]] juce::Colour getColour(const size_t column, const float alpha, const int lit = kNoBand) const {
            if (strongest_[column] == kNoBand) {
                return {};
            }
            const auto& shares = shares_[column];
            auto red = 0.f, green = 0.f, blue = 0.f;
            for (size_t band = 0; band < kMaxBands; ++band) {
                if (shares[band] > 0.f) {
                    const auto colour = look::getBandColour(band);
                    red += shares[band] * static_cast<float>(colour.getRed());
                    green += shares[band] * static_cast<float>(colour.getGreen());
                    blue += shares[band] * static_cast<float>(colour.getBlue());
                }
            }
            const auto lit_share = lit >= 0 && lit < static_cast<int>(kMaxBands)
                ? shares[static_cast<size_t>(lit)] : 0.f;
            return juce::Colour(toByte(red), toByte(green), toByte(blue), getHighlightAlpha(alpha, lit_share));
        }

        /** the alpha of a band that is brought out, by its share of the column */
        [[nodiscard]] static float getHighlightAlpha(const float alpha, const float share) {
            return std::min(alpha * (1.f + look::kHighlight * share), 1.f);
        }

    private:
        std::array<Shares, kColumns> shares_{};
        std::array<int, kColumns> strongest_ = [] {
            std::array<int, kColumns> none{};
            none.fill(kNoBand);
            return none;
        }();

        static juce::uint8 toByte(const float x) {
            return static_cast<juce::uint8>(std::clamp(std::round(x), 0.f, 255.f));
        }
    };

    /** where the handle of a band is */
    struct BandDot {
        float x{0.f}, y{0.f};
        /** false if there is no such band; a band that is switched off still has a dot */
        bool exists{false};
    };

    /**
     * the band whose dot is at a point, or kNoBand; dots are in band order
     *
     * Dots are painted in this order, so where they cover each other the last one is seen, and the last one is found.
     * Beside all dots it is the nearest in reach.
     */
    [[nodiscard]] inline int findDotAt(const float x, const float y, const SoundScale& scale,
                                       const std::span<const BandDot> dots) {
        auto found = kNoBand;
        const auto radius = (look::kDotRadius + look::kDotOutlineWidth * .5f) * scale.getUnit();
        auto nearest = look::kDotReach * scale.getUnit();
        for (size_t band = 0; band < dots.size(); ++band) {
            // everywhere on a dot is equally near
            const auto distance = std::max(std::hypot(dots[band].x - x, dots[band].y - y), radius);
            if (dots[band].exists && (distance < nearest || (found != kNoBand && distance <= nearest))) {
                nearest = distance;
                found = static_cast<int>(band);
            }
        }
        return found;
    }

    /**
     * the band under a point: a dot in reach wins, then the strongest band of the coloured area there
     * @param before the y of the before line at every column, at the same scale
     * @param change the whole change in dB that is drawn at every column
     * @param share the shares that are drawn
     * @return the band, or kNoBand for empty sound
     */
    [[nodiscard]] inline int findBandAt(const float x, const float y, const SoundScale& scale,
                                        const std::span<const BandDot> dots, const ColumnView before,
                                        const ColumnView change, const BandShare& share) {
        if (const auto dot = findDotAt(x, y, scale, dots); dot != kNoBand) {
            return dot;
        }
        const auto column = scale.xToColumn(x);
        const auto height = scale.gainToHeight(change[column]);
        const auto y0 = before[column], y1 = y0 - height;
        const auto reach = look::kAreaReach * scale.getUnit();
        if (std::abs(height) < look::kAreaMinHeight * scale.getUnit()
            || y < std::min(y0, y1) - reach || y > std::max(y0, y1) + reach) {
            return kNoBand;
        }
        return share.getStrongest(column);
    }
}
