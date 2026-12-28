// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <optional>

#include "band_edit.hpp"
#include "band_share.hpp"
#include "sound_scale.hpp"

namespace zlpanel::sound {
    /**
     * what the mouse means on the picture: the table "Doing things" in docs/new-interface/SPEC.md
     *
     * It knows no JUCE events and no clock: its owner tells it what the pointer does and what time it is, so a test can
     * do the same. Bands are changed here, through BandEdit; the panel and listening are asked for through Scene.
     */
    class SoundGestures {
    public:
        using Point = juce::Point<float>;

        /** what the gestures see and what they ask for; all points are in the coordinates of the picture */
        class Scene {
        public:
            virtual ~Scene() = default;

            [[nodiscard]] virtual const SoundScale& getScale() const = 0;

            [[nodiscard]] virtual int findBandAt(Point point) const = 0;

            [[nodiscard]] virtual int findDotAt(Point point) const = 0;

            /** how much of a gain is drawn; 1 unless the gains of all bands are scaled */
            [[nodiscard]] virtual double getGainScale() const = 0;

            virtual void showPanel(size_t band, Point point) = 0;

            /** takes a number that is being typed */
            virtual void hidePanel() = 0;

            [[nodiscard]] virtual bool isPanelOpen() const = 0;

            /** the pointer is too far away from the panel */
            [[nodiscard]] virtual bool isFarFromPanel(Point point) const = 0;

            /** the user is doing something in the panel, so it has to stay */
            [[nodiscard]] virtual bool isPanelBusy() const = 0;

            /** @return false if nothing can be heard now */
            virtual bool hearBand(size_t band) = 0;

            /** also moves the spot that is heard */
            virtual bool hearSpot(double freq) = 0;

            virtual void endHearing() = 0;

            /** a new band was asked for, but all are in use; isFull() says so while the mouse is down */
            virtual void sayFull() = 0;
        };

        enum class Mode {
            kIdle,
            /** the mouse is down, and it is not clear yet what it is going to be */
            kPressedBand, kPressedSound,
            kDragging, kHearingBand, kHearingSpot
        };

        SoundGestures(BandEdit& edit, Scene& scene);

        ~SoundGestures();

        // the mouse

        void press(Point point, double milliseconds);

        /** the pointer moved while the mouse is up */
        void move(Point point);

        /** the pointer moved while the mouse is down */
        void drag(Point point);

        void release(Point point);

        /** comes after the second release */
        void doubleClick(Point point);

        /** the pointer is not over the picture any more */
        void leave();

        /**
         * the wheel changes the width while the panel is open
         * @param distance as JUCE has it: about .2 for a notch, positive away from the user
         * @return false if the wheel does nothing now
         */
        bool wheel(double distance);

        /** time has passed; call this often while isActive() */
        void update(double milliseconds);

        /** end whatever goes on as if the mouse was up, but open no panel. @return false if nothing went on */
        bool cancel();

        // the same without a pointer

        /** open the panel; it does not close by itself before the pointer has come near */
        void openPanel(size_t band, Point point);

        /** a new band without a change yet, with its panel. @return false if all bands are in use */
        bool addBand(double freq, Point point);

        // what goes on

        /** the mouse pulls at the sound, but all bands are in use */
        [[nodiscard]] bool isFull() const { return full_ && isActive(); }

        [[nodiscard]] Mode getMode() const { return mode_; }

        /** the mouse is down */
        [[nodiscard]] bool isActive() const { return mode_ != Mode::kIdle; }

        [[nodiscard]] bool isHearing() const { return mode_ == Mode::kHearingBand || mode_ == Mode::kHearingSpot; }

        /** the band under the mouse button, or the one it has made; kNoBand otherwise */
        [[nodiscard]] int getHeldBand() const { return isActive() ? band_ : kNoBand; }

        /** the band that was used last; keys and the panel work on it. It may be gone by now */
        [[nodiscard]] int getSelected() const { return selected_; }

        void select(const int band) { selected_ = band; }

        /** the pointer, as long as it is over the picture */
        [[nodiscard]] std::optional<Point> getPointer() const { return pointer_; }

        /** something was changed or heard here, so the user knows how it goes */
        [[nodiscard]] bool isUsed() const { return used_; }

        /** the frequency under the pointer; near the edges it is that of the edge */
        [[nodiscard]] double getFreqAt(Point point) const;

    private:
        BandEdit& edit_;
        Scene& scene_;
        Mode mode_{Mode::kIdle};
        int band_{kNoBand}, selected_{kNoBand};
        std::optional<Point> pointer_;
        /** where and when the mouse went down */
        Point start_;
        double pressed_at_{0.0};
        /** listening was refused, so it is not asked for again */
        bool refused_{false};
        bool full_{false};
        /** the last press was neither a drag nor listening */
        bool was_click_{false};
        /** the pointer has been near to the panel, so the panel closes when it goes away */
        bool was_near_{false};
        bool used_{false};
        /** the band and the x when it began to move */
        double start_freq_{1000.0}, start_gain_{0.0};
        float start_x_{0.f};

        [[nodiscard]] float getUnit() const { return scene_.getScale().getUnit(); }

        [[nodiscard]] double heightToGain(float height) const;

        void startMoving();

        void pullBand(Point point);

        void moveBand(Point point);

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundGestures)
    };
}
