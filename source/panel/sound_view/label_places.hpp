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
#include <vector>

#include <juce_graphics/juce_graphics.h>

#include "band_share.hpp"
#include "sound_look.hpp"

namespace zlpanel::sound {
    /** a label that wants a place */
    struct LabelWish {
        size_t band{0};
        juce::Point<float> dot;
        /** the width of the text; the height is the same for all */
        float width{0.f};
        /** above the dot if there is room, otherwise below */
        bool up{false};
        /** without a change the other side is nearly as good */
        bool either{false};
        /** its dot is under the panel, so it may be there, too */
        bool hidden{false};
    };

    /**
     * finds a place for the label of every band
     *
     * A label is always inside of the area: above or below its dot, otherwise on the other side or beside it. It keeps
     * away from what else is written there, from the open panel and from the other labels, if that is possible.
     */
    class LabelPlaces {
    public:
        /** the height of two lines of text, in design pixels */
        static constexpr float kHeight = 38.f;

        /** the part of the picture that is free for labels, and the size of its text */
        juce::Rectangle<float> area;
        float unit{1.f}, text_unit{1.f};
        /** the legend and the line of help */
        std::vector<juce::Rectangle<float>> written;
        /** the open panel; empty if there is none */
        juce::Rectangle<float> panel;

        /** places in the order of the wishes; an earlier one is not moved for a later one */
        void update(const std::span<const LabelWish> wishes) {
            std::array<bool, kMaxBands> is_wanted{};
            for (size_t i = 0; i < wishes.size(); ++i) {
                is_wanted[wishes[i].band] = true;
                boxes_[wishes[i].band] = find(wishes[i], wishes.first(i));
            }
            for (size_t band = 0; band < kMaxBands; ++band) {
                if (!is_wanted[band]) {
                    boxes_[band] = {};
                    last_[band] = kNone;
                }
            }
        }

        /** the place of a label; empty if the band has none */
        [[nodiscard]] const juce::Rectangle<float>& getBox(const size_t band) const { return boxes_[band]; }

    private:
        static constexpr size_t kNone = 1000;
        // what is worse is more expensive
        static constexpr float kOnWriting = 60.f, kOnPanel = 60.f, kOnLabel = 20.f, kOnDot = 8.f;
        /** a label only goes somewhere else if that is so much better, so that it does not jump to and fro */
        static constexpr float kStay = .7f;

        std::array<juce::Rectangle<float>, kMaxBands> boxes_{};
        std::array<size_t, kMaxBands> last_ = [] {
            std::array<size_t, kMaxBands> none{};
            none.fill(kNone);
            return none;
        }();

        /** more the more of the box is covered, and at once a good part of it */
        [[nodiscard]] static float getCost(const juce::Rectangle<float> box, const juce::Rectangle<float> other,
                                           const float cost) {
            const auto both = box.getIntersection(other);
            return both.isEmpty() ? 0.f
                : cost * (1.f + both.getWidth() * both.getHeight() / (box.getWidth() * box.getHeight()));
        }

        [[nodiscard]] juce::Rectangle<float> find(const LabelWish& wish, const std::span<const LabelWish> placed) {
            const auto width = (std::max(wish.width / text_unit, look::kLabelMinWidth) + look::kLabelSpace) * text_unit;
            const juce::Rectangle<float> size(width, kHeight * text_unit);
            const auto direction = wish.up ? -1.f : 1.f;
            const auto distance = look::kLabelDistance * text_unit, step = look::kLabelStep * text_unit;
            const auto aside = look::kDotSelectedRadius * unit + look::kLabelPanelGap * text_unit + width * .5f;
            const auto dot = juce::Rectangle<float>(2.f * look::kDotRadius * unit, 2.f * look::kDotRadius * unit)
                .withCentre(wish.dot);

            juce::Rectangle<float> best;
            auto best_cost = 1e9f;
            size_t number{0}, best_number{0};
            const auto consider = [&](const juce::Point<float> centre, const float price) {
                const auto wanted = size.withCentre(centre);
                const auto box = wanted.constrainedWithin(area);
                auto cost = price + std::abs(box.getY() - wanted.getY()) / step + getCost(box, dot, kOnDot);
                for (const auto& other : written) {
                    cost += getCost(box, other, kOnWriting);
                }
                if (!wish.hidden) {
                    cost += getCost(box, panel, kOnPanel);
                }
                for (const auto& other : placed) {
                    cost += getCost(box, boxes_[other.band], kOnLabel);
                }
                if (number == last_[wish.band]) {
                    cost -= kStay;
                }
                if (cost < best_cost) {
                    best_cost = cost;
                    best = box;
                    best_number = number;
                }
                ++number;
            };
            for (auto i = 0; i < 4; ++i) {
                consider(wish.dot.translated(0.f, direction * (distance + static_cast<float>(i) * step)),
                         static_cast<float>(i));
            }
            consider(wish.dot.translated(aside, 0.f), 1.5f);
            consider(wish.dot.translated(-aside, 0.f), 1.6f);
            for (auto i = 0; i < 4; ++i) {
                consider(wish.dot.translated(0.f, -direction * (distance + static_cast<float>(i) * step)),
                         (wish.either ? .5f : 2.f) + static_cast<float>(i));
            }
            for (const auto side : {1.f, -1.f}) {
                for (const auto up : {-1.f, 1.f}) {
                    consider(wish.dot.translated(side * aside, up * step), 3.5f);
                }
            }
            if (!wish.hidden && !panel.isEmpty()) {
                const auto gap = width * .5f + look::kLabelPanelGap * text_unit;
                const auto y = wish.dot.y + direction * distance;
                for (const auto x : {panel.getX() - gap, panel.getRight() + gap}) {
                    // the far side of the panel is too far away
                    consider({x, y}, .5f + std::max(std::abs(x - wish.dot.x) - aside, 0.f) / step);
                }
                const auto space = .5f * kHeight * text_unit + look::kLabelPanelGap * unit;
                for (const auto next : {panel.getY() - space, panel.getBottom() + space}) {
                    consider({wish.dot.x, next}, .5f + std::max(std::abs(next - wish.dot.y) - distance, 0.f) / step);
                }
            }
            last_[wish.band] = best_number;
            return best;
        }
    };
}
