// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "new_main_panel.hpp"

#include <algorithm>

#include "../helper/panel_constants.hpp"

namespace zlpanel::sound {
    namespace {
        /** where the panel of a band from the top bar opens, as in the mock */
        constexpr double kNewBandFreq = 1000.0;
        constexpr float kNewBandY = 330.f;
        /** one press of an arrow key on a dot */
        constexpr double kKeyGain = .5;
        constexpr double kKeyOctaves = 1.0 / 24.0;
    }

    juce::Point<int> getFirstSize(const juce::Rectangle<int> display) {
        constexpr juce::Point size(1000, 625);
        if (display.isEmpty()) {
            return size;
        }
        // some room for the frame of the window and the host's own controls
        const auto scale = std::min({1.f, static_cast<float>(display.getWidth()) * .9f / static_cast<float>(size.x),
                                     static_cast<float>(display.getHeight()) * .8f / static_cast<float>(size.y)});
        return {juce::jmax(juce::roundToInt(static_cast<float>(size.x) * scale),
                           static_cast<int>(zlstate::PWindowW::kMinV)),
                juce::jmax(juce::roundToInt(static_cast<float>(size.y) * scale),
                           static_cast<int>(zlstate::PWindowH::kMinV))};
    }

    juce::Point<int> getFirstSize() {
        const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        return getFirstSize(display == nullptr ? juce::Rectangle<int>() : display->userBounds.toNearestInt());
    }

    NewMainPanel::NewMainPanel(PluginProcessor& p, zlgui::UIState& base) :
        base_(base),
        original_(*p.parameters_.getParameter(zlp::PBypass::kID)),
        gain_scale_(*p.parameters_.getRawParameterValue(zlp::PGainScale::kID)),
        history_(p.getEditHistory()),
        model_(p), view_(model_),
        edit_(p.parameters_, history_),
        listening_(p.getController(), base),
        gestures_(edit_, *this),
        top_bar_(zlp::PBypass::kID),
        panel_(edit_) {
        setOpaque(true);
        setWantsKeyboardFocus(true);
        setTitle("Sound");
        addAndMakeVisible(view_);
        makeDots();
        addAndMakeVisible(top_bar_);
        addChildComponent(panel_);

        // Tab goes from the bar over the dots to the panel
        top_bar_.setExplicitFocusOrder(1);
        panel_.setExplicitFocusOrder(static_cast<int>(dots_.size()) + 2);

        top_bar_.onAddBand = [this] { addBand(); };
        top_bar_.onOriginal = [this] { toggleOriginal(); };
        top_bar_.onUndo = [this] { undo(false); };
        top_bar_.onRedo = [this] { undo(true); };
        panel_.onHear = [this](const size_t band) { hearBand(band); };
        panel_.onHearEnd = [this] { listening_.end(); };
        panel_.onClose = [this] { showState(); };
        showState();
    }

    NewMainPanel::~NewMainPanel() {
        stopTimer();
        panel_.onClose = nullptr;
        gestures_.cancel();
        endListening();
        model_.stop();
    }

    void NewMainPanel::makeDots() {
        for (size_t band = 0; band < dots_.size(); ++band) {
            auto& dot = dots_[band];
            addChildComponent(dot);
            dot.setExplicitFocusOrder(static_cast<int>(band) + 2);
            dot.onOpen = [this, band] {
                gestures_.cancel();
                gestures_.openPanel(band, {view_.getDots()[band].x, view_.getDots()[band].y});
                showState();
            };
            dot.onMove = [this, band](const int right, const int up) {
                gestures_.cancel();
                gestures_.select(static_cast<int>(band));
                if (right != 0) {
                    edit_.change(band, Field::kFreq, right * kKeyOctaves);
                } else {
                    edit_.change(band, Field::kGain, up * kKeyGain);
                }
                showState();
            };
            dot.onDelete = [this, band] { removeBand(band); };
        }
    }

    void NewMainPanel::resized() {
        // the resize corner takes its size from here
        base_.gui.setFontSize(static_cast<float>(getWidth()) * kFontSizeOverWidth);
        view_.setBounds(getLocalBounds());
        top_bar_.setScale(view_.getScale());
        panel_.setScale(view_.getScale());
        showState();
    }

    void NewMainPanel::startThreads() {
        model_.start();
    }

    void NewMainPanel::stopThreads() {
        gestures_.cancel();
        panel_.close();
        endListening();
        edit_.finishRun();
        model_.stop();
    }

    void NewMainPanel::repaintCallBack(const double time_stamp) {
        // the host can turn Original on or take the band away at any time
        if (listening_.isActive() && isListeningForbidden()) {
            endListening();
        }
        const auto seconds = time_stamp - last_picture_;
        if (seconds > 0.0 && seconds < kSoundPictureSeconds && isOnlySoundMoving()) {
            return;
        }
        last_picture_ = time_stamp;
        view_.refresh();
        showState();
        model_.wake();
    }

    bool NewMainPanel::isOnlySoundMoving() const {
        const auto& frame = view_.getFrame();
        return frame.playing && !frame.easing && !gestures_.isActive() && !panel_.isBusy();
    }

    // what is on the screen

    double NewMainPanel::getGainScale() const {
        return static_cast<double>(gain_scale_.load(std::memory_order::relaxed)) * .01;
    }

    std::optional<size_t> NewMainPanel::getSelectedBand() const {
        const auto selected = gestures_.getSelected();
        if (selected == kNoBand || !edit_.read(static_cast<size_t>(selected)).exists) {
            return std::nullopt;
        }
        return static_cast<size_t>(selected);
    }

    juce::String NewMainPanel::getTag(const BandValues& values) const {
        if (!values.getShape()) {
            // the panel has the words for the types that cannot be chosen here
            auto always = values;
            always.on = true;
            return always.getSentence();
        }
        // as it is drawn, like the labels
        auto text = values.getText();
        text.gain *= getGainScale();
        return getBandTag(text);
    }

    void NewMainPanel::showState() {
        using Mode = SoundGestures::Mode;
        const auto mode = gestures_.getMode();
        const auto pointer = gestures_.getPointer();
        const auto held = gestures_.getHeldBand();
        const auto open = panel_.isOpen() ? static_cast<int>(panel_.getBand()) : kNoBand;
        const auto heard = listening_.getBand();
        // while the mouse is down on a band it stays the one, wherever the pointer is
        const auto under = held != kNoBand ? held
            : pointer && mode == Mode::kIdle ? view_.findBandAt(*pointer) : kNoBand;

        ViewState state;
        if (mode == Mode::kDragging || mode == Mode::kHearingBand) {
            state.selected = held;
        } else if (mode == Mode::kHearingSpot) {
            state.selected = gestures_.getSelected();
        } else {
            state.selected = open != kNoBand ? open : heard;
        }
        state.lit = under != kNoBand ? under : mode == Mode::kHearingSpot ? kNoBand : state.selected;
        state.dragged = mode == Mode::kDragging ? held : kNoBand;
        state.listening = listening_.getSpot();
        if (heard != kNoBand) {
            state.listening = edit_.read(static_cast<size_t>(heard)).freq;
        }
        if (panel_.isOpen()) {
            state.covered = panel_.getBox();
        } else if (pointer) {
            state.pointer = *pointer;
            state.tag_light = mode == Mode::kDragging || mode == Mode::kHearingSpot;
            if (gestures_.isFull() || InputState::get().getMilliseconds() < full_until_) {
                state.tag = "All " + juce::String(zlp::kBandNum) + " bands are in use";
            } else if (under != kNoBand) {
                state.tag = getTag(edit_.read(static_cast<size_t>(under)));
            } else {
                const auto freq = gestures_.getFreqAt(*pointer);
                state.tag = mode == Mode::kHearingSpot ? getListenTag(freq) : getPlaceTag(freq);
            }
        }
        const auto can_undo = edit_.canUndo() || mode == Mode::kDragging, can_redo = edit_.canRedo();
        state.show_help = !gestures_.isUsed() && !can_undo && !can_redo;
        state.original = isOriginal();
        view_.setState(state);
        view_.setHeld(gestures_.isActive() || panel_.isOpen() || listening_.isActive());
        setMouseCursor(under != kNoBand ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::CrosshairCursor);

        top_bar_.setState({edit_.findFreeBand().has_value(), isOriginal(), can_undo, can_redo});
        panel_.setHearing(hear_key_.has_value());
        panel_.setOriginal(isOriginal());
        showDots();
    }

    void NewMainPanel::showDots() {
        const auto unit = view_.getScale().getUnit();
        for (size_t band = 0; band < dots_.size(); ++band) {
            auto& dot = dots_[band];
            const auto& place = view_.getDots()[band];
            const auto& info = view_.getFrame().bands[band];
            if (place.exists) {
                dot.setUnit(unit);
                dot.setBounds(juce::Rectangle(DotFocus::kSize * unit, DotFocus::kSize * unit)
                                  .withCentre({place.x, place.y}).toNearestInt());
                const auto text = getBandText(info);
                auto& last = dot_texts_[band];
                if (dot.getTitle().isEmpty() || text.shape != last.shape || !juce::exactlyEqual(text.freq, last.freq)
                    || !juce::exactlyEqual(text.gain, last.gain)) {
                    last = text;
                    dot.setTitle(getDotName(text));
                }
            }
            dot.setVisible(place.exists);
        }
    }

    // the mouse

    void NewMainPanel::mouseDown(const juce::MouseEvent& e) {
        if (e.mods.isPopupMenu() || !e.mods.isLeftButtonDown()) {
            panel_.finishTyping();
            return;
        }
        full_until_ = 0.0;
        gestures_.press(e.position, InputState::get().getMilliseconds());
        checks_without_button_ = 0;
        startChecking();
        showState();
    }

    void NewMainPanel::mouseMove(const juce::MouseEvent& e) {
        gestures_.move(e.position);
        showState();
    }

    void NewMainPanel::mouseDrag(const juce::MouseEvent& e) {
        if (InputState::get().isAnotherButtonDown()) {
            gestures_.cancel();
        }
        gestures_.drag(e.position);
        showState();
    }

    void NewMainPanel::mouseUp(const juce::MouseEvent& e) {
        gestures_.release(e.position);
        showState();
    }

    void NewMainPanel::mouseExit(const juce::MouseEvent&) {
        gestures_.leave();
        showState();
    }

    void NewMainPanel::mouseDoubleClick(const juce::MouseEvent& e) {
        // it also comes after the third click
        if (e.getNumberOfClicks() == 2 && !e.mods.isPopupMenu()) {
            gestures_.doubleClick(e.position);
            showState();
        }
    }

    void NewMainPanel::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()
            || !gestures_.wheel(static_cast<double>(wheel.deltaY))) {
            Component::mouseWheelMove(e, wheel);
            return;
        }
        panel_.refresh();
        showState();
    }

    // the panel and listening

    void NewMainPanel::showPanel(const size_t band, const juce::Point<float> point) {
        panel_.open(band, point);
    }

    void NewMainPanel::sayFull() {
        full_until_ = InputState::get().getMilliseconds() + kFullTagMs;
        startChecking();
    }

    void NewMainPanel::hidePanel() {
        panel_.close();
    }

    bool NewMainPanel::isListeningForbidden() const {
        const auto band = listening_.getBand();
        return isOriginal() || !isShowing() || isCurrentlyBlockedByAnotherModalComponent()
            || (band != kNoBand && !edit_.read(static_cast<size_t>(band)).exists);
    }

    bool NewMainPanel::hearBand(const size_t band) {
        // nothing would be heard while the whole plugin is bypassed
        if (isListeningForbidden() || !edit_.read(band).exists) {
            return false;
        }
        listening_.hearBand(band);
        startChecking();
        return true;
    }

    bool NewMainPanel::hearSpot(const double freq) {
        if (isListeningForbidden()) {
            return false;
        }
        listening_.hearSpot(freq);
        startChecking();
        return true;
    }

    void NewMainPanel::endListening() {
        hear_key_.reset();
        if (gestures_.isHearing()) {
            gestures_.cancel();
        }
        panel_.stopHearing();
        listening_.end();
        showState();
    }

    void NewMainPanel::startChecking() {
        if (!isTimerRunning()) {
            startTimer(kCheckMs);
        }
    }

    void NewMainPanel::checkInput() {
        const auto& input = InputState::get();
        std::erase_if(held_keys_, [&input](const juce::KeyPress& key) { return !input.isKeyDown(key); });
        if (hear_key_ && !input.isKeyDown(*hear_key_)) {
            endListening();
        }
        if (gestures_.isActive()) {
            const auto buttons = input.getMouseButtons();
            checks_without_button_ = buttons.isLeftButtonDown() ? 0 : checks_without_button_ + 1;
            if (checks_without_button_ >= kChecksWithoutButton || input.isAnotherButtonDown()
                || !isShowing() || isCurrentlyBlockedByAnotherModalComponent()) {
                gestures_.cancel();
            } else {
                gestures_.update(input.getMilliseconds());
            }
            showState();
        }
        if (listening_.isActive() && isListeningForbidden()) {
            endListening();
        }
        const auto is_saying_full = input.getMilliseconds() < full_until_;
        if (full_until_ > 0.0 && !is_saying_full) {
            full_until_ = 0.0;
            showState();
        }
        if (held_keys_.empty() && !gestures_.isActive() && !listening_.isActive() && !is_saying_full) {
            stopTimer();
        }
    }

    // keys

    bool NewMainPanel::keyPressed(const juce::KeyPress& key) {
        const auto command = getKeyCommand(key);
        if (dynamic_cast<juce::TextEditor*>(getCurrentlyFocusedComponent()) != nullptr) {
            // letters and digits are typed; the undo of the text box must not become ours or the host's
            return command && command->repeats();
        }
        if (!command) {
            return false;
        }
        const auto is_same = [&key](const juce::KeyPress& other) { return other.getKeyCode() == key.getKeyCode(); };
        auto is_repeat = false;
        if (const auto held = std::ranges::find_if(held_keys_, is_same); held != held_keys_.end()) {
            is_repeat = InputState::get().isKeyDown(*held);
            if (!command->repeats() && is_repeat) {
                return true;
            }
            held_keys_.erase(held);
        }
        if (!run(*command)) {
            // a held key that ran out of steps must not go on with those of the host
            if (is_repeat) {
                held_keys_.push_back(key);
            }
            return is_repeat;
        }
        held_keys_.push_back(key);
        if (command->kind == KeyCommand::Kind::kHear && !gestures_.isActive() && listening_.isActive()) {
            hear_key_ = key;
            showState();
        }
        startChecking();
        return true;
    }

    bool NewMainPanel::keyStateChanged(const bool is_key_down) {
        if (!is_key_down && !held_keys_.empty()) {
            checkInput();
        }
        // somebody else may want to know, too
        return false;
    }

    void NewMainPanel::focusOfChildComponentChanged(FocusChangeType) {
        if (listening_.isActive() && !hasKeyboardFocus(true)) {
            endListening();
        }
    }

    bool NewMainPanel::run(const KeyCommand& command) {
        using Kind = KeyCommand::Kind;
        const auto band = getSelectedBand();
        if (command.needsBand() && !band) {
            return false;
        }
        const auto before = band ? edit_.read(*band) : BandValues{};
        switch (command.kind) {
        case Kind::kOriginal:
            toggleOriginal();
            return true;
        case Kind::kAddBand:
            return addBand();
        case Kind::kUndo:
        case Kind::kRedo:
            return undo(command.kind == Kind::kRedo);
        case Kind::kClose:
            if (panel_.isOpen()) {
                panel_.close();
                return true;
            }
            if (gestures_.cancel()) {
                showState();
                return true;
            }
            return false;
        case Kind::kDelete:
            removeBand(*band);
            return true;
        case Kind::kHear:
            if (!listening_.isActive() && !gestures_.isActive() && !hearBand(*band)) {
                return false;
            }
            showState();
            return true;
        case Kind::kOnOff:
            gestures_.cancel();
            edit_.setOn(*band, !before.on);
            break;
        case Kind::kDynamic:
            gestures_.cancel();
            edit_.setDynamic(*band, !before.dynamic);
            break;
        case Kind::kShape:
            gestures_.cancel();
            edit_.setShape(*band, command.shape);
            break;
        }
        panel_.refresh();
        showState();
        return !(edit_.read(*band) == before);
    }

    // buttons

    void NewMainPanel::toggleOriginal() {
        panel_.finishTyping();
        const auto original = !isOriginal();
        if (original) {
            endListening();
        }
        original_.beginChangeGesture();
        original_.setValueNotifyingHost(original ? 1.f : 0.f);
        original_.endChangeGesture();
        showState();
    }

    bool NewMainPanel::addBand() {
        const auto& scale = view_.getScale();
        const auto x = findFreePlace(scale.freqToX(kNewBandFreq));
        const auto added = gestures_.addBand(scale.xToFreq(x), {
            x, kNewBandY * scale.getHeight() / SoundScale::kDesignHeight
        });
        showState();
        return added;
    }

    float NewMainPanel::findFreePlace(const float wanted) const {
        const auto& scale = view_.getScale();
        std::vector<float> dots;
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            if (const auto values = edit_.read(band); values.exists) {
                dots.push_back(scale.freqToX(values.freq));
            }
        }
        const auto get_room = [&dots](const float x) {
            auto room = 1e9f;
            for (const auto dot : dots) {
                room = std::min(room, std::abs(dot - x));
            }
            return room;
        };
        const auto margin = look::kDotReach * scale.getUnit(), step = 2.f * scale.getUnit();
        // so far that each can be clicked; if there is no such place, so far that they only touch
        for (const auto distance : {2.f * look::kDotReach, look::kDotSelectedRadius + look::kDotRadius}) {
            for (auto way = 0.f; way < scale.getWidth(); way += step) {
                for (const auto x : {wanted + way, wanted - way}) {
                    if (x >= margin && x <= scale.getWidth() - margin && get_room(x) >= distance * scale.getUnit()) {
                        return x;
                    }
                }
            }
        }
        return wanted;
    }

    void NewMainPanel::removeBand(const size_t band) {
        gestures_.cancel();
        if (listening_.getBand() == static_cast<int>(band)) {
            endListening();
        }
        if (panel_.isOpen() && panel_.getBand() == band) {
            panel_.close();
        }
        edit_.remove(band);
        if (gestures_.getSelected() == static_cast<int>(band)) {
            gestures_.select(kNoBand);
        }
        showState();
    }

    bool NewMainPanel::undo(const bool redo) {
        panel_.finishTyping();
        const auto was_busy = gestures_.getMode() == SoundGestures::Mode::kDragging || listening_.isActive();
        // a drag that goes on ends here, and it is the first thing to be taken back
        gestures_.cancel();
        endListening();
        const auto band = redo ? edit_.redo() : edit_.undo();
        if (band) {
            panel_.refresh();
            if (!panel_.isOpen()) {
                gestures_.select(static_cast<int>(*band));
            }
        }
        showState();
        return band.has_value() || was_busy;
    }
}
