// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "sound_gestures.hpp"

#include <cmath>

#include "sound_look.hpp"

namespace zlpanel::sound {
    namespace {
        /** octaves for each unit of JUCE's wheel; a notch does the same as in the mock, about a fifth of an octave */
        constexpr auto kWheelOctaves = 1.1;
        /** the picture shows nothing of a gain that is scaled to 0, but a drag still has to do something */
        constexpr auto kMinGainScale = .1;

        /** with these the picture moves half as far at their frequency as their gain says */
        bool isShelf(const zldsp::filter::FilterType type) {
            return type == zldsp::filter::kLowShelf || type == zldsp::filter::kHighShelf
                || type == zldsp::filter::kTiltShelf;
        }
    }

    SoundGestures::SoundGestures(BandEdit& edit, Scene& scene) :
        edit_(edit), scene_(scene) {
    }

    SoundGestures::~SoundGestures() {
        // the scene is on its way out, too, so nobody is asked to be silent
        if (mode_ == Mode::kDragging) {
            edit_.endDrag();
        }
    }

    double SoundGestures::getFreqAt(const Point point) const {
        const auto& scale = scene_.getScale();
        const auto margin = 2.f * getUnit();
        return scale.xToFreq(std::clamp(point.x, margin, std::max(scale.getWidth() - margin, margin)));
    }

    double SoundGestures::heightToGain(const float height) const {
        const auto scale = scene_.getGainScale();
        return static_cast<double>(scene_.getScale().heightToGain(height))
            / std::copysign(std::max(std::abs(scale), kMinGainScale), scale);
    }

    // the mouse

    void SoundGestures::press(const Point point, const double milliseconds) {
        cancel();
        scene_.hidePanel();
        pointer_ = point;
        start_ = point;
        pressed_at_ = milliseconds;
        refused_ = was_click_ = full_ = false;
        band_ = scene_.findBandAt(point);
        if (band_ != kNoBand) {
            selected_ = band_;
            mode_ = Mode::kPressedBand;
        } else {
            mode_ = Mode::kPressedSound;
        }
    }

    void SoundGestures::move(const Point point) {
        pointer_ = point;
        if (!scene_.isPanelOpen() || isActive()) {
            return;
        }
        if (!scene_.isFarFromPanel(point)) {
            was_near_ = true;
        } else if (was_near_ && !scene_.isPanelBusy()) {
            scene_.hidePanel();
        }
    }

    void SoundGestures::drag(const Point point) {
        pointer_ = point;
        const auto unit = getUnit();
        switch (mode_) {
        case Mode::kIdle:
            return;
        case Mode::kPressedSound:
        case Mode::kHearingSpot: {
            const auto distance = mode_ == Mode::kHearingSpot ? look::kPullStartListening : look::kPullStart;
            const auto is_pulled = std::abs(point.y - start_.y) >= distance * unit;
            full_ = is_pulled && !edit_.findFreeBand();
            if (full_ && mode_ == Mode::kPressedSound) {
                // it was not meant to be listening
                refused_ = true;
                scene_.sayFull();
            }
            if (is_pulled && !full_) {
                pullBand(point);
            } else if (mode_ == Mode::kHearingSpot && !scene_.hearSpot(getFreqAt(point))) {
                cancel();
            }
            return;
        }
        case Mode::kPressedBand:
        case Mode::kHearingBand:
            if (point.getDistanceFrom(start_) < look::kDragStart * unit) {
                return;
            }
            startMoving();
            moveBand(point);
            return;
        case Mode::kDragging:
            moveBand(point);
            return;
        }
    }

    void SoundGestures::release(const Point point) {
        const auto mode = mode_;
        const auto band = band_;
        if (!cancel()) {
            return;
        }
        pointer_ = point;
        was_click_ = mode == Mode::kPressedBand || mode == Mode::kPressedSound;
        if (band != kNoBand && edit_.read(static_cast<size_t>(band)).exists) {
            openPanel(static_cast<size_t>(band), point);
        }
    }

    void SoundGestures::doubleClick(const Point point) {
        if (was_click_ && !isActive() && scene_.findDotAt(point) == kNoBand) {
            if (!addBand(getFreqAt(point), point)) {
                scene_.sayFull();
            }
        }
        was_click_ = false;
    }

    void SoundGestures::leave() {
        if (!isActive()) {
            pointer_.reset();
        }
    }

    bool SoundGestures::wheel(const double distance) {
        if (!scene_.isPanelOpen() || selected_ == kNoBand || isActive()) {
            return false;
        }
        const auto band = static_cast<size_t>(selected_);
        if (!edit_.read(band).has(Field::kWidth)) {
            return false;
        }
        edit_.change(band, Field::kWidth, -kWheelOctaves * distance);
        return true;
    }

    void SoundGestures::update(const double milliseconds) {
        if (band_ != kNoBand && isActive() && !edit_.read(static_cast<size_t>(band_)).exists) {
            // the host or a new session has taken it away
            cancel();
            return;
        }
        if (refused_ || !pointer_) {
            return;
        }
        const auto held = milliseconds - pressed_at_;
        if (mode_ == Mode::kPressedBand && held >= look::kHoldBandMs) {
            refused_ = !scene_.hearBand(static_cast<size_t>(band_));
            if (!refused_) {
                mode_ = Mode::kHearingBand;
            }
        } else if (mode_ == Mode::kPressedSound && held >= look::kHoldSoundMs) {
            refused_ = !scene_.hearSpot(getFreqAt(*pointer_));
            if (!refused_) {
                mode_ = Mode::kHearingSpot;
                used_ = true;
            }
        }
    }

    bool SoundGestures::cancel() {
        if (!isActive()) {
            return false;
        }
        const auto mode = mode_;
        mode_ = Mode::kIdle;
        band_ = kNoBand;
        was_click_ = false;
        if (mode == Mode::kHearingBand || mode == Mode::kHearingSpot) {
            scene_.endHearing();
        } else if (mode == Mode::kDragging) {
            edit_.endDrag();
        }
        return true;
    }

    // moving a band

    void SoundGestures::startMoving() {
        if (mode_ == Mode::kHearingBand) {
            scene_.endHearing();
        }
        mode_ = Mode::kDragging;
        used_ = true;
        edit_.beginDrag();
        const auto values = edit_.read(static_cast<size_t>(band_));
        start_freq_ = values.freq;
        start_gain_ = values.gain;
        start_x_ = start_.x;
    }

    void SoundGestures::pullBand(const Point point) {
        if (mode_ == Mode::kHearingSpot) {
            scene_.endHearing();
        }
        mode_ = Mode::kDragging;
        used_ = true;
        // making the band and moving it are one step
        edit_.beginDrag();
        start_freq_ = getFreqAt(point);
        start_gain_ = 0.0;
        start_x_ = point.x;
        const auto band = edit_.create({start_freq_, heightToGain(start_.y - point.y)});
        if (!band) {
            cancel();
            return;
        }
        band_ = selected_ = static_cast<int>(*band);
    }

    void SoundGestures::moveBand(const Point point) {
        const auto band = static_cast<size_t>(band_);
        const auto values = edit_.read(band);
        if (!values.exists) {
            cancel();
            return;
        }
        const auto& scale = scene_.getScale();
        // relative to where it was taken, so it does not jump to the pointer, and comes back exactly
        edit_.set(band, Field::kFreq, start_freq_ * (scale.xToFreq(point.x) / scale.xToFreq(start_x_)));
        edit_.set(band, Field::kGain,
                  start_gain_ + heightToGain(start_.y - point.y) * (isShelf(values.type) ? 2.0 : 1.0));
    }

    // without a pointer

    void SoundGestures::openPanel(const size_t band, const Point point) {
        selected_ = static_cast<int>(band);
        scene_.showPanel(band, point);
        was_near_ = pointer_ && scene_.isPanelOpen() && !scene_.isFarFromPanel(*pointer_);
    }

    bool SoundGestures::addBand(const double freq, const Point point) {
        if (!edit_.findFreeBand()) {
            return false;
        }
        cancel();
        scene_.hidePanel();
        const auto band = edit_.create({freq});
        if (!band) {
            return false;
        }
        used_ = true;
        openPanel(*band, point);
        return true;
    }
}
