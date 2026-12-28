// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "sound_view.hpp"

namespace zlpanel::sound {
    namespace {
        constexpr auto kLast = kColumns - 1;
        /** the colour of the change is given at so many places and mixed between them */
        constexpr size_t kGradientStops = 160;

        const juce::String kHelp{"Push or pull the sound. Click a colour to adjust it. Hold still to listen."};
        constexpr std::array kLegend{"Before", "After", "Taken away", "Added"};

        void addLine(juce::GlyphArrangement& glyphs, const juce::Font& font, const juce::String& text, const float x,
                     const float y) {
            // .35 of the size is the way from the middle of a line to its baseline
            glyphs.addLineOfText(font, text, x, y + .35f * font.getHeightInPoints());
        }
    }

    SoundView::SoundView(SoundModel& model) :
        model_(model) {
        setOpaque(true);
        setInterceptsMouseClicks(false, false);
        updateHeights();
    }

    bool SoundView::refresh() {
        if (!model_.pull()) {
            return false;
        }
        updateHeights();
        repaint();
        return true;
    }

    void SoundView::setState(const ViewState& state) {
        if (state == state_) {
            return;
        }
        state_ = state;
        updateTag();
        repaint();
    }

    int SoundView::findBandAt(const juce::Point<float> point) const {
        return sound::findBandAt(point.x, point.y, scale_, dots_, before_, getFrame().change, getFrame().share);
    }

    int SoundView::findDotAt(const juce::Point<float> point) const {
        return sound::findDotAt(point.x, point.y, scale_, dots_);
    }

    void SoundView::resized() {
        scale_ = SoundScale(static_cast<float>(getWidth()), static_cast<float>(getHeight()));
        unit_ = scale_.getUnit();
        text_unit_ = std::max(unit_, look::kTextMinUnit);
        updateHeights();
        updateStillText();
        updateTag();
    }

    void SoundView::updateHeights() {
        const auto& frame = getFrame();
        for (size_t i = 0; i < kColumns; ++i) {
            before_[i] = scale_.levelToY(frame.before[i]);
            after_[i] = scale_.clampLineY(scale_.levelToY(frame.after[i]));
            now_[i] = std::max(after_[i], scale_.levelToY(frame.now[i]));
        }
        const auto margin = look::kDotRadius * unit_;
        for (size_t band = 0; band < kMaxBands; ++band) {
            const auto& info = frame.bands[band];
            dots_[band] = {std::clamp(scale_.freqToX(std::max(info.freq, 1.0)), margin,
                                      std::max(scale_.getWidth() - margin, margin)),
                           scale_.clampHandleY(scale_.levelToY(info.level)), info.exists};
        }
    }

    // shapes

    void SoundView::makeArea(const Heights& heights) {
        area_.clear();
        area_.startNewSubPath(0.f, scale_.getBaseline());
        area_.lineTo(0.f, heights.front());
        for (size_t i = 0; i < kColumns; ++i) {
            area_.lineTo(scale_.columnToX(i), heights[i]);
        }
        area_.lineTo(scale_.getWidth(), heights.back());
        area_.lineTo(scale_.getWidth(), scale_.getBaseline());
        area_.closeSubPath();
    }

    void SoundView::makeLine(const Heights& heights) {
        line_.clear();
        line_.startNewSubPath(0.f, heights.front());
        for (size_t i = 0; i < kColumns; ++i) {
            line_.lineTo(scale_.columnToX(i), heights[i]);
        }
        line_.lineTo(scale_.getWidth(), heights.back());
    }

    bool SoundView::makeRegion(const float sign) {
        // less than this cannot be seen
        const auto differs = [this, sign](const size_t i) { return (before_[i] - after_[i]) * sign > .02f; };
        const auto getX = [this](const size_t i) {
            return i == 0 ? 0.f : i == kLast ? scale_.getWidth() : scale_.columnToX(i);
        };
        region_.clear();
        size_t i = 0;
        while (i < kColumns) {
            if (!differs(i)) {
                ++i;
                continue;
            }
            auto end = i;
            while (end < kLast && differs(end + 1)) {
                ++end;
            }
            // from the last column without a change to the next one
            const auto from = i == 0 ? i : i - 1, to = std::min(end + 1, kLast);
            region_.startNewSubPath(getX(from), before_[from]);
            for (auto k = from + 1; k <= to; ++k) {
                region_.lineTo(getX(k), before_[k]);
            }
            for (auto k = to + 1; k-- > from;) {
                region_.lineTo(getX(k), sign > 0.f ? std::min(before_[k], after_[k]) : std::max(before_[k], after_[k]));
            }
            region_.closeSubPath();
            i = end + 1;
        }
        return !region_.isEmpty();
    }

    juce::ColourGradient SoundView::getGradient(const float sign, const float alpha) const {
        const auto& frame = getFrame();
        juce::ColourGradient gradient;
        gradient.point1 = {0.f, 0.f};
        gradient.point2 = {scale_.getWidth(), 0.f};
        juce::Colour last;
        for (size_t k = 0; k <= kGradientStops; ++k) {
            const auto position = static_cast<double>(k) / static_cast<double>(kGradientStops);
            const auto column = std::min(
                static_cast<size_t>(std::round(position * static_cast<double>(kColumns))), kLast);
            if (!(frame.change[column] * sign > 0.f) || frame.share.getStrongest(column) == kNoBand) {
                continue;
            }
            last = frame.share.getColour(column, alpha, state_.lit);
            if (gradient.getNumColours() == 0) {
                gradient.addColour(0.0, last);
            }
            gradient.addColour(position, last);
        }
        gradient.addColour(1.0, last);
        return gradient;
    }

    /**
     * the stripes of the taken-away area as one shape
     *
     * Each stripe is only as long as the area is there: drawing them across the whole picture and cutting them off
     * takes several times longer. The ends still have to be clipped to the area.
     */
    void SoundView::makeStripes() {
        stripes_.clear();
        const auto bottom = scale_.getBaseline();
        const auto step = look::kStripeStep * unit_;
        // the width along x of a line at 45 degrees
        const auto half = look::kStripeWidth * unit_ * juce::MathConstants<float>::sqrt2 * .5f;
        const auto bound = region_.getBounds();
        // a stripe with the number n meets the baseline at n * step and rises to the right
        const auto first = static_cast<int>(std::floor((bound.getX() + bound.getY() - bottom) / step)) - 1;
        const auto last = static_cast<int>(std::ceil((bound.getRight() + bound.getBottom() - bottom) / step)) + 1;
        for (auto n = first; n <= last; ++n) {
            const auto start = static_cast<float>(n) * step;
            const auto add = [&](const float x0, const float x1) {
                const auto y0 = bottom - (x0 - start), y1 = bottom - (x1 - start);
                stripes_.addQuadrilateral(x0 - half, y0, x0 + half, y0, x1 + half, y1, x1 - half, y1);
            };
            // only the columns where the stripe is as high as the area
            const auto from = scale_.xToColumn(start + bottom - bound.getBottom() - half);
            const auto to = scale_.xToColumn(start + bottom - bound.getY() + half);
            auto inside = false;
            auto x_in = 0.f;
            for (auto i = from > 0 ? from - 1 : from; i <= std::min(to + 1, kLast - 1); ++i) {
                const auto x0 = i == 0 ? 0.f : scale_.columnToX(i);
                const auto x1 = i + 1 == kLast ? scale_.getWidth() : scale_.columnToX(i + 1);
                const auto low = bottom - (x0 - start) + half, high = bottom - (x1 - start) - half;
                const auto crosses = (after_[i] > before_[i] || after_[i + 1] > before_[i + 1])
                    && high < std::max(after_[i], after_[i + 1]) && low > std::min(before_[i], before_[i + 1]);
                if (crosses && !inside) {
                    x_in = x0 - half;
                } else if (!crosses && inside) {
                    add(x_in, x0 + half);
                }
                inside = crosses;
            }
            if (inside) {
                add(x_in, scale_.columnToX(std::min(to + 2, kLast)) + half);
            }
        }
    }

    // painting

    void SoundView::paint(juce::Graphics& g) {
        g.fillAll(look::kBackground);
        {
            const juce::Graphics::ScopedSaveState saved(g);
            const auto top = scale_.getPlotTop();
            g.reduceClipRegion(juce::Rectangle<float>(0.f, top, scale_.getWidth(), scale_.getBaseline() - top)
                                   .toNearestInt());
            paintSound(g);
            paintChange(g);
            paintLines(g);
            paintArrows(g);
        }
        paintDots(g);
        paintLegend(g);
        paintLabels(g);
        paintTag(g);
    }

    void SoundView::paintSound(juce::Graphics& g) {
        const auto playing = getFrame().playing;
        makeArea(after_);
        g.setColour(playing ? look::kSoundPlaying : look::kSoundStopped);
        g.fillPath(area_);
        if (playing) {
            makeArea(now_);
            g.setColour(look::kSoundNow);
            g.fillPath(area_);
        }
        if (state_.listening > 0.0) {
            const auto x = scale_.freqToX(state_.listening);
            const auto half = look::kListenHalfWidth * unit_;
            juce::ColourGradient glow(look::kListen.withAlpha(0.f), x - half, 0.f,
                                      look::kListen.withAlpha(0.f), x + half, 0.f, false);
            glow.addColour(.5, look::kListen.withAlpha(look::kListenAlpha));
            makeArea(after_);
            g.setGradientFill(glow);
            g.fillPath(area_);
        }
    }

    void SoundView::paintChange(juce::Graphics& g) {
        if (makeRegion(-1.f)) {
            g.setGradientFill(getGradient(-1.f, look::kTakenAwayAlpha));
            g.fillPath(region_);
            const juce::Graphics::ScopedSaveState saved(g);
            makeStripes();
            g.reduceClipRegion(region_);
            g.setGradientFill(getGradient(-1.f, look::kStripeAlpha));
            g.fillPath(stripes_);
        }
        if (makeRegion(1.f)) {
            g.setGradientFill(getGradient(1.f, look::kAddedAlpha));
            g.fillPath(region_);
        }
    }

    void SoundView::paintLines(juce::Graphics& g) {
        makeLine(before_);
        const std::array dashes{look::kBeforeDashes[0] * unit_, look::kBeforeDashes[1] * unit_};
        dashes_.clear();
        juce::PathStrokeType(look::kBeforeWidth * unit_, juce::PathStrokeType::curved)
            .createDashedStroke(dashes_, line_, dashes.data(), static_cast<int>(dashes.size()));
        g.setColour(look::kBeforeLine);
        g.fillPath(dashes_);

        makeLine(after_);
        g.setColour(look::kAfterLine);
        g.strokePath(line_, juce::PathStrokeType(look::kAfterWidth * unit_, juce::PathStrokeType::curved));
    }

    void SoundView::paintArrows(juce::Graphics& g) const {
        const auto& frame = getFrame();
        if (frame.original) {
            return;
        }
        g.setColour(look::kAfterLine);
        for (size_t band = 0; band < kMaxBands; ++band) {
            const auto& info = frame.bands[band];
            if (!info.exists || !info.on || std::abs(info.gain) < look::kArrowMinDb) {
                continue;
            }
            const auto x = dots_[band].x;
            const auto column = scale_.xToColumn(x);
            const auto follows = info.dynamic && frame.playing;
            const auto direction = isUp(info) ? -1.f : 1.f;
            const auto start = before_[column];
            const auto tip = follows ? after_[column] - direction * look::kArrowGapDynamic * unit_
                                     : dots_[band].y - direction * look::kArrowGap * unit_;
            if ((tip - start) * direction < look::kArrowMinLength * unit_) {
                continue;
            }
            const auto neck = tip - direction * look::kArrowHeadLength * unit_;
            const auto half = look::kArrowHeadHalfWidth * unit_, line = look::kArrowWidth * unit_ * .5f;
            // the line reaches a little into the head
            const auto end = tip - direction * 5.f * unit_;
            juce::Path arrow;
            arrow.addRectangle(juce::Rectangle<float>(juce::Point<float>(x - line, start),
                                                      juce::Point<float>(x + line, end)));
            g.fillPath(arrow);
            arrow.clear();
            arrow.addTriangle(x - half, neck, x + half, neck, x, tip);
            g.fillPath(arrow);
        }
    }

    void SoundView::paintDots(juce::Graphics& g) const {
        const auto& frame = getFrame();
        for (size_t band = 0; band < kMaxBands; ++band) {
            const auto& info = frame.bands[band];
            if (!info.exists) {
                continue;
            }
            const auto alpha = frame.original ? look::kDotOriginalAlpha
                : !info.on ? look::kDotOffAlpha
                : info.dynamic && frame.playing && isWaiting(info) ? look::kDotWaitingAlpha : 1.f;
            const auto selected = static_cast<int>(band) == state_.selected;
            const auto radius = (selected ? look::kDotSelectedRadius : look::kDotRadius) * unit_;
            const auto circle = juce::Rectangle<float>(2.f * radius, 2.f * radius)
                .withCentre({dots_[band].x, dots_[band].y});
            g.setColour(look::kBackground.withMultipliedAlpha(alpha));
            g.drawEllipse(circle, look::kDotOutlineWidth * unit_);
            g.setColour(look::getBandColour(band).withMultipliedAlpha(alpha));
            g.fillEllipse(circle);
            if (selected) {
                g.setColour(look::kFocus.withMultipliedAlpha(alpha));
                g.drawEllipse(circle, look::kDotRingWidth * unit_);
            }
        }
    }

    void SoundView::updateLabel(const size_t band, const float pixels) {
        const auto& frame = getFrame();
        const auto& info = frame.bands[band];
        const auto live = info.dynamic && frame.playing ? std::optional<double>(info.live_gain) : std::nullopt;
        auto text = getBandLabel(getBandText(info), live);
        if (!zldsp::filter::isGainFilter(info.type) && !zldsp::filter::isPass(info.type)) {
            // a gain says nothing about these
            text.first = zlp::PFilterType::kChoices[static_cast<int>(info.type)];
        }
        auto& label = labels_[band];
        if (label.text.first == text.first && label.text.second == text.second
            && std::abs(label.unit - text_unit_) < 1e-4f && std::abs(label.pixels - pixels) < 1e-4f) {
            return;
        }
        label.text = text;
        label.unit = text_unit_;
        label.pixels = pixels;
        const auto first = font_->getLine(text.first, look::kFontLabel * text_unit_, SoundFont::Weight::kSemiBold);
        const auto second = font_->getLine(text.second, look::kFontLabelSecond * text_unit_,
                                           SoundFont::Weight::kMedium);
        label.width = first.width;

        const auto margin = look::kLabelOutlineWidth * text_unit_;
        const auto width = std::max(first.width, second.width) + 2.f * margin;
        const auto height = 2.f * (look::kLabelLineOffset + look::kFontLabel) * text_unit_;
        label.image = juce::Image(juce::Image::ARGB, static_cast<int>(std::ceil(width * pixels)),
                                  static_cast<int>(std::ceil(height * pixels)), true);
        juce::Graphics g(label.image);
        g.addTransform(juce::AffineTransform::scale(pixels));
        const juce::PathStrokeType outline(look::kLabelOutlineWidth * text_unit_, juce::PathStrokeType::curved);
        for (const auto& [line, colour, side] : {std::tuple{&first, look::getBandColour(band), -1.f},
                                                 std::tuple{&second, look::kTextSecondary, 1.f}}) {
            const auto transform = juce::AffineTransform::translation(
                (width - line->width) * .5f, height * .5f + side * look::kLabelLineOffset * text_unit_);
            g.setColour(look::kLabelOutline);
            g.strokePath(line->path, outline, transform);
            g.setColour(colour);
            line->fill(g, transform);
        }
    }

    void SoundView::paintLabels(juce::Graphics& g) {
        const auto& frame = getFrame();
        if (frame.original) {
            return;
        }
        std::array<size_t, kMaxBands> order{};
        size_t count{0};
        for (size_t band = 0; band < kMaxBands; ++band) {
            if (frame.bands[band].exists && frame.bands[band].on && static_cast<int>(band) != state_.dragged) {
                order[count++] = band;
            }
        }
        std::stable_sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(count),
                         [&frame](const size_t a, const size_t b) {
                             return frame.bands[a].freq < frame.bands[b].freq;
                         });

        const auto pixels = std::max(g.getInternalContext().getPhysicalPixelScaleFactor(), .1f);
        std::array<juce::Point<float>, kMaxBands> placed;
        const auto& covered = state_.covered;
        for (size_t i = 0; i < count; ++i) {
            const auto band = order[i];
            updateLabel(band, pixels);
            const auto& label = labels_[band];
            const auto width = std::max(label.width, look::kLabelMinWidth * text_unit_);
            const auto direction = isUp(frame.bands[band]) ? -1.f : 1.f;
            const auto left = width * .5f + look::kLabelMarginLeft * unit_;
            const auto right = scale_.getWidth() - width * .5f - look::kLabelMarginRight * unit_;
            auto x = std::clamp(dots_[band].x, left, std::max(right, left));
            auto y = dots_[band].y + direction * look::kLabelDistance * text_unit_;
            const auto half = 20.f * text_unit_, side = 6.f * text_unit_;
            if (static_cast<int>(band) == state_.selected && !covered.isEmpty()
                && y + half > covered.getY() && y - half < covered.getBottom()
                && x + width * .5f + side > covered.getX() && x - width * .5f - side < covered.getRight()) {
                const auto gap = width * .5f + look::kLabelPanelGap * text_unit_;
                x = state_.covered_left ? covered.getRight() + gap : covered.getX() - gap;
            }
            for (size_t k = 0; k < i; ++k) {
                if (std::abs(placed[k].x - x) < look::kLabelNearX * text_unit_
                    && std::abs(placed[k].y - y) < look::kLabelNearY * text_unit_) {
                    y = placed[k].y + direction * look::kLabelStep * text_unit_;
                }
            }
            placed[i] = {x, y};

            // on whole pixels, so that the text stays sharp
            const auto snap = [pixels](const float middle, const int size) {
                return std::round(middle * pixels - static_cast<float>(size) * .5f) / pixels;
            };
            g.setOpacity(1.f);
            g.drawImageTransformed(label.image, juce::AffineTransform::scale(1.f / pixels).translated(
                snap(x, label.image.getWidth()), snap(y, label.image.getHeight())));
        }
    }

    void SoundView::updateStillText() {
        // frequency numbers
        still_text_.clear();
        const auto small = font_->getFont(look::kFontFreq * text_unit_);
        const auto tick_y = look::kFreqTextY * scale_.getHeight() / SoundScale::kDesignHeight;
        for (const auto& tick : SoundScale::kTicks) {
            const auto half = juce::GlyphArrangement::getStringWidth(small, tick.text) * .5f;
            addLine(still_text_, small, tick.text, scale_.freqToX(tick.freq) - half, tick_y);
        }

        // legend
        legend_text_.clear();
        const auto top = scale_.getPlotTop() - look::kBarHeight * unit_;
        const auto font = font_->getFont(look::kFontTag * text_unit_);
        auto x = look::kLegendX * unit_;
        for (size_t i = 0; i < kLegend.size(); ++i) {
            legend_x_[i] = x;
            x += (look::kLegendSwatchWidth + look::kLegendTextGap) * text_unit_;
            addLine(legend_text_, font, kLegend[i], x, top + look::kLegendTextY * unit_);
            x += juce::GlyphArrangement::getStringWidth(font, kLegend[i]) + look::kLegendGap * text_unit_;
        }

        // the help is in the middle, or beside the legend if there is too little room, or not there at all
        help_text_.clear();
        const auto large = font_->getFont(look::kFontHelp * text_unit_);
        const auto width = juce::GlyphArrangement::getStringWidth(large, kHelp);
        const auto help_x = std::max((scale_.getWidth() - width) * .5f, x);
        if (help_x + width <= scale_.getWidth()) {
            addLine(help_text_, large, kHelp, help_x, top + look::kHelpY * unit_);
        }
    }

    void SoundView::paintLegend(juce::Graphics& g) const {
        g.setColour(look::kTextFreq);
        still_text_.draw(g);

        g.setColour(look::kTextSecondary);
        legend_text_.draw(g);
        if (state_.show_help) {
            help_text_.draw(g);
        }
        const auto y = scale_.getPlotTop() + (look::kLegendY - look::kBarHeight) * unit_;
        const auto width = look::kLegendSwatchWidth * text_unit_, height = look::kLegendSwatchHeight * text_unit_;
        const auto thin = 2.f * text_unit_;
        g.setColour(look::kBeforeLine);
        // two dashes with a gap that is as long
        for (const auto part : {0.f, 2.f}) {
            g.fillRect(juce::Rectangle<float>(legend_x_[0] + part * width / 3.f, y - thin * .5f, width / 3.f, thin));
        }
        g.setColour(look::kAfterLine);
        g.fillRoundedRectangle(legend_x_[1], y - 1.5f * text_unit_, width, 3.f * text_unit_, 1.5f * text_unit_);

        juce::Path swatch;
        swatch.addRoundedRectangle(legend_x_[2], y - height * .5f, width, height, thin);
        g.setColour(look::kLegendStripeGap);
        g.fillPath(swatch);
        {
            const juce::Graphics::ScopedSaveState saved(g);
            g.reduceClipRegion(swatch);
            // 2 px of 6, across the stripes
            const auto step = 6.f * juce::MathConstants<float>::sqrt2 * text_unit_;
            juce::Path stripes;
            for (auto x = legend_x_[2] - height; x < legend_x_[2] + width; x += step) {
                stripes.addQuadrilateral(x, y + height * .5f, x + step / 3.f, y + height * .5f,
                                         x + step / 3.f + height, y - height * .5f, x + height, y - height * .5f);
            }
            g.setColour(look::kLegendStripe);
            g.fillPath(stripes);
        }
        g.setColour(look::kLegendAdded);
        g.fillRoundedRectangle(legend_x_[3], y - height * .5f, width, height, thin);
    }

    void SoundView::updateTag() {
        tag_text_.clear();
        tag_width_ = 0.f;
        if (state_.tag.isEmpty()) {
            return;
        }
        const auto font = font_->getFont(look::kFontTag * text_unit_);
        tag_width_ = juce::GlyphArrangement::getStringWidth(font, state_.tag) + 2.f * look::kTagPadding * text_unit_;
        addLine(tag_text_, font, state_.tag, look::kTagPadding * text_unit_, look::kTagHeight * .5f * text_unit_);
    }

    void SoundView::paintTag(juce::Graphics& g) const {
        if (state_.tag.isEmpty()) {
            return;
        }
        const auto margin = look::kButtonCorner * unit_;
        const auto x = std::clamp(state_.pointer.x + look::kTagOffsetX * text_unit_, margin,
                                  std::max(scale_.getWidth() - tag_width_ - margin, margin));
        const auto height = look::kTagHeight * text_unit_;
        const auto y = std::clamp(state_.pointer.y + look::kTagOffsetY * text_unit_, scale_.getPlotTop() + 6.f * unit_,
                                  scale_.getBaseline() - height);
        g.setColour(state_.tag_light ? look::kButtonPressed : look::kButton);
        g.fillRoundedRectangle(x, y, tag_width_, height, look::kTagCorner * text_unit_);
        g.setColour(state_.tag_light ? look::kButtonPressedText : look::kText);
        tag_text_.draw(g, juce::AffineTransform::translation(x, y));
    }

    bool SoundView::isUp(const FrameBand& band) {
        return band.gain > 0.f;
    }

    bool SoundView::isWaiting(const FrameBand& band) {
        return std::abs(band.live_gain - band.waiting_gain) < .5f;
    }
}
