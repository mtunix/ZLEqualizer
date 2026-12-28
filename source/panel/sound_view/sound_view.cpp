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
        const juce::String kOriginalHint{"Original is on. Changes are not heard."};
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
        updateLabels();
        repaintSound();
        return true;
    }

    void SoundView::setState(const ViewState& state) {
        if (state == state_) {
            return;
        }
        const auto is_only_tag = state.isSameWithoutTag(state_);
        state_ = state;
        const auto last_tag = tag_box_;
        updateTag();
        if (is_only_tag) {
            // the pointer moves often
            for (const auto& box : {last_tag, tag_box_}) {
                repaint(box.getSmallestIntegerContainer());
            }
            return;
        }
        updateLabels();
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
        updateLabels();
        repaintSound();
    }

    juce::Rectangle<float> SoundView::getHelpBox() const {
        return state_.original ? hint_box_ : state_.show_help ? help_box_ : juce::Rectangle<float>();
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

    void SoundView::repaintSound() {
        // the ring of a selected dot, the head of an arrow, the text of a label
        const auto margin = (look::kDotSelectedRadius + look::kDotRingWidth) * unit_ + 1.f;
        auto highest = std::min(*std::ranges::min_element(before_), *std::ranges::min_element(after_));
        for (size_t band = 0; band < kMaxBands; ++band) {
            if (dots_[band].exists) {
                highest = std::min(highest, dots_[band].y);
            }
            if (const auto& box = places_.getBox(band); !box.isEmpty()) {
                highest = std::min(highest, box.getY());
            }
        }
        highest = std::max(highest - margin, scale_.getPlotTop());
        const auto top = static_cast<int>(std::floor(std::min(highest, highest_)));
        const auto bottom = static_cast<int>(std::ceil(scale_.getBaseline() + margin));
        highest_ = highest;
        repaint(0, top, getWidth(), bottom - top);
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

    void SoundView::updateLabelText(const size_t band) {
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
            && std::abs(label.unit - text_unit_) < 1e-4f) {
            return;
        }
        label.text = text;
        label.unit = text_unit_;
        label.pixels = 0.f;
        label.lines = {font_->getLine(text.first, look::kFontLabel * text_unit_, SoundFont::Weight::kSemiBold),
                       font_->getLine(text.second, look::kFontLabelSecond * text_unit_, SoundFont::Weight::kMedium)};
        label.width = std::max(label.lines[0].width, label.lines[1].width);
    }

    void SoundView::updateLabelImage(const size_t band, const float pixels) {
        auto& label = labels_[band];
        if (std::abs(label.pixels - pixels) < 1e-4f) {
            return;
        }
        label.pixels = pixels;
        const auto margin = look::kLabelOutlineWidth * text_unit_;
        const auto width = label.width + 2.f * margin;
        const auto height = 2.f * (look::kLabelLineOffset + look::kFontLabel) * text_unit_;
        label.image = juce::Image(juce::Image::ARGB, static_cast<int>(std::ceil(width * pixels)),
                                  static_cast<int>(std::ceil(height * pixels)), true);
        juce::Graphics g(label.image);
        g.addTransform(juce::AffineTransform::scale(pixels));
        const juce::PathStrokeType outline(look::kLabelOutlineWidth * text_unit_, juce::PathStrokeType::curved);
        for (size_t i = 0; i < label.lines.size(); ++i) {
            const auto& line = label.lines[i];
            const auto transform = juce::AffineTransform::translation(
                (width - line.width) * .5f,
                height * .5f + (i == 0 ? -1.f : 1.f) * look::kLabelLineOffset * text_unit_);
            g.setColour(look::kLabelOutline);
            g.strokePath(line.path, outline, transform);
            g.setColour(i == 0 ? look::getBandColour(band) : look::kTextSecondary);
            line.fill(g, transform);
        }
    }

    void SoundView::updateLabels() {
        const auto& frame = getFrame();
        std::array<LabelWish, kMaxBands> wishes;
        size_t count{0};
        for (size_t band = 0; band < kMaxBands; ++band) {
            const auto& info = frame.bands[band];
            if (frame.original || !info.exists || !info.on || static_cast<int>(band) == state_.dragged) {
                continue;
            }
            updateLabelText(band);
            const juce::Point dot(dots_[band].x, dots_[band].y);
            wishes[count++] = {band, dot, labels_[band].width, isUp(info),
                               zldsp::filter::isGainFilter(info.type) && std::abs(info.gain) < .05f,
                               static_cast<int>(band) != state_.selected && state_.covered.contains(dot)};
        }
        std::stable_sort(wishes.begin(), wishes.begin() + static_cast<std::ptrdiff_t>(count),
                         [](const LabelWish& a, const LabelWish& b) { return a.dot.x < b.dot.x; });

        // the space between two labels is not needed at the edges
        const auto space = look::kLabelSpace * .5f * text_unit_;
        places_.unit = unit_;
        places_.text_unit = text_unit_;
        places_.area = juce::Rectangle<float>::leftTopRightBottom(
            look::kLabelMarginLeft * unit_ - space, scale_.getPlotTop() + 2.f * unit_,
            scale_.getWidth() - look::kLabelMarginRight * unit_ + space, scale_.getBaseline() - 2.f * unit_);
        places_.written = {legend_box_, getHelpBox()};
        places_.panel = state_.covered;
        places_.update(std::span(wishes).first(count));
    }

    void SoundView::paintLabels(juce::Graphics& g) {
        const auto pixels = std::max(g.getInternalContext().getPhysicalPixelScaleFactor(), .1f);
        for (size_t band = 0; band < kMaxBands; ++band) {
            const auto& box = places_.getBox(band);
            if (box.isEmpty()) {
                continue;
            }
            updateLabelImage(band, pixels);
            const auto& image = labels_[band].image;
            // on whole pixels, so that the text stays sharp
            const auto snap = [pixels](const float middle, const int size) {
                return std::round(middle * pixels - static_cast<float>(size) * .5f) / pixels;
            };
            g.setOpacity(1.f);
            g.drawImageTransformed(image, juce::AffineTransform::scale(1.f / pixels).translated(
                snap(box.getCentreX(), image.getWidth()), snap(box.getCentreY(), image.getHeight())));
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
        const auto get_box = [this](const float left, const float width, const float y, const float size) {
            return juce::Rectangle<float>(width, 1.5f * size * text_unit_).withCentre({left + width * .5f, y});
        };
        legend_box_ = get_box(look::kLegendX * unit_, x - (look::kLegendX * unit_ + look::kLegendGap * text_unit_),
                              top + look::kLegendTextY * unit_, look::kFontTag);

        // the help is in the middle, or beside the legend if there is too little room, or not there at all
        help_text_.clear();
        help_box_ = {};
        const auto large = font_->getFont(look::kFontHelp * text_unit_);
        const auto place = [&](juce::GlyphArrangement& text, juce::Rectangle<float>& box, const juce::String& words,
                               const bool is_needed) {
            const auto width = juce::GlyphArrangement::getStringWidth(large, words);
            auto left = std::max((scale_.getWidth() - width) * .5f, x);
            auto y = top + look::kHelpY * unit_;
            if (left + width > scale_.getWidth()) {
                if (!is_needed) {
                    return;
                }
                left = look::kLegendX * unit_;
                y = top + look::kLegendTextY * unit_ + (look::kHintY - look::kLegendTextY) * text_unit_;
            }
            addLine(text, large, words, left, y);
            box = get_box(left, width, y, look::kFontHelp);
        };
        place(help_text_, help_box_, kHelp, false);
        // this has to be said in a small window, too, if need be below the legend
        hint_text_.clear();
        place(hint_text_, hint_box_, kOriginalHint, true);
    }

    void SoundView::paintLegend(juce::Graphics& g) const {
        const auto clip = g.getClipBounds().toFloat();
        if (clip.getBottom() > scale_.getBaseline()) {
            g.setColour(look::kTextFreq);
            still_text_.draw(g);
        }
        if (const auto help = getHelpBox(); clip.intersects(help)) {
            g.setColour(state_.original ? look::kText : look::kTextSecondary);
            (state_.original ? hint_text_ : help_text_).draw(g);
        }
        if (!clip.intersects(legend_box_)) {
            return;
        }
        g.setColour(look::kTextSecondary);
        legend_text_.draw(g);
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
        tag_box_ = {};
        if (state_.tag.isEmpty()) {
            return;
        }
        const auto font = font_->getFont(look::kFontTag * text_unit_);
        const auto width = juce::GlyphArrangement::getStringWidth(font, state_.tag)
            + 2.f * look::kTagPadding * text_unit_;
        addLine(tag_text_, font, state_.tag, look::kTagPadding * text_unit_, look::kTagHeight * .5f * text_unit_);

        const auto margin = look::kButtonCorner * unit_;
        const auto area = juce::Rectangle<float>::leftTopRightBottom(
            margin, scale_.getPlotTop() + 6.f * unit_, std::max(scale_.getWidth() - margin, margin + width),
            scale_.getBaseline());
        const auto at = [&](const float offset) {
            return juce::Rectangle<float>(state_.pointer.x + look::kTagOffsetX * text_unit_,
                                          state_.pointer.y + offset * text_unit_, width,
                                          look::kTagHeight * text_unit_).constrainedWithin(area);
        };
        const auto covers = [this](const juce::Rectangle<float>& box) {
            return box.intersects(legend_box_) || box.intersects(getHelpBox());
        };
        tag_box_ = at(look::kTagOffsetY);
        if (covers(tag_box_)) {
            tag_box_ = at(look::kTagOffsetBelow);
        }
        if (covers(tag_box_)) {
            // the pointer is still above the text
            tag_box_.setY(std::max(legend_box_.getBottom(), getHelpBox().getBottom()) + margin * .5f);
        }
    }

    void SoundView::paintTag(juce::Graphics& g) const {
        if (tag_box_.isEmpty()) {
            return;
        }
        g.setColour(state_.tag_light ? look::kButtonPressed : look::kButton);
        g.fillRoundedRectangle(tag_box_, look::kTagCorner * text_unit_);
        g.setColour(state_.tag_light ? look::kButtonPressedText : look::kText);
        tag_text_.draw(g, juce::AffineTransform::translation(tag_box_.getX(), tag_box_.getY()));
    }

    bool SoundView::isUp(const FrameBand& band) {
        return band.gain > 0.f;
    }

    bool SoundView::isWaiting(const FrameBand& band) {
        return std::abs(band.live_gain - band.waiting_gain) < .5f;
    }
}
