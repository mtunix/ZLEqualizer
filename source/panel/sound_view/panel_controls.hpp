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
#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "input_state.hpp"
#include "sound_font.hpp"
#include "sound_look.hpp"

/**
 * the controls of the panel at the pointer: button, button to hold, slider, box for a number, menu; the top bar has
 * the same buttons
 *
 * They know nothing about bands. A right click never changes anything, because the host's parameter menu opens there.
 */
namespace zlpanel::sound {
    /** a button that is light while its toggle state is on */
    class PanelButton : public juce::Button {
    public:
        explicit PanelButton(const juce::String& text) :
            juce::Button(text) {
            setButtonText(text);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            // after a click, Space and Return still belong to the host
            setMouseClickGrabsKeyboardFocus(false);
        }

        void setUnit(const float unit) {
            unit_ = unit;
            repaint();
        }

        void mouseDown(const juce::MouseEvent& e) override {
            if (!e.mods.isPopupMenu()) {
                juce::Button::mouseDown(e);
            }
        }

        void mouseUp(const juce::MouseEvent& e) override {
            if (!e.mods.isPopupMenu()) {
                juce::Button::mouseUp(e);
            }
        }

        bool keyPressed(const juce::KeyPress& key) override {
            if (key == juce::KeyPress(juce::KeyPress::spaceKey) && isEnabled()) {
                triggerClick();
                return true;
            }
            return juce::Button::keyPressed(key);
        }

    protected:
        void paintButton(juce::Graphics& g, const bool highlighted, bool) override {
            const auto on = getToggleState();
            const auto alpha = isEnabled() ? 1.f : .4f;
            g.setColour((on ? look::kButtonPressed : highlighted ? look::kButtonHover : look::kButton)
                .withMultipliedAlpha(alpha));
            g.fillRoundedRectangle(getLocalBounds().toFloat(), look::kButtonCorner * unit_);
            g.setColour((on ? look::kButtonPressedText : look::kText).withMultipliedAlpha(alpha));
            const auto area = getLocalBounds().toFloat();
            font_->draw(g, getButtonText(), area.getCentreX(), area.getCentreY(), look::kFontSize * unit_,
                        SoundFont::Weight::kMedium, juce::Justification::horizontallyCentred);
        }

    private:
        juce::SharedResourcePointer<SoundFont> font_;
        float unit_{1.f};
    };

    /**
     * a button that does something for as long as it is held, with the mouse or with Space or Return
     *
     * onEnd always follows onBegin: also when the focus, the mouse or the window goes away.
     */
    class HoldButton final : public PanelButton, private juce::Timer {
    public:
        std::function<void()> onBegin, onEnd;

        explicit HoldButton(const juce::String& text) :
            PanelButton(text) {
        }

        ~HoldButton() override { release(); }

        [[nodiscard]] bool isHeld() const { return held_by_ != By::kNobody; }

        void release() {
            if (isHeld()) {
                held_by_ = By::kNobody;
                stopTimer();
                juce::NullCheckedInvocation::invoke(onEnd);
            }
        }

        void mouseDown(const juce::MouseEvent& e) override {
            if (!e.mods.isPopupMenu() && isEnabled()) {
                hold(By::kMouse);
            }
        }

        void mouseDrag(const juce::MouseEvent&) override {
            if (held_by_ == By::kMouse && InputState::get().isAnotherButtonDown()) {
                release();
            }
        }

        void mouseUp(const juce::MouseEvent&) override {
            if (held_by_ == By::kMouse) {
                release();
            }
        }

        bool keyPressed(const juce::KeyPress& key) override {
            if (key != juce::KeyPress(juce::KeyPress::spaceKey) && key != juce::KeyPress(juce::KeyPress::returnKey)) {
                return false;
            }
            key_ = key;
            hold(By::kKey);
            return true;
        }

        bool keyStateChanged(bool) override {
            if (held_by_ == By::kKey && !InputState::get().isKeyDown(key_)) {
                release();
                return true;
            }
            return false;
        }

        void focusLost(const FocusChangeType cause) override {
            PanelButton::focusLost(cause);
            release();
        }

        void visibilityChanged() override {
            PanelButton::visibilityChanged();
            if (!isVisible()) {
                release();
            }
        }

        void parentHierarchyChanged() override {
            PanelButton::parentHierarchyChanged();
            release();
        }

        void enablementChanged() override {
            PanelButton::enablementChanged();
            if (!isEnabled()) {
                release();
            }
        }

    private:
        enum class By { kNobody, kMouse, kKey };

        By held_by_{By::kNobody};
        juce::KeyPress key_;

        void hold(const By by) {
            if (isHeld()) {
                return;
            }
            held_by_ = by;
            startTimer(50);
            juce::NullCheckedInvocation::invoke(onBegin);
        }

        /** in case the system never says that the mouse or the key went up */
        void timerCallback() override {
            const auto& input = InputState::get();
            const auto still_down = held_by_ == By::kMouse
                ? input.getMouseButtons().isLeftButtonDown() && !input.isAnotherButtonDown() : input.isKeyDown(key_);
            if (!still_down || !isShowing() || isCurrentlyBlockedByAnotherModalComponent()) {
                release();
            }
        }
    };

    /**
     * a slider that moves with the pointer instead of jumping to it; it goes sideways, five times finer with Shift
     *
     * It works on positions from 0 to 1. The owner says what they mean. onDragEnd always follows onDragBegin.
     */
    class PanelSlider final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
    public:
        /** what screen readers need */
        struct Access {
            std::function<double()> getValue;
            std::function<void(double)> setValue;
            std::function<juce::String()> getText;
            std::function<void(const juce::String&)> setText;
            double low{0.0}, high{1.0};
        };

        std::function<void()> onDragBegin, onDragEnd;
        /** the new position */
        std::function<void(double)> onMove;
        /** -1 or 1 */
        std::function<void(int)> onKeyStep;
        std::function<void()> onDoubleClick;

        explicit PanelSlider(Access access) :
            access_(std::move(access)) {
            setWantsKeyboardFocus(true);
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        }

        ~PanelSlider() override { endDrag(); }

        /**
         * @param overhang how far the track is from both ends of the component
         * @param origin the position from which the bar is filled
         */
        void setLook(const float unit, const float overhang, const double origin, const juce::Colour fill) {
            if (!juce::exactlyEqual(unit, unit_) || !juce::exactlyEqual(overhang, overhang_)
                || !juce::exactlyEqual(origin, origin_) || fill != fill_) {
                unit_ = unit;
                overhang_ = overhang;
                origin_ = origin;
                fill_ = fill;
                repaint();
            }
        }

        /** @param is_set false for a value that is found automatically: no bar, a weaker knob */
        void setPosition(const double position, const bool is_set) {
            if (!juce::exactlyEqual(position, position_) || is_set != is_set_) {
                position_ = position;
                is_set_ = is_set;
                repaint();
                if (auto* handler = getAccessibilityHandler()) {
                    handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
                }
            }
        }

        [[nodiscard]] bool isDragging() const { return drag_ == Drag::kMoving; }

        /** give up a drag, for example when the panel closes */
        void endDrag() {
            const auto was_moving = isDragging();
            drag_ = Drag::kNone;
            stopTimer();
            if (was_moving) {
                juce::NullCheckedInvocation::invoke(onDragEnd);
            }
        }

        void paint(juce::Graphics& g) override {
            const auto track = getLocalBounds().toFloat().reduced(overhang_, 0.f);
            const auto bar = [&](const double from, const double to) {
                const auto left = track.getX() + track.getWidth() * static_cast<float>(std::min(from, to));
                const auto right = track.getX() + track.getWidth() * static_cast<float>(std::max(from, to));
                g.fillRoundedRectangle(left, 11.f * unit_, right - left, 6.f * unit_, 3.f * unit_);
            };
            g.setColour(look::kSliderTrack);
            bar(0.0, 1.0);
            if (is_set_) {
                g.setColour(fill_);
                bar(origin_, position_);
            }
            g.setColour(is_set_ ? look::kSliderThumb : look::kSliderFill);
            const auto x = track.getX() + track.getWidth() * static_cast<float>(position_);
            g.fillEllipse(x - 8.f * unit_, 6.f * unit_, 16.f * unit_, 16.f * unit_);
        }

        void mouseDown(const juce::MouseEvent& e) override {
            if (!e.mods.isPopupMenu() && isEnabled()) {
                drag_ = Drag::kReady;
                drag_x_ = e.position.x;
                drag_position_ = position_;
                checks_without_button_ = 0;
                startTimer(50);
            }
        }

        void mouseDrag(const juce::MouseEvent& e) override {
            if (drag_ != Drag::kNone && InputState::get().isAnotherButtonDown()) {
                endDrag();
            }
            const auto distance = e.position.x - drag_x_;
            if (drag_ == Drag::kNone || juce::exactlyEqual(distance, 0.f)) {
                return;
            }
            drag_x_ = e.position.x;
            if (drag_ == Drag::kReady) {
                drag_ = Drag::kMoving;
                juce::NullCheckedInvocation::invoke(onDragBegin);
            }
            const auto width = static_cast<double>(getWidth()) - 2.0 * static_cast<double>(overhang_);
            const auto step = static_cast<double>(distance) / (width * (e.mods.isShiftDown() ? 5.0 : 1.0));
            const auto position = std::clamp(drag_position_ + step, 0.0, 1.0);
            // at the end of the track nothing changes, so a value beyond it stays
            if (!juce::exactlyEqual(position, drag_position_)) {
                drag_position_ = position;
                juce::NullCheckedInvocation::invoke(onMove, position);
            }
        }

        void mouseUp(const juce::MouseEvent&) override { endDrag(); }

        void mouseDoubleClick(const juce::MouseEvent& e) override {
            if (!e.mods.isPopupMenu() && isEnabled()) {
                juce::NullCheckedInvocation::invoke(onDoubleClick);
            }
        }

        bool keyPressed(const juce::KeyPress& key) override {
            if (key.getModifiers().isAnyModifierKeyDown() || !isEnabled()) {
                return false;
            }
            const auto up = key.isKeyCode(juce::KeyPress::rightKey) || key.isKeyCode(juce::KeyPress::upKey);
            const auto down = key.isKeyCode(juce::KeyPress::leftKey) || key.isKeyCode(juce::KeyPress::downKey);
            if (up || down) {
                juce::NullCheckedInvocation::invoke(onKeyStep, up ? 1 : -1);
            }
            return up || down;
        }

    private:
        enum class Drag { kNone, kReady, kMoving };

        class Value final : public juce::AccessibilityValueInterface {
        public:
            explicit Value(PanelSlider& slider) :
                slider_(slider) {
            }

            bool isReadOnly() const override { return !slider_.isEnabled(); }

            double getCurrentValue() const override { return slider_.access_.getValue(); }

            juce::String getCurrentValueAsString() const override { return slider_.access_.getText(); }

            void setValue(const double value) override { slider_.access_.setValue(value); }

            void setValueAsString(const juce::String& text) override { slider_.access_.setText(text); }

            AccessibleValueRange getRange() const override {
                const auto low = slider_.access_.low, high = slider_.access_.high;
                return {{low, high}, (high - low) * .005};
            }

        private:
            PanelSlider& slider_;
        };

        Access access_;
        float unit_{1.f}, overhang_{8.f};
        double origin_{0.0}, position_{0.0};
        bool is_set_{true};
        juce::Colour fill_{look::kSliderFill};
        Drag drag_{Drag::kNone};
        float drag_x_{0.f};
        double drag_position_{0.0};
        int checks_without_button_{0};

        /** in case the system never says that the mouse went up; the event may be a little late */
        void timerCallback() override {
            const auto& input = InputState::get();
            checks_without_button_ = input.getMouseButtons().isLeftButtonDown() ? 0 : checks_without_button_ + 1;
            if (checks_without_button_ > 1 || input.isAnotherButtonDown() || !isShowing()
                || isCurrentlyBlockedByAnotherModalComponent()) {
                endDrag();
            }
        }

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
            return std::make_unique<juce::AccessibilityHandler>(
                *this, juce::AccessibilityRole::slider, juce::AccessibilityActions{},
                juce::AccessibilityHandler::Interfaces{std::make_unique<Value>(*this)});
        }
    };

    /**
     * shows a value and lets the user type another one
     *
     * Return and a click elsewhere take what was typed, Escape does not. The callback comes at once, not through a
     * message, so the panel can close or change its band right after it.
     */
    class NumberBox final : public juce::TextEditor {
    public:
        /** something else than the shown text was typed */
        std::function<void(const juce::String&)> onType;
        /** Return or Escape was pressed, so the keyboard focus should go elsewhere */
        std::function<void()> onLeave;
        /** without it, a double-click selects a word as usual */
        std::function<void()> onDoubleClick;

        NumberBox() {
            setMultiLine(false);
            setPopupMenuEnabled(false);
            setSelectAllWhenFocused(true);
            setJustification(juce::Justification::centredRight);
            setBorder({});
            setIndents(0, 0);
            setInputRestrictions(24);
            for (const auto id : {backgroundColourId, outlineColourId, focusedOutlineColourId, shadowColourId}) {
                setColour(id, juce::Colours::transparentBlack);
            }
            setColour(textColourId, juce::Colours::transparentBlack);
            setColour(highlightedTextColourId, look::kText);
            setColour(highlightColourId, look::kText.withAlpha(.25f));
            setColour(juce::CaretComponent::caretColourId, look::kText);
        }

        void setUnit(const float unit) {
            unit_ = unit;
            applyFontToAllText(font_->getFont(look::kFontSize * unit));
        }

        /** show a new value; while the user types, it is only shown afterwards */
        void show(const juce::String& text) {
            shown_ = text;
            if (!isTyping()) {
                start_ = text;
                if (getText() != text) {
                    setText(text, false);
                }
            }
        }

        [[nodiscard]] bool isTyping() const { return hasKeyboardFocus(true) || getText() != start_; }

        /** end typing now, and take what was typed or not */
        void finish(const bool take) {
            const auto text = getText();
            const auto changed = text != start_;
            rest();
            if (changed && take) {
                // the owner may end typing again because of this, and then there is nothing left to take
                juce::NullCheckedInvocation::invoke(onType, text);
                rest();
            }
        }

        /** the text at rest is drawn here, because the font of the editor has no minus sign */
        void paint(juce::Graphics& g) override {
            juce::TextEditor::paint(g);
            if (!is_typed_text_shown_) {
                const auto area = getLocalBounds().toFloat();
                g.setColour(look::kText);
                font_->draw(g, getText(), area.getRight(), area.getCentreY(), look::kFontSize * unit_,
                            SoundFont::Weight::kSemiBold, juce::Justification::right);
            }
        }

        bool keyPressed(const juce::KeyPress& key) override {
            const auto is_return = key.isKeyCode(juce::KeyPress::returnKey);
            if (is_return || key.isKeyCode(juce::KeyPress::escapeKey)) {
                finish(is_return);
                juce::NullCheckedInvocation::invoke(onLeave);
                return true;
            }
            return juce::TextEditor::keyPressed(key);
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override {
            if (onDoubleClick == nullptr) {
                juce::TextEditor::mouseDoubleClick(e);
            } else if (!e.mods.isPopupMenu() && isEnabled()) {
                finish(false);
                juce::NullCheckedInvocation::invoke(onLeave);
                onDoubleClick();
            }
        }

        void focusGained(const FocusChangeType cause) override {
            start_ = getText();
            showTypedText(true);
            juce::TextEditor::focusGained(cause);
        }

        void focusLost(const FocusChangeType cause) override {
            juce::TextEditor::focusLost(cause);
            finish(true);
        }

        void paintOverChildren(juce::Graphics& g) override {
            if (hasKeyboardFocus(true)) {
                g.setColour(look::kText);
                g.fillRect(getLocalBounds().toFloat().withTop(23.f * unit_).withHeight(2.f * unit_));
            }
        }

    private:
        juce::SharedResourcePointer<SoundFont> font_;
        juce::String shown_, start_;
        float unit_{1.f};
        bool is_typed_text_shown_{false};

        /** show the value again, as if nothing had been typed */
        void rest() {
            start_ = shown_;
            if (getText() != shown_) {
                setText(shown_, false);
            }
            // the editor draws selected text in a colour of its own, over the text drawn here
            setHighlightedRegion({});
            showTypedText(false);
        }

        void showTypedText(const bool shown) {
            if (shown != is_typed_text_shown_) {
                is_typed_text_shown_ = shown;
                applyColourToAllText(shown ? look::kText : juce::Colours::transparentBlack);
                repaint();
            }
        }
    };

    /** the look of the shape menu, closed and open */
    class PanelMenuLook final : public juce::LookAndFeel_V4 {
    public:
        PanelMenuLook() {
            setColour(juce::ComboBox::textColourId, look::kText);
            setColour(juce::PopupMenu::backgroundColourId, look::kButton);
            setColour(juce::PopupMenu::textColourId, look::kText);
            setColour(juce::TooltipWindow::backgroundColourId, look::kButton);
            setColour(juce::TooltipWindow::outlineColourId, look::kPanelOutline);
            setColour(juce::TooltipWindow::textColourId, look::kText);
        }

        void setUnit(const float unit) { unit_ = unit; }

        void drawComboBox(juce::Graphics& g, const int width, const int height, bool,
                          int, int, int, int, juce::ComboBox& box) override {
            g.setColour(box.isMouseOver(true) ? look::kButtonHover : look::kButton);
            g.fillRoundedRectangle(0.f, 0.f, static_cast<float>(width), static_cast<float>(height),
                                   look::kButtonCorner * unit_);
            const auto x = static_cast<float>(width) - 13.f * unit_, y = static_cast<float>(height) * .5f;
            juce::Path arrow;
            arrow.startNewSubPath(x - 4.f * unit_, y - 2.f * unit_);
            arrow.lineTo(x, y + 2.f * unit_);
            arrow.lineTo(x + 4.f * unit_, y - 2.f * unit_);
            g.setColour(look::kText);
            g.strokePath(arrow, juce::PathStrokeType(2.f * unit_));
        }

        juce::Font getComboBoxFont(juce::ComboBox&) override { return font_->getFont(look::kFontSize * unit_); }

        void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override {
            // the box itself gets the clicks, so that the host's menu finds its ID
            label.setInterceptsMouseClicks(false, false);
            label.setBounds(box.getLocalBounds().withTrimmedLeft(juce::roundToInt(12.f * unit_))
                .withTrimmedRight(juce::roundToInt(20.f * unit_)));
            label.setFont(getComboBoxFont(box));
            label.setBorderSize({});
        }

        /** the menu is a part of the editor, not a window: hosts handle extra windows badly */
        juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(juce::ComboBox& box, juce::Label& label) override {
            auto options = juce::LookAndFeel_V4::getOptionsForComboBoxPopupMenu(box, label)
                .withStandardItemHeight(juce::roundToInt(28.f * unit_))
                // below or above the box, wherever all of it fits, instead of over the box
                .withItemThatMustBeVisible(0);
            if (auto* panel = box.getParentComponent(); panel != nullptr && panel->getParentComponent() != nullptr) {
                options = options.withParentComponent(panel->getParentComponent());
            }
            return options;
        }

        juce::Font getPopupMenuFont() override { return font_->getFont(look::kFontSize * unit_); }

        int getPopupMenuBorderSize() override { return juce::roundToInt(4.f * unit_); }

        void drawPopupMenuBackground(juce::Graphics& g, const int width, const int height) override {
            g.fillAll(look::kButton);
            g.setColour(look::kPanelOutline);
            g.drawRect(0, 0, width, height);
        }

        void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool, bool,
                               const bool is_highlighted, const bool is_ticked, bool, const juce::String& text,
                               const juce::String&, const juce::Drawable*, const juce::Colour*) override {
            if (is_highlighted) {
                g.setColour(look::kButtonHover);
                g.fillRect(area);
            }
            const auto row = area.toFloat().withTrimmedLeft(8.f * unit_);
            if (is_ticked) {
                g.setColour(look::kText);
                g.fillEllipse(row.getRight() - 14.f * unit_, row.getCentreY() - 3.f * unit_, 6.f * unit_, 6.f * unit_);
            }
            g.setColour(look::kText);
            font_->draw(g, text, row.getX(), row.getCentreY(), look::kFontSize * unit_, SoundFont::Weight::kMedium);
        }

    private:
        juce::SharedResourcePointer<SoundFont> font_;
        float unit_{1.f};
    };
}
