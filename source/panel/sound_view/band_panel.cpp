// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "band_panel.hpp"

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace zlpanel::sound {
    namespace {
        constexpr float kGap = 8.f;
        constexpr float kSmallGap = 6.f;
        constexpr float kSentenceHeight = 22.f;
        constexpr float kRowHeight = 28.f;
        constexpr float kRowGap = 4.f;
        constexpr float kNameWidth = 80.f;
        constexpr float kNumberWidth = 76.f;
        constexpr float kShapeWidth = 112.f;
        /** the knob of a slider reaches this far past the end of its track */
        constexpr float kKnobRadius = 8.f;
        constexpr float kShadowMargin = 50.f;
        constexpr float kShadowBlur = 36.f;
        constexpr float kShadowY = 14.f;
        /** below this size nobody can read the text */
        constexpr float kMinUnit = .75f;
        constexpr float kDisabledAlpha = .45f;
        constexpr float kFadeScale = .94f;
        constexpr int kRefreshHz = 30;
        constexpr int kFadeHz = 60;

        const juce::String kAutoHelp{"Double-click for Auto"};

        constexpr std::array kSlidersOfAll{Field::kGain, Field::kFreq, Field::kWidth};
        constexpr std::array kSlidersOfDynamic{Field::kThreshold, Field::kAttack, Field::kRelease};

        /** what one press of an arrow key does, for BandEdit::change */
        constexpr double getKeyStep(const Field field) {
            switch (field) {
            case Field::kGain: return .5;
            case Field::kThreshold: return 1.0;
            case Field::kFreq: return 1.0 / 24.0;
            case Field::kWidth:
            case Field::kAttack:
            case Field::kRelease: return 1.0 / 8.0;
            }
            return 0.0;
        }

        /** the part of the parent in which the panel has to stay */
        juce::Rectangle<float> getArea(const SoundScale& scale) {
            const auto x = scale.getWidth() / SoundScale::kDesignWidth;
            const auto y = scale.getHeight() / SoundScale::kDesignHeight;
            return juce::Rectangle<float>::leftTopRightBottom(8.f * x, 66.f * y, scale.getWidth() - 8.f * x, 758.f * y);
        }

        float getPanelUnit(const SoundScale& scale) {
            const auto area = getArea(scale);
            const auto largest = std::min(area.getWidth() / look::kPanelWidth,
                                          area.getHeight() / look::kPanelHeightDynamic);
            return std::max(scale.getUnit(), std::min(kMinUnit, largest));
        }
    }

    // place

    PanelPlace PanelPlace::choose(const juce::Point<float> pointer, const float height,
                                  const juce::Rectangle<float> area, const float unit) {
        PanelPlace place{pointer, false, false, area, unit};
        const auto width = (look::kPanelDistance + look::kPanelWidth) * unit;
        const auto length = (height - look::kPanelOverlap) * unit;
        const auto right_room = area.getRight() - pointer.x, left_room = pointer.x - area.getX();
        const auto down_room = area.getBottom() - pointer.y, up_room = pointer.y - area.getY();
        // if it fits nowhere, it goes where there is more room
        place.left = width > right_room && (width <= left_room || left_room > right_room);
        place.up = length > down_room && (length <= up_room || up_room > down_room);
        return place;
    }

    juce::Rectangle<float> PanelPlace::getBox(const float height) const {
        const auto w = look::kPanelWidth * unit, h = height * unit;
        const auto distance = look::kPanelDistance * unit, overlap = look::kPanelOverlap * unit;
        const juce::Rectangle<float> box(left ? pointer.x - distance - w : pointer.x + distance,
                                         up ? pointer.y + overlap - h : pointer.y - overlap, w, h);
        return box.constrainedWithin(area);
    }

    float getDistance(const juce::Rectangle<float> box, const juce::Point<float> point) {
        return box.getConstrainedPoint(point).getDistanceFrom(point);
    }

    bool isPointerFarFromPanel(const juce::Rectangle<float> box, const juce::Point<float> pointer, const float unit) {
        return getDistance(box, pointer) > look::kPanelLeaveDistance * unit;
    }

    // panel

    BandPanel::BandPanel(BandEdit& edit) :
        edit_(edit),
        rows_{makeRow(Field::kGain), makeRow(Field::kFreq), makeRow(Field::kWidth),
              makeRow(Field::kThreshold), makeRow(Field::kAttack), makeRow(Field::kRelease)} {
        setVisible(false);
        setWantsKeyboardFocus(true);
        setFocusContainerType(FocusContainerType::focusContainer);

        delete_.onClick = [this] {
            finishTyping();
            const auto band = band_;
            close();
            edit_.remove(band);
        };
        hear_.onBegin = [this] {
            hear_.setToggleState(true, juce::dontSendNotification);
            juce::NullCheckedInvocation::invoke(onHear, band_);
        };
        hear_.onEnd = [this] {
            hear_.setToggleState(false, juce::dontSendNotification);
            juce::NullCheckedInvocation::invoke(onHearEnd);
        };
        on_.setToggleable(true);
        on_.setTitle("Band on");
        on_.onClick = [this] {
            finishTyping();
            edit_.setOn(band_, !values_.on);
            refresh();
        };
        dynamic_.setToggleable(true);
        dynamic_.onClick = [this] {
            finishTyping();
            edit_.setDynamic(band_, !values_.dynamic);
            refresh();
        };
        shape_.setTitle("Shape");
        shape_.setLookAndFeel(&menu_look_);
        shape_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        for (const auto shape : {Shape::kBell, Shape::kLowShelf, Shape::kHighShelf, Shape::kLowCut, Shape::kHighCut}) {
            shape_.addItem(getShapeName(shape), static_cast<int>(shape) + 1);
        }
        shape_.onChange = [this] {
            if (const auto id = shape_.getSelectedId(); id > 0) {
                finishTyping();
                edit_.setShape(band_, static_cast<Shape>(id - 1));
                refresh();
            }
        };

        // Tab goes through the controls in the same order on all sides of the pointer
        int order = 0;
        const auto add = [&](juce::Component& c) {
            addAndMakeVisible(c);
            c.setExplicitFocusOrder(++order);
        };
        add(delete_);
        add(hear_);
        add(on_);
        for (size_t i = 0; i < kFields; ++i) {
            if (i == kSlidersOfAll.size()) {
                add(shape_);
                add(dynamic_);
            }
            add(*rows_[i].number);
            add(*rows_[i].slider);
            rows_[i].slider->setExplicitFocusOrder(order - 1);
            rows_[i].number->setExplicitFocusOrder(order);
        }
        // a click anywhere in the panel ends typing
        addMouseListener(this, true);
    }

    BandPanel::~BandPanel() {
        removeMouseListener(this);
        onClose = nullptr;
        close();
        shape_.setLookAndFeel(nullptr);
    }

    BandPanel::Row BandPanel::makeRow(const Field field) {
        const auto range = getFieldRange(field);
        Row row{field, nullptr, std::make_unique<NumberBox>(), {}};
        row.slider = std::make_unique<PanelSlider>(PanelSlider::Access{
            [this, field] { return values_.get(field); },
            [this, field](const double value) {
                edit_.set(band_, field, value);
                refresh();
            },
            [this, field] { return values_.format(field); },
            [this, field](const juce::String& text) { typeValue(field, text); },
            range.low, range.high
        });
        const auto name = getFieldName(field);
        row.slider->setTitle(name);
        row.slider->onDragBegin = [this] { edit_.beginDrag(); };
        row.slider->onDragEnd = [this] { edit_.endDrag(); };
        row.slider->onMove = [this, field](const double position) {
            edit_.set(band_, field, positionToField(field, position));
            refresh();
        };
        row.slider->onKeyStep = [this, field](const int direction) {
            edit_.change(band_, field, direction * getKeyStep(field));
            refresh();
        };
        row.number->setTitle("Type " + name.toLowerCase());
        if (field == Field::kThreshold) {
            const auto set_auto = [this] {
                finishTyping();
                edit_.setThresholdAuto(band_);
                refresh();
            };
            row.slider->onDoubleClick = set_auto;
            row.number->onDoubleClick = set_auto;
            row.slider->setTooltip(kAutoHelp);
            row.slider->setDescription(kAutoHelp);
            row.number->setTooltip(kAutoHelp);
            row.number->setDescription(kAutoHelp);
        }
        row.number->onType = [this, field](const juce::String& text) { typeValue(field, text); };
        row.number->onLeave = [this] {
            // keys go to the view again
            if (isShowing()) {
                grabKeyboardFocus();
            }
        };
        return row;
    }

    void BandPanel::typeValue(const Field field, const juce::String& text) {
        if (field == Field::kThreshold && text.trim().equalsIgnoreCase("auto")) {
            edit_.setThresholdAuto(band_);
        } else if (const auto value = parseField(field, text.trim().trimCharactersAtEnd("rel"))) {
            edit_.type(band_, field, *value);
        }
        refresh();
    }

    void BandPanel::finishTyping() {
        for (const auto& row : rows_) {
            row.number->finish(true);
        }
    }

    void BandPanel::setScale(const SoundScale& scale) {
        const juce::Point pointer(place_.pointer.x * scale.getWidth() / scale_.getWidth(),
                                  place_.pointer.y * scale.getHeight() / scale_.getHeight());
        scale_ = scale;
        menu_look_.setUnit(getPanelUnit(scale_));
        if (is_open_) {
            choosePlace(pointer);
            place();
        }
    }

    void BandPanel::open(const size_t band, const juce::Point<float> pointer) {
        if (is_open_) {
            // the owner opens it somewhere else, so it does not hear that it closed
            const auto on_close = std::exchange(onClose, nullptr);
            close();
            onClose = on_close;
        }
        const auto values = edit_.read(band);
        if (!values.exists) {
            return;
        }
        band_ = band;
        values_ = values;
        is_open_ = true;
        choosePlace(pointer);
        showValues();
        place();
        tooltip_ = std::make_unique<juce::TooltipWindow>(getParentComponent());
        tooltip_->setLookAndFeel(&menu_look_);
        opened_at_ = juce::Time::getMillisecondCounter();
        setVisible(true);
        toFront(false);
        updateFade();
    }

    void BandPanel::close() {
        if (!is_open_) {
            return;
        }
        // first, because what follows may ask to close it again
        is_open_ = false;
        finishTyping();
        for (const auto& row : rows_) {
            row.slider->endDrag();
        }
        hear_.release();
        if (shape_.isPopupActive()) {
            shape_.hidePopup();
        }
        stopTimer();
        tooltip_ = nullptr;
        setVisible(false);
        juce::NullCheckedInvocation::invoke(onClose);
    }

    bool BandPanel::isFar(const juce::Point<float> pointer) const {
        return isPointerFarFromPanel(getBox(), pointer, place_.unit);
    }

    bool BandPanel::isBusy() const {
        return is_open_ && (hear_.isHeld() || shape_.isPopupActive() || std::ranges::any_of(rows_, [](const Row& row) {
            return row.slider->isDragging() || row.number->isTyping();
        }));
    }

    void BandPanel::refresh() {
        if (!is_open_) {
            return;
        }
        const auto values = edit_.read(band_);
        if (!values.exists) {
            close();
            return;
        }
        if (values == values_) {
            return;
        }
        const auto height = getDesignHeight();
        values_ = values;
        showValues();
        if (!juce::exactlyEqual(height, getDesignHeight())) {
            changeHeight();
            place();
        }
    }

    void BandPanel::choosePlace(const juce::Point<float> pointer) {
        place_ = PanelPlace::choose(pointer, getDesignHeight(), getArea(scale_), getPanelUnit(scale_));
        box_ = place_.getBox(getDesignHeight());
        rows_near_ = false;
    }

    void BandPanel::changeHeight() {
        const auto height = (look::kPanelHeightDynamic - look::kPanelHeight) * place_.unit;
        if (!values_.dynamic) {
            place_.up != rows_near_ ? box_.removeFromTop(height) : box_.removeFromBottom(height);
            rows_near_ = false;
            return;
        }
        const auto above = box_.withTop(box_.getY() - height), below = box_.withBottom(box_.getBottom() + height);
        const auto& away = place_.up ? above : below;
        const auto& towards = place_.up ? below : above;
        const auto fits = [this](const juce::Rectangle<float>& box) {
            return place_.area.expanded(.01f).contains(box);
        };
        rows_near_ = !fits(away) && fits(towards);
        box_ = rows_near_ ? towards : away.constrainedWithin(place_.area);
    }

    void BandPanel::setHearing(const bool hearing) {
        if (!hear_.isHeld()) {
            hear_.setToggleState(hearing, juce::dontSendNotification);
        }
    }

    float BandPanel::getDesignHeight() const {
        return values_.dynamic ? look::kPanelHeightDynamic : look::kPanelHeight;
    }

    int BandPanel::getMargin() const {
        return juce::roundToInt(kShadowMargin * place_.unit);
    }

    juce::Rectangle<float> BandPanel::getLocalBox() const {
        const auto margin = static_cast<float>(getMargin());
        return {margin, margin, look::kPanelWidth * place_.unit, getDesignHeight() * place_.unit};
    }

    void BandPanel::showValues() {
        setTitle(getPanelName(values_.getText()));
        on_.setButtonText(values_.on ? "On" : "Off");
        on_.setToggleState(values_.on, juce::dontSendNotification);
        on_.setComponentID(edit_.getParameterID(band_, BandPara::kFilterStatus));
        dynamic_.setEnabled(values_.hasGain());
        dynamic_.setToggleState(values_.dynamic, juce::dontSendNotification);
        dynamic_.setComponentID(edit_.getParameterID(band_, BandPara::kDynamicON));
        if (const auto shape = values_.getShape()) {
            shape_.setSelectedId(static_cast<int>(*shape) + 1, juce::dontSendNotification);
        } else {
            shape_.setSelectedId(0, juce::dontSendNotification);
            shape_.setText(getFilterTypeName(values_.type), juce::dontSendNotification);
        }
        shape_.setComponentID(edit_.getParameterID(band_, BandPara::kFilterType));

        for (const auto& row : rows_) {
            const auto enabled = values_.has(row.field);
            const auto id = edit_.getParameterID(band_, row.field);
            for (auto* c : std::initializer_list<juce::Component*>{row.slider.get(), row.number.get()}) {
                c->setEnabled(enabled);
                c->setAlpha(enabled ? 1.f : kDisabledAlpha);
                c->setComponentID(id);
            }
            row.slider->setPosition(fieldToPosition(row.field, values_.get(row.field)),
                                    row.field != Field::kThreshold
                                    || values_.threshold_kind != BandValues::Threshold::kAuto);
            row.number->show(values_.format(row.field));
        }
        repaint();
    }

    void BandPanel::place() {
        const auto& box = box_;
        const auto margin = getMargin();
        const auto local = getLocalBox();
        setTransform({});
        setBounds(juce::roundToInt(box.getX()) - margin, juce::roundToInt(box.getY()) - margin,
                  juce::roundToInt(local.getWidth()) + 2 * margin, juce::roundToInt(local.getHeight()) + 2 * margin);
        shadow_ = {};
        layOut();
        repaint();
    }

    void BandPanel::layOut() {
        const auto u = place_.unit;
        const auto inner = getLocalBox().reduced(look::kPanelPadding * u);
        const auto set = [](juce::Component& c, const juce::Rectangle<float> area) {
            c.setBounds(area.toNearestIntEdges());
        };
        // the groups from the pointer outwards; upwards they are stacked from the bottom
        auto rest = inner;
        const auto take = [&](const float height) {
            const auto group = place_.up ? rest.removeFromBottom(height * u) : rest.removeFromTop(height * u);
            place_.up ? rest.removeFromBottom(kGap * u) : rest.removeFromTop(kGap * u);
            return group;
        };

        const auto lay_out_rows = [&](const auto& fields) {
            auto group = take(3.f * kRowHeight + 2.f * kRowGap);
            for (const auto field : fields) {
                auto& row = rows_[static_cast<size_t>(field)];
                auto area = group.removeFromTop(kRowHeight * u);
                group.removeFromTop(kRowGap * u);
                row.name_area = area.removeFromLeft(kNameWidth * u);
                set(*row.number, area.removeFromRight(kNumberWidth * u));
                row.number->setUnit(u);
                set(*row.slider, area.expanded(kKnobRadius * u, 0.f));
                row.slider->setLook(u, kKnobRadius * u, field == Field::kGain ? .5 : 0.0,
                                    field == Field::kGain ? look::getBandColour(band_) : look::kSliderFill);
            }
        };
        if (values_.dynamic && rows_near_) {
            lay_out_rows(kSlidersOfDynamic);
        }

        auto buttons = take(look::kButtonHeight);
        const auto shared = buttons.getWidth() - 2.f * kSmallGap * u;
        const auto take_button = [&](const float part) {
            const auto width = shared * part / 3.f;
            const auto area = place_.left ? buttons.removeFromRight(width) : buttons.removeFromLeft(width);
            place_.left ? buttons.removeFromRight(kSmallGap * u) : buttons.removeFromLeft(kSmallGap * u);
            return area;
        };
        set(delete_, take_button(1.f));
        set(hear_, take_button(1.3f));
        set(on_, take_button(.7f));

        sentence_area_ = take(kSentenceHeight);
        lay_out_rows(kSlidersOfAll);

        auto shape = take(look::kButtonHeight);
        set(shape_, shape.removeFromLeft(kShapeWidth * u));
        set(dynamic_, shape.withTrimmedLeft(kSmallGap * u));
        shape_.lookAndFeelChanged();

        for (const auto field : kSlidersOfDynamic) {
            const auto& row = rows_[static_cast<size_t>(field)];
            row.slider->setVisible(values_.dynamic);
            row.number->setVisible(values_.dynamic);
        }
        if (values_.dynamic && !rows_near_) {
            lay_out_rows(kSlidersOfDynamic);
        }
        for (auto* button : std::initializer_list<PanelButton*>{&delete_, &hear_, &on_, &dynamic_}) {
            button->setUnit(u);
        }
    }

    void BandPanel::updateFade() {
        const auto time = static_cast<float>(juce::Time::getMillisecondCounter() - opened_at_)
            / static_cast<float>(look::kPanelFadeMs);
        if (reduced_motion_ || time >= 1.f || !isShowing()) {
            setAlpha(1.f);
            setTransform({});
            startTimerHz(kRefreshHz);
            return;
        }
        const auto progress = 1.f - (1.f - time) * (1.f - time);
        const auto box = getBox();
        const auto scale = kFadeScale + (1.f - kFadeScale) * progress;
        setAlpha(progress);
        // it grows out of the corner that is nearest to the pointer
        setTransform(juce::AffineTransform::scale(scale, scale, place_.left ? box.getRight() : box.getX(),
                                                  place_.up ? box.getBottom() : box.getY()));
        startTimerHz(kFadeHz);
    }

    void BandPanel::timerCallback() {
        updateFade();
        refresh();
    }

    void BandPanel::paint(juce::Graphics& g) {
        const auto box = getLocalBox();
        const auto corner = look::kPanelCorner * place_.unit;
        const auto pixels = juce::jmax(1.f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const auto width = juce::roundToInt(static_cast<float>(getWidth()) * pixels);
        const auto height = juce::roundToInt(static_cast<float>(getHeight()) * pixels);
        if (shadow_.getWidth() != width || shadow_.getHeight() != height) {
            // the blur takes long, so it is done once
            shadow_ = juce::Image(juce::Image::ARGB, width, height, true);
            juce::Graphics sg(shadow_);
            sg.addTransform(juce::AffineTransform::scale(pixels));
            juce::Path path;
            path.addRoundedRectangle(box, corner);
            juce::DropShadow(look::kPanelShadow, juce::roundToInt(kShadowBlur * place_.unit),
                             {0, juce::roundToInt(kShadowY * place_.unit)}).drawForPath(sg, path);
        }
        g.drawImage(shadow_, getLocalBounds().toFloat());
        g.setColour(look::kPanelOutline);
        g.fillRoundedRectangle(box.expanded(1.f), corner + 1.f);
        g.setColour(look::kBar);
        g.fillRoundedRectangle(box, corner);

        const auto size = look::kFontSize * place_.unit;
        for (const auto& row : rows_) {
            if (row.slider->isVisible()) {
                g.setColour(look::kTextRow.withMultipliedAlpha(values_.has(row.field) ? 1.f : kDisabledAlpha));
                font_->draw(g, getFieldName(row.field), row.name_area.getX(), row.name_area.getCentreY(), size,
                            SoundFont::Weight::kRegular);
            }
        }
        g.setColour(values_.on ? look::getBandColour(band_) : look::kTextRow);
        const auto sentence = font_->getLine(values_.getSentence(), size, SoundFont::Weight::kSemiBold);
        // a long one is made narrower
        const auto narrower = std::min(1.f, sentence_area_.getWidth() / std::max(sentence.width, 1.f));
        sentence.fill(g, juce::AffineTransform::scale(narrower, 1.f)
            .translated(sentence_area_.getX(), sentence_area_.getCentreY()));
    }

    void BandPanel::paintOverChildren(juce::Graphics& g) {
        const auto* focused = getCurrentlyFocusedComponent();
        if (!is_ring_visible_ || focused == nullptr || focused == this || !isParentOf(focused)
            || dynamic_cast<const NumberBox*>(focused) != nullptr) {
            return;
        }
        const auto width = 2.f * place_.unit;
        g.setColour(look::kFocus);
        // a slider already has room for its knob on both sides
        const auto x = dynamic_cast<const PanelSlider*>(focused) != nullptr ? 0.f : width;
        g.drawRoundedRectangle(getLocalArea(focused, focused->getLocalBounds()).toFloat().expanded(x, width),
                               (look::kButtonCorner + 1.f) * place_.unit, width);
    }

    bool BandPanel::hitTest(const int x, const int y) {
        return getLocalBox().contains(static_cast<float>(x), static_cast<float>(y));
    }

    bool BandPanel::keyPressed(const juce::KeyPress& key) {
        if (key.isKeyCode(juce::KeyPress::escapeKey)) {
            close();
            return true;
        }
        return false;
    }

    void BandPanel::mouseDown(const juce::MouseEvent& e) {
        if (dynamic_cast<NumberBox*>(e.eventComponent) == nullptr) {
            finishTyping();
            if (isShowing() && dynamic_cast<NumberBox*>(getCurrentlyFocusedComponent()) != nullptr) {
                grabKeyboardFocus();
            }
        }
    }

    void BandPanel::focusOfChildComponentChanged(const FocusChangeType cause) {
        is_ring_visible_ = cause == focusChangedByTabKey;
        repaint();
    }

    std::unique_ptr<juce::AccessibilityHandler> BandPanel::createAccessibilityHandler() {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
    }
}
