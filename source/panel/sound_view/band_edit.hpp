// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <cmath>
#include <optional>
#include <vector>

#include "../../dsp/filter/helpers.hpp"
#include "band_words.hpp"
#include "edit_history.hpp"

/**
 * one band in the terms of the panel, on top of the engine's parameters
 */
namespace zlpanel::sound {
    // width and Q

    [[nodiscard]] inline double octavesToQ(const double octaves) {
        const auto ratio = std::exp2(octaves);
        return std::sqrt(ratio) / (ratio - 1.0);
    }

    [[nodiscard]] inline double qToOctaves(const double q) {
        return 2.0 * std::asinh(.5 / q) / std::log(2.0);
    }

    // sliders

    /** dB run evenly, everything else runs in octaves */
    [[nodiscard]] constexpr bool isDecibel(const Field field) {
        return field == Field::kGain || field == Field::kThreshold;
    }

    /** where a value is on its slider, from 0 to 1 */
    [[nodiscard]] inline double fieldToPosition(const Field field, const double value) {
        const auto [low, high] = getFieldRange(field);
        const auto position = isDecibel(field) ? (value - low) / (high - low)
            : value <= low ? 0.0 : std::log(value / low) / std::log(high / low);
        return std::clamp(position, 0.0, 1.0);
    }

    [[nodiscard]] inline double positionToField(const Field field, const double position) {
        const auto [low, high] = getFieldRange(field);
        return isDecibel(field) ? low + position * (high - low) : low * std::pow(high / low, position);
    }

    // shapes

    [[nodiscard]] constexpr zldsp::filter::FilterType shapeToFilterType(const Shape shape) {
        switch (shape) {
        case Shape::kBell: return zldsp::filter::kPeak;
        case Shape::kLowShelf: return zldsp::filter::kLowShelf;
        case Shape::kHighShelf: return zldsp::filter::kHighShelf;
        case Shape::kLowCut: return zldsp::filter::kHighPass;
        case Shape::kHighCut: return zldsp::filter::kLowPass;
        }
        return zldsp::filter::kPeak;
    }

    /** nothing for the types that the panel cannot choose, which older sessions may have */
    [[nodiscard]] constexpr std::optional<Shape> filterTypeToShape(const zldsp::filter::FilterType type) {
        for (const auto shape : {Shape::kBell, Shape::kLowShelf, Shape::kHighShelf, Shape::kLowCut, Shape::kHighCut}) {
            if (shapeToFilterType(shape) == type) {
                return shape;
            }
        }
        return std::nullopt;
    }

    /** the name in the shape menu, also of the types that are not in it */
    [[nodiscard]] inline juce::String getFilterTypeName(const zldsp::filter::FilterType type) {
        if (const auto shape = filterTypeToShape(type)) {
            return getShapeName(*shape);
        }
        switch (static_cast<int>(type)) {
        case zldsp::filter::kNotch: return "Notch";
        case zldsp::filter::kBandPass: return "Band pass";
        case zldsp::filter::kTiltShelf: return "Tilt shelf";
        case zldsp::filter::kFlatTilt: return "Flat tilt";
        case zldsp::filter::kAllPass: return "All pass";
        case zldsp::filter::kFlatGain: return "Flat gain";
        default: return {};
        }
    }

    /** what a new band is like */
    struct NewBand {
        double freq{1000.0};
        double gain{0.0};
        double width{.9};
        Shape shape{Shape::kBell};
    };

    /**
     * the values of one band, read from the parameters
     *
     * They are never cut to the ranges of the panel: an older session can hold +30 dB or 10 Hz, and that is shown.
     */
    struct BandValues {
        enum class Threshold { kAuto, kAbsolute, kRelative };

        /** false if this band is free */
        bool exists{false};
        bool on{false};
        zldsp::filter::FilterType type{zldsp::filter::kPeak};
        double freq{1000.0};
        /** what Gain shows and edits; for a dynamic band the gain while the sound is too loud */
        double gain{0.0};
        /** the gain of a dynamic band while it waits; 0 unless an older session has something else */
        double waiting_gain{0.0};
        double q{.707};
        /** only when too loud, and with a type that can do it */
        bool dynamic{false};
        Threshold threshold_kind{Threshold::kAuto};
        /** in dB; while it is Auto, the value from which the slider would start */
        double threshold{-40.0};
        double attack{100.0};
        double release{500.0};

        bool operator==(const BandValues& other) const {
            return exists == other.exists && on == other.on && type == other.type && dynamic == other.dynamic
                && threshold_kind == other.threshold_kind && juce::exactlyEqual(freq, other.freq)
                && juce::exactlyEqual(gain, other.gain) && juce::exactlyEqual(waiting_gain, other.waiting_gain)
                && juce::exactlyEqual(q, other.q) && juce::exactlyEqual(threshold, other.threshold)
                && juce::exactlyEqual(attack, other.attack) && juce::exactlyEqual(release, other.release);
        }

        [[nodiscard]] double getWidth() const { return qToOctaves(q); }

        [[nodiscard]] std::optional<Shape> getShape() const { return filterTypeToShape(type); }

        /** if the band has a gain, it can also work only when too loud */
        [[nodiscard]] bool hasGain() const { return zldsp::filter::isGainFilter(type); }

        [[nodiscard]] bool hasWidth() const {
            return type == zldsp::filter::kPeak || type == zldsp::filter::kNotch
                || type == zldsp::filter::kBandPass || type == zldsp::filter::kAllPass;
        }

        /** false for the values that mean nothing for this band; the panel shows them grey */
        [[nodiscard]] bool has(const Field field) const {
            switch (field) {
            case Field::kGain: return hasGain();
            case Field::kFreq: return true;
            case Field::kWidth: return hasWidth();
            case Field::kThreshold:
            case Field::kAttack:
            case Field::kRelease: return dynamic;
            }
            return false;
        }

        [[nodiscard]] double get(const Field field) const {
            switch (field) {
            case Field::kGain: return gain;
            case Field::kFreq: return freq;
            case Field::kWidth: return getWidth();
            case Field::kThreshold: return threshold;
            case Field::kAttack: return attack;
            case Field::kRelease: return release;
            }
            return 0.0;
        }

        /** the text in the box of a value; a dash if it means nothing for this band */
        [[nodiscard]] juce::String format(const Field field) const {
            if (!has(field)) {
                return juce::String::charToString(static_cast<juce::juce_wchar>(0x2013));
            }
            if (field == Field::kThreshold && threshold_kind == Threshold::kAuto) {
                return "Auto";
            }
            return formatField(field, get(field))
                + (field == Field::kThreshold && threshold_kind == Threshold::kRelative ? " rel" : "");
        }

        /** for the words about a band; a type without words of its own counts as a bell */
        [[nodiscard]] BandText getText() const {
            return {getShape().value_or(Shape::kBell), freq, gain, on, dynamic, waiting_gain};
        }

        /** the sentence in the panel */
        [[nodiscard]] juce::String getSentence() const {
            if (!on || getShape().has_value()) {
                return getPanelText(getText());
            }
            auto text = getFilterTypeName(type);
            if (type != zldsp::filter::kFlatGain) {
                text << " at " << formatFreq(freq);
            }
            if (hasGain()) {
                text << ": " << formatGain(gain);
            }
            return text + (dynamic ? ", when too loud" : "");
        }

        /** the Q for hearing only the range of this band, with Controller::setListenSpot */
        [[nodiscard]] double getListenQ() const {
            return hasWidth() ? std::clamp(q, .8, 8.0) : 1.0;
        }
    };

    /**
     * reads bands and changes them as the user asks
     *
     * Reading never changes a parameter. Every change is one undo step, and the host sees one gesture for each
     * parameter it touches. Between beginDrag and endDrag, everything together is one step, and a slider that moves many times is
     * still one gesture.
     *
     * A band that does not exist cannot be changed: the host may have taken it away while the user was at it.
     *
     * A value outside of the panel's range stays as it is until the user changes that very value, and then it never
     * jumps: it can come nearer to the range but not go further away.
     *
     * use it on the message thread
     */
    class BandEdit final : private juce::Timer {
    public:
        /** changes that follow each other faster than this are one run of the wheel or of a held key */
        static constexpr int kRunMs = 500;
        /** in ms, for a band that gets "only when too loud" and still has the engine's defaults */
        static constexpr double kDynamicAttack = 4.0;
        static constexpr double kDynamicRelease = 90.0;

        BandEdit(juce::AudioProcessorValueTreeState& parameters, EditHistory& history) :
            parameters_(parameters), history_(history) {
        }

        ~BandEdit() override {
            finishRun();
            while (isDragging()) {
                endDrag();
            }
        }

        // reading

        [[nodiscard]] BandValues read(const size_t band) const {
            const auto value = [&](const BandPara para) { return parameters_.getValue(band, para); };
            const auto is_on = [&](const BandPara para) { return parameters_.get(band, para).getValue() > .5f; };
            BandValues v;
            const auto status = juce::roundToInt(value(BandPara::kFilterStatus));
            v.exists = status != zlp::kOff;
            v.on = status == zlp::kOn;
            v.type = static_cast<zldsp::filter::FilterType>(juce::roundToInt(value(BandPara::kFilterType)));
            v.freq = value(BandPara::kFreq);
            v.q = value(BandPara::kQ);
            // with the dynamics bypassed the engine does not move the band
            v.dynamic = v.hasGain() && is_on(BandPara::kDynamicON) && !is_on(BandPara::kDynamicBypass);
            v.gain = value(v.dynamic ? BandPara::kTargetGain : BandPara::kGain);
            v.waiting_gain = v.dynamic ? value(BandPara::kGain) : 0.0;
            v.threshold_kind = is_on(BandPara::kThresholdMode) ? BandValues::Threshold::kAuto
                : is_on(BandPara::kThresholdReference) ? BandValues::Threshold::kRelative
                : BandValues::Threshold::kAbsolute;
            v.threshold = value(v.threshold_kind == BandValues::Threshold::kRelative
                                    ? BandPara::kRelativeThreshold : BandPara::kAbsoluteThreshold);
            v.attack = value(BandPara::kAttack);
            v.release = value(BandPara::kRelease);
            return v;
        }

        /** the lowest free band, or nothing if all are in use */
        [[nodiscard]] std::optional<size_t> findFreeBand() const {
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                if (parameters_.get(band, BandPara::kFilterStatus).getValue() < .25f) {
                    return band;
                }
            }
            return std::nullopt;
        }

        /** the ID of the parameter behind a value, for the host's menu */
        [[nodiscard]] juce::String getParameterID(const size_t band, const Field field) const {
            return parameters_.get(band, getPara(read(band), field)).paramID;
        }

        [[nodiscard]] juce::String getParameterID(const size_t band, const BandPara para) const {
            return parameters_.get(band, para).paramID;
        }

        // drags

        /** call before a drag; drags can be inside of each other */
        void beginDrag() {
            finishRun();
            startDrag();
        }

        void endDrag() {
            jassert(isDragging());
            if (drags_ == 0) {
                return;
            }
            --drags_;
            if (drags_ == 0) {
                for (auto* p : held_) {
                    p->endChangeGesture();
                }
                held_.clear();
                limits_.clear();
            }
            history_.end();
        }

        [[nodiscard]] bool isDragging() const { return drags_ > 0; }

        // values

        /** change one value; does nothing if it means nothing for this band */
        void set(const size_t band, const Field field, const double value) {
            finishRun();
            setValue(band, field, value, getFieldRange(field));
        }

        /** the same for a number that was typed, which can be further out than the picture */
        void type(const size_t band, const Field field, const double value) {
            finishRun();
            setValue(band, field, value, getTypedRange(field));
        }

        /**
         * change one value from where it is now, for the wheel and for keys; a run of them is one undo step
         * @param amount dB to add for a gain or a threshold, octaves for everything else (1 doubles it)
         */
        void change(const size_t band, const Field field, const double amount) {
            if (run_ && (run_->band != band || run_->field != field)) {
                finishRun();
            }
            const auto v = read(band);
            if (!v.exists) {
                return;
            }
            const auto old = v.get(field);
            if (!run_ && !isDragging()) {
                startDrag();
                run_ = Run{band, field};
            }
            if (run_) {
                startTimer(kRunMs);
            }
            setValue(band, field, isDecibel(field) ? old + amount : old * std::exp2(amount), getFieldRange(field));
        }

        /** end the undo step of the last run now; nothing happens if there is none */
        void finishRun() {
            stopTimer();
            if (run_) {
                run_.reset();
                endDrag();
            }
        }

        /** let the engine find the threshold again */
        void setThresholdAuto(const size_t band) {
            finishRun();
            if (!read(band).exists) {
                return;
            }
            const EditHistory::ScopedStep step(history_);
            write(band, BandPara::kThresholdMode, 1.0);
        }

        // whole bands

        /**
         * make a new band in the lowest free slot; whatever that slot held before is gone
         * @return its number, or nothing if all bands are in use
         */
        std::optional<size_t> create(const NewBand& values) {
            finishRun();
            const auto band = findFreeBand();
            if (!band) {
                return band;
            }
            BandSnapshot target;
            for (size_t i = 0; i < kBandParas; ++i) {
                target[i] = parameters_.get(*band, static_cast<BandPara>(i)).getDefaultValue();
            }
            const auto put = [&](const BandPara para, const double value) {
                const auto& p = parameters_.get(*band, para);
                target[static_cast<size_t>(para)] = p.convertTo0to1(static_cast<float>(value));
            };
            put(BandPara::kFilterType, shapeToFilterType(values.shape));
            put(BandPara::kFreq, clampToRange(Field::kFreq, values.freq));
            if (values.shape == Shape::kBell) {
                put(BandPara::kQ, octavesToQ(clampToRange(Field::kWidth, values.width)));
            }
            if (!isCut(values.shape)) {
                put(BandPara::kGain, clampToRange(Field::kGain, values.gain));
            }
            put(BandPara::kFilterStatus, zlp::kOn);

            const EditHistory::ScopedStep step(history_);
            history_.setMemory(*band, {});
            parameters_.write(*band, target, [&](const BandPara para, const float value) {
                write01(*band, para, value);
            });
            return band;
        }

        /** the same as band_helper::turnOffBand */
        void remove(const size_t band) {
            finishRun();
            if (!read(band).exists) {
                return;
            }
            const EditHistory::ScopedStep step(history_);
            write(band, BandPara::kFilterStatus, zlp::kOff);
            write(band, BandPara::kPassScaleON, 0.0);
            write01(band, BandPara::kPassScaleV, 1.f);
        }

        /** a band that is switched off stays in the picture */
        void setOn(const size_t band, const bool on) {
            finishRun();
            if (!read(band).exists) {
                return;
            }
            const EditHistory::ScopedStep step(history_);
            write(band, BandPara::kFilterStatus, on ? zlp::kOn : zlp::kBypass);
        }

        /**
         * change the shape
         *
         * Width is for bells only. The other shapes get the Q without a resonance, because the panel cannot change it
         * there, and the bell gets its width back if it returns.
         */
        void setShape(const size_t band, const Shape shape) {
            finishRun();
            const auto v = read(band);
            const auto old = v.type, type = shapeToFilterType(shape);
            if (!v.exists || old == type) {
                return;
            }
            const EditHistory::ScopedStep step(history_);
            auto memory = history_.getMemory(band);
            const auto& q = parameters_.get(band, BandPara::kQ);
            if (old == zldsp::filter::kPeak) {
                memory.bell_q = q.getValue();
                history_.setMemory(band, memory);
                write01(band, BandPara::kQ, q.getDefaultValue());
            } else if (type == zldsp::filter::kPeak) {
                // the engine has no bell with 6 dB per octave
                if (parameters_.getValue(band, BandPara::kOrder) < .5) {
                    write(band, BandPara::kOrder, 1.0);
                }
            }
            write(band, BandPara::kFilterType, type);
            if (type == zldsp::filter::kPeak && memory.bell_q && isSame(q, q.getValue(), q.getDefaultValue())) {
                write01(band, BandPara::kQ, *memory.bell_q);
            }
        }

        /**
         * "only when too loud"; does nothing for a type without a gain
         *
         * Switched on again, a band gets back what it had before: threshold, times and the rest. A session does not
         * keep that.
         */
        void setDynamic(const size_t band, const bool dynamic) {
            finishRun();
            const auto v = read(band);
            if (!v.exists || !v.hasGain() || v.dynamic == dynamic) {
                return;
            }
            const EditHistory::ScopedStep step(history_);
            auto memory = history_.getMemory(band);
            const auto copy = [&](const BandPara to, const BandPara from) {
                write01(band, to, parameters_.get(band, from).getValue());
            };
            // the same steps as band_helper::turnOnOffDynamic, but the gain stays what it was
            if (dynamic) {
                copy(BandPara::kTargetGain, BandPara::kGain);
                // what somebody has changed since then stays
                const auto is_default = [&](const BandPara para) {
                    const auto& p = parameters_.get(band, para);
                    return isSame(p, p.getValue(), p.getDefaultValue());
                };
                const auto get_before = [&](const BandPara para) {
                    return (*memory.dynamic)[static_cast<size_t>(para)];
                };
                if (memory.dynamic) {
                    for (const auto para : kDynamicParas) {
                        if (is_default(para)) {
                            write01(band, para, get_before(para));
                        }
                    }
                    write01(band, BandPara::kSideLRMode, get_before(BandPara::kSideLRMode));
                    write01(band, BandPara::kSideLink, get_before(BandPara::kSideLink));
                } else {
                    // the engine's own times are too slow for one harsh sound
                    if (is_default(BandPara::kAttack) && is_default(BandPara::kRelease)) {
                        write(band, BandPara::kAttack, kDynamicAttack);
                        write(band, BandPara::kRelease, kDynamicRelease);
                    }
                    copy(BandPara::kSideLRMode, BandPara::kLRMode);
                    write(band, BandPara::kSideLink, 1.0);
                }
                write(band, BandPara::kDynamicBypass, 0.0);
                write(band, BandPara::kDynamicON, 1.0);
                write01(band, BandPara::kGain, memory.dynamic ? get_before(BandPara::kGain)
                            : parameters_.get(band, BandPara::kGain).convertTo0to1(0.f));
                memory.dynamic.reset();
                history_.setMemory(band, memory);
            } else {
                memory.dynamic = parameters_.read(band);
                history_.setMemory(band, memory);
                copy(BandPara::kGain, BandPara::kTargetGain);
                write(band, BandPara::kDynamicON, 0.0);
                write(band, BandPara::kDynamicBypass, 1.0);
                write(band, BandPara::kSideLink, 0.0);
                for (const auto para : kDynamicParas) {
                    write01(band, para, parameters_.get(band, para).getDefaultValue());
                }
            }
        }

        // undo

        [[nodiscard]] bool canUndo() const { return run_.has_value() || history_.canUndo(); }

        [[nodiscard]] bool canRedo() const { return history_.canRedo(); }

        /** @return the first band that changed; nothing during a drag or if there is nothing to undo */
        std::optional<size_t> undo() {
            finishRun();
            return history_.undo();
        }

        std::optional<size_t> redo() {
            finishRun();
            return history_.redo();
        }

    private:
        struct Run {
            size_t band;
            Field field;
        };

        struct Limits {
            size_t band;
            Field field;
            FieldRange range;
        };

        BandParameters parameters_;
        EditHistory& history_;
        int drags_{0};
        std::optional<Run> run_;
        /** the parameters whose gesture ends with the drag */
        std::vector<juce::RangedAudioParameter*> held_;
        std::vector<Limits> limits_;

        /** what only means something for a dynamic band; it goes back to the defaults when that is switched off */
        static constexpr std::array kDynamicParas{
            BandPara::kThresholdReference, BandPara::kThresholdMode, BandPara::kAbsoluteThreshold,
            BandPara::kRelativeThreshold, BandPara::kAutoThresholdOffset, BandPara::kKneeW, BandPara::kAutoKneeScale,
            BandPara::kAttack, BandPara::kRelease, BandPara::kDynamicRMSLength, BandPara::kDynamicRMSMix,
            BandPara::kDynamicSmooth
        };

        static double clampToRange(const Field field, const double value) {
            const auto [low, high] = getFieldRange(field);
            return std::clamp(value, low, high);
        }

        /** the values that a drag changes many times */
        static bool isHeld(const BandPara para) {
            return para == BandPara::kFreq || para == BandPara::kGain || para == BandPara::kTargetGain
                || para == BandPara::kQ || para == BandPara::kAbsoluteThreshold || para == BandPara::kRelativeThreshold
                || para == BandPara::kAttack || para == BandPara::kRelease;
        }

        static BandPara getPara(const BandValues& v, const Field field) {
            switch (field) {
            case Field::kGain: return v.dynamic ? BandPara::kTargetGain : BandPara::kGain;
            case Field::kFreq: return BandPara::kFreq;
            case Field::kWidth: return BandPara::kQ;
            case Field::kThreshold: return v.threshold_kind == BandValues::Threshold::kRelative
                    ? BandPara::kRelativeThreshold : BandPara::kAbsoluteThreshold;
            case Field::kAttack: return BandPara::kAttack;
            case Field::kRelease: return BandPara::kRelease;
            }
            return BandPara::kFreq;
        }

        /** if the parameter would store the same for both */
        static bool isSame(const juce::RangedAudioParameter& p, const float a, const float b) {
            return juce::exactlyEqual(p.convertFrom0to1(a), p.convertFrom0to1(b));
        }

        void startDrag() {
            ++drags_;
            history_.begin();
        }

        /** a range, and further out if the value already is there */
        FieldRange getLimits(const size_t band, const Field field, const double value, FieldRange range) {
            for (const auto& limits : limits_) {
                if (limits.band == band && limits.field == field) {
                    return limits.range;
                }
            }
            range.low = std::min(range.low, value);
            range.high = std::max(range.high, value);
            if (isDragging()) {
                limits_.push_back({band, field, range});
            }
            return range;
        }

        void setValue(const size_t band, const Field field, const double value, const FieldRange& range) {
            const auto v = read(band);
            if (!v.exists || !v.has(field) || !std::isfinite(value)) {
                return;
            }
            const auto [low, high] = getLimits(band, field, v.get(field), range);
            const auto target = std::clamp(value, low, high);
            const EditHistory::ScopedStep step(history_);
            write(band, getPara(v, field), field == Field::kWidth ? octavesToQ(target) : target);
            if (field == Field::kThreshold && v.threshold_kind == BandValues::Threshold::kAuto) {
                write(band, BandPara::kThresholdReference, 0.0);
                write(band, BandPara::kThresholdMode, 0.0);
            }
        }

        void write(const size_t band, const BandPara para, const double value) {
            write01(band, para, parameters_.get(band, para).convertTo0to1(static_cast<float>(value)));
        }

        void write01(const size_t band, const BandPara para, const float value) {
            auto& p = parameters_.get(band, para);
            if (isSame(p, p.getValue(), value)) {
                return;
            }
            history_.touch(band, para);
            if (!isDragging() || !isHeld(para)) {
                p.beginChangeGesture();
                p.setValueNotifyingHost(value);
                p.endChangeGesture();
                return;
            }
            if (std::ranges::find(held_, &p) == held_.end()) {
                held_.push_back(&p);
                p.beginChangeGesture();
            }
            p.setValueNotifyingHost(value);
        }

        void timerCallback() override { finishRun(); }

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BandEdit)
    };
}
