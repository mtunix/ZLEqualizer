// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "sound_model.hpp"

#include <functional>
#include <numbers>
#include <span>

#include "../helper/freq_helper.hpp"
#include "sound_look.hpp"

namespace zlpanel::sound {
    namespace {
        /** in the order of SoundModel::ValueIdx */
        constexpr std::array kBandIDs{
            zlp::PFilterStatus::kID, zlp::PFilterType::kID, zlp::POrder::kID, zlp::PFreq::kID, zlp::PGain::kID,
            zlp::PQ::kID, zlp::PLRMode::kID, zlp::PPassScaleON::kID, zlp::PPassScaleV::kID,
            zlp::PDynamicON::kID, zlp::PDynamicBypass::kID
        };

        /** gains nearer than this look the same */
        constexpr float kSameDb = .01f;

        int round(const float x) {
            return static_cast<int>(std::round(x));
        }

        /** a cut is deaf below this, so that a band that goes away does not come back up from far below the picture */
        constexpr float kLowestDb = -120.f;

        void toDb(const std::span<float> response) {
            zldsp::vector::sqr_mag_to_db(response.data(), response.size());
            for (auto& x : response) {
                x = std::max(x, kLowestDb);
            }
        }

        /** the gain that the engine makes of a gain parameter */
        float scaleGain(const float gain, const float scale) {
            return std::clamp(gain * scale / 100.f, -30.f, 30.f);
        }
    }

    SoundModel::SoundModel(PluginProcessor& p) :
        Thread("sound_model"),
        p_ref_(p),
        gain_scale_(*p.parameters_.getRawParameterValue(zlp::PGainScale::kID)),
        bypass_(*p.parameters_.getRawParameterValue(zlp::PBypass::kID)) {
        static_assert(kBandIDs.size() == std::tuple_size_v<decltype(Values::x)>);
        for (size_t band = 0; band < kNumBands; ++band) {
            const auto suffix = std::to_string(band);
            for (size_t i = 0; i < kBandIDs.size(); ++i) {
                bands_[band].parameters[i] = p.parameters_.getRawParameterValue(kBandIDs[i] + suffix);
            }
            bands_[band].target_gain = p.parameters_.getRawParameterValue(zlp::PTargetGain::kID + suffix);
        }
        for (size_t i = 0; i < kColumns; ++i) {
            tilt_[i] = SoundScale::getTiltDb(SoundScale::columnToFreq(i));
        }
        handle_freqs_.fill(1000.0);
    }

    SoundModel::~SoundModel() {
        stop();
    }

    void SoundModel::start() {
        if (isThreadRunning()) {
            return;
        }
        restore(p_ref_.sound_memory_);
        startThread(juce::Thread::Priority::low);
        wake();
    }

    void SoundModel::stop() {
        if (!isThreadRunning()) {
            return;
        }
        stopThread(-1);
        save(p_ref_.sound_memory_);
    }

    void SoundModel::restore(const SoundMemory& memory) {
        if (memory.sample_rate > 0.0) {
            usual_.restore(memory.usual);
            usual_sample_rate_ = memory.sample_rate;
            top_db_ = memory.top_db;
            heard_ = memory.heard;
        }
        recent_.reset();
        too_high_ = too_low_ = 0.0;
        since_sound_ = kPlayingSeconds;
        eased_.fill(0.f);
        first_ = true;
    }

    void SoundModel::save(SoundMemory& memory) const {
        usual_.save(memory.usual);
        memory.top_db = top_db_;
        memory.heard = heard_;
        memory.sample_rate = usual_.hasSound() ? usual_sample_rate_ : 0.0;
    }

    void SoundModel::run() {
        auto last = juce::Time::getMillisecondCounterHiRes();
        while (!threadShouldExit()) {
            juce::ignoreUnused(wait(-1));
            if (threadShouldExit()) {
                return;
            }
            const auto now = juce::Time::getMillisecondCounterHiRes();
            update((now - last) * .001);
            last = now;
        }
    }

    bool SoundModel::update(const double seconds) {
        const juce::ScopedNoDenormals no_denormals;
        // after a long pause nothing leaps
        const auto step = std::clamp(seconds, .001, .05);
        const auto portion = first_ ? 1.f : static_cast<float>(1.0 - std::exp(-step * look::kEaseRate));

        auto changed = first_;
        changed = readSound(seconds) || changed;
        usual_.setHeld(isHeld());

        if (playing_) {
            changed = true;
            for (size_t i = 0; i < kColumns; ++i) {
                const auto distance = levels_[i] - eased_[i];
                eased_[i] += distance * (distance > 0.f ? portion : portion * .4f);
            }
        }

        const auto bands_changed = readBands();
        since_change_ = bands_changed ? 0.0 : std::min(since_change_ + step, kEaseSeconds);
        changed = bands_changed || changed;
        updateRange(step);
        changed = usual_.isEasing() || changed;
        usual_.advance(step);
        changed = updateLive() || changed;
        changed = updateChange(portion) || changed;
        if (changed) {
            publish();
        }
        first_ = false;
        return changed;
    }

    // sound

    bool SoundModel::readSound(const double seconds) {
        heard_now_ = 0.0;
        auto& sender = p_ref_.getController().getAnalyzerSender();
        if (!sender.getLock().try_lock()) {
            // the sound is being prepared
            return false;
        }
        const auto sample_rate = sender.getSampleRate();
        auto changed = false;
        if (std::abs(spectrum_.getSampleRate() - sample_rate) > .1) {
            spectrum_.prepare(sample_rate);
        }
        if (std::abs(usual_sample_rate_ - sample_rate) > .1) {
            if (usual_sample_rate_ > 0.0) {
                usual_.reset();
                recent_.reset();
                heard_ = too_high_ = too_low_ = 0.0;
                changed = true;
            }
            usual_sample_rate_ = sample_rate;
        }

        auto& fifo = sender.getAbstractFIFO();
        const auto num_ready = fifo.getNumReady();
        // leave a part for the next round, so that every round finds something even if the blocks are long
        auto num_read = num_ready > kSmallRead ? num_ready / 4 * 3 : num_ready;
        const auto num_samples = num_read;
        const auto& samples = sender.getSampleFIFOs()[0];
        auto peak = 0.f;
        if (num_read > 0) {
            const auto range = fifo.prepareToRead(num_read);
            for (const auto& channel : samples) {
                peak = std::max({
                    peak,
                    zldsp::vector::max_abs_of(channel.data() + range.start_index1,
                                              static_cast<size_t>(range.block_size1)),
                    zldsp::vector::max_abs_of(channel.data() + range.start_index2,
                                              static_cast<size_t>(range.block_size2))
                });
            }
            if (num_read > spectrum_.getHistorySize()) {
                fifo.finishRead(num_read - spectrum_.getHistorySize());
                num_read = spectrum_.getHistorySize();
            }
            spectrum_.pull(fifo.prepareToRead(num_read), samples);
            fifo.finishRead(num_read);
        }
        sender.getLock().unlock();

        const auto heard = peak > kSilence;
        since_sound_ = heard ? 0.0 : std::min(since_sound_ + std::max(seconds, 0.0), 10.0);
        const auto playing = since_sound_ < kPlayingSeconds;
        if (playing != playing_) {
            playing_ = playing;
            changed = true;
        }
        if (num_samples > 0 && playing_) {
            spectrum_.update();
            learn(static_cast<double>(num_samples) / sample_rate, peak);
        }
        return changed;
    }

    void SoundModel::learn(const double seconds, const float peak) {
        const auto& spectrum = spectrum_.getLevels();
        const auto heard = peak > kSilence;
        if (!usual_.hasSound() && heard) {
            // a first guess, so that the sound is in the picture at once
            auto highest = SoundSpectrum::kNothingDb;
            for (size_t i = 0; i < kColumns; ++i) {
                highest = std::max(highest, spectrum[i] + tilt_[i]);
            }
            setTop(highest + (1.f - kPeakLevel) * SoundScale::kRangeDb);
        }
        for (size_t i = 0; i < kColumns; ++i) {
            levels_[i] = SoundScale::dbToLevel(spectrum[i] + tilt_[i], top_db_, UsualLevel::kHighest);
        }
        if (heard) {
            // the peak of the samples: noise is spread over so many columns that each of them looks like silence
            const auto peak_db = juce::Decibels::gainToDecibels(peak, -200.f);
            usual_.add(levels_, peak_db, seconds);
            recent_.add(levels_, peak_db, seconds);
            heard_now_ = seconds;
        }
    }

    SoundModel::Highest SoundModel::getHighest(const std::array<float, kColumns>& line) const {
        constexpr auto kLevelPerDb = 1.f / SoundScale::kRangeDb;
        auto before = 0.f, after = 0.f;
        for (size_t i = 0; i < kColumns; ++i) {
            before = std::max(before, line[i]);
            // a dynamic band may be higher now than when it does all it can
            after = std::max(after, line[i] + std::max(full_change_[i], change_[i]) * kLevelPerDb);
        }
        for (size_t i = 0; i < kNumBands; ++i) {
            if (bands_[i].info.exists) {
                after = std::max(after, SoundScale::valueAtFreq(line, handle_freqs_[i])
                                     + handle_gains_[i] * kLevelPerDb);
            }
        }
        return {before, after};
    }

    void SoundModel::updateRange(const double seconds) {
        if (!usual_.hasSound()) {
            return;
        }
        const auto was_settling = heard_ < kSettleSeconds;
        heard_ += heard_now_;
        auto highest = getHighest(usual_.getTarget());
        if (recent_.hasSound() && playing_) {
            const auto recent = getHighest(recent_.getTarget());
            highest.before = std::max(highest.before, recent.before - kRecentHigher);
            highest.after = std::max(highest.after, recent.after - kRecentHigher);
        }
        // how much the range is too low; negative if there is room
        const auto excess = std::max(highest.before - kPeakLevel, highest.after - kHighestLevel);
        const auto is_too_high = highest.before > kPeakTooHigh || highest.after > kHighestTooHigh;
        // without sound only a change of the bands asks for more room
        too_high_ = is_too_high ? too_high_ + seconds : 0.0;
        too_low_ = excess < kTooLow ? too_low_ + heard_now_ : 0.0;
        if (isHeld()) {
            return;
        }
        const auto settles_now = was_settling && heard_ >= kSettleSeconds;
        if (settles_now || (was_settling && too_high_ > 0.0)
            || too_high_ > kTooHighSeconds || too_low_ > kTooLowSeconds) {
            too_high_ = too_low_ = 0.0;
            setTop(top_db_ + excess * SoundScale::kRangeDb);
        }
    }

    void SoundModel::setTop(const float top_db) {
        const auto old = top_db_;
        top_db_ = std::clamp(top_db, -90.f, 60.f);
        usual_.shift((old - top_db_) / SoundScale::kRangeDb);
        recent_.shift((old - top_db_) / SoundScale::kRangeDb);
    }

    // bands

    bool SoundModel::readBands() {
        auto changed = false;
        const auto gain_scale = gain_scale_.load(std::memory_order::relaxed);
        const auto mono = p_ref_.getMonoInputs().main;
        const auto sample_rate = p_ref_.getAtomicSampleRate();
        const auto original = bypass_.load(std::memory_order::relaxed) > .5f;
        // std::not_equal_to compares floats without a warning; every difference counts
        const auto differs = [](const auto a, const auto b) { return std::not_equal_to{}(a, b); };
        if (differs(gain_scale, c_gain_scale_) || differs(sample_rate, c_sample_rate_) || mono != c_mono_) {
            c_gain_scale_ = gain_scale;
            c_sample_rate_ = sample_rate;
            c_mono_ = mono;
            changed = true;
        }
        for (auto& band : bands_) {
            Values values;
            for (size_t i = 0; i < values.x.size(); ++i) {
                values.x[i] = band.parameters[i]->load(std::memory_order::relaxed);
            }
            const auto target = band.target_gain->load(std::memory_order::relaxed);
            if (!(values == band.values) || differs(target, band.target)) {
                band.values = values;
                band.target = target;
                changed = true;
            }
        }
        if (changed || first_) {
            updateResponses();
            changed = true;
        }
        if (original != original_) {
            original_ = original;
            changed = true;
        }
        return changed;
    }

    void SoundModel::updateResponses() {
        const auto max_freq = freq_helper::getSliderMax(c_sample_rate_);
        const auto freq_to_w = 2.0 * std::numbers::pi / c_sample_rate_;
        for (size_t i = 0; i < kColumns; ++i) {
            ws_[i] = static_cast<float>(SoundScale::columnToFreq(i) * freq_to_w);
        }
        for (size_t i = 0; i < kNumBands; ++i) {
            // a band outside of the picture has its handle at the edge
            handle_freqs_[i] = std::clamp(static_cast<double>(bands_[i].values.x[kFreq]),
                                          SoundScale::kMinFreq, SoundScale::kMaxFreq);
            ws_[kColumns + i] = static_cast<float>(handle_freqs_[i] * freq_to_w);
        }
        for (auto& band : bands_) {
            const auto& x = band.values.x;
            const auto status = round(x[kStatus]);
            auto& info = band.info;
            info.exists = status != zlp::FilterStatus::kOff;
            info.on = status == zlp::FilterStatus::kOn;
            if (!info.exists) {
                continue;
            }
            // the engine's own holder of parameters, which corrects the order
            zldsp::filter::Empty parameters;
            parameters.setFilterType(static_cast<zldsp::filter::FilterType>(round(x[kType])));
            parameters.setOrder(zlp::POrder::kOrderArray[static_cast<size_t>(round(x[kOrder]))]);
            parameters.setFreq(std::min(static_cast<double>(x[kFreq]), max_freq));
            parameters.setQ(x[kQ]);
            info.type = parameters.getFilterType();
            info.freq = x[kFreq];
            const auto base_gain = scaleGain(x[kGain], c_gain_scale_);
            const auto has_gain = zldsp::filter::isGainFilter(info.type);
            info.dynamic = has_gain && x[kDynamic] > .5f && x[kDynamicBypass] <= .5f;
            info.waiting_gain = has_gain ? base_gain : 0.f;
            info.gain = !has_gain ? 0.f : info.dynamic ? scaleGain(band.target, c_gain_scale_) : base_gain;
            info.live_gain = info.gain;
            parameters.setGain(info.gain);
            band.mode = c_mono_ ? 0 : static_cast<size_t>(round(x[kMode]));

            auto para = parameters.getParas();
            if (x[kScaleOn] > .5f) {
                if (para.filter_type == zldsp::filter::kLowPass) {
                    para.filter_type = zldsp::filter::kScaledLowPass;
                } else if (para.filter_type == zldsp::filter::kHighPass) {
                    para.filter_type = zldsp::filter::kScaledHighPass;
                }
            }
            band.filter.prepare(c_sample_rate_);
            band.filter.setScale(static_cast<double>(x[kScale]) / 100.0);
            band.filter.forceUpdate(para);
            band.filter.updateMagnitudeSquare(ws_, band.full);
            toDb(band.full);
            band.live = band.full;
            band.live_response_gain = info.gain;
        }
        updateHandles();

        std::array<const float*, kNumBands> curves{};
        for (size_t i = 0; i < kNumBands; ++i) {
            if (bands_[i].info.exists && bands_[i].info.on) {
                curves[i] = bands_[i].full.data();
            }
        }
        addUp(curves, full_change_);
    }

    /** a handle sits on the usual sound plus everything the bands do there; its own band counts even if it is off */
    void SoundModel::updateHandles() {
        for (size_t handle = 0; handle < kNumBands; ++handle) {
            if (!bands_[handle].info.exists) {
                continue;
            }
            std::array<float, kNumModes> gains{};
            for (size_t i = 0; i < kNumBands; ++i) {
                if (bands_[i].info.exists && (bands_[i].info.on || i == handle)) {
                    gains[bands_[i].mode] += bands_[i].full[kColumns + handle];
                }
            }
            handle_gains_[handle] = gains[zlp::kStereo] + average(gains[zlp::kLeft], gains[zlp::kRight])
                + average(gains[zlp::kMid], gains[zlp::kSide]);
        }
    }

    bool SoundModel::updateLive() {
        auto changed = false;
        for (size_t i = 0; i < kNumBands; ++i) {
            auto& band = bands_[i];
            if (!playing_ || !band.info.exists || !band.info.dynamic) {
                continue;
            }
            const auto gain = static_cast<float>(p_ref_.getController().getCurrentGain(i));
            band.info.live_gain = gain;
            if (std::abs(gain - band.live_response_gain) < kSameDb) {
                continue;
            }
            band.live_response_gain = gain;
            band.filter.setGain(gain);
            band.filter.updateCoeffs();
            band.filter.updateMagnitudeSquare(std::span(ws_).first(kColumns), std::span(band.live).first(kColumns));
            toDb(std::span(band.live).first(kColumns));
            changed = true;
        }
        return changed;
    }

    bool SoundModel::updateChange(const float portion) {
        auto moving = false;
        for (auto& band : bands_) {
            const auto wanted = band.info.exists && band.info.on && !original_;
            if (!wanted && band.idle) {
                continue;
            }
            const auto& goal = playing_ && band.info.dynamic ? band.live : band.full;
            auto farthest = 0.f;
            for (size_t i = 0; i < kColumns; ++i) {
                const auto distance = (wanted ? goal[i] : 0.f) - band.shown[i];
                band.shown[i] += distance * portion;
                farthest = std::max(farthest, std::abs(distance));
            }
            if (farthest < kSameDb) {
                // close enough: stop here, so that the picture comes to rest
                for (size_t i = 0; i < kColumns; ++i) {
                    band.shown[i] = wanted ? goal[i] : 0.f;
                }
                band.idle = !wanted;
            } else {
                band.idle = false;
            }
            // the last little step has to be shown too
            moving = moving || farthest > 0.f;
        }
        return moving;
    }

    /** the loudness of two equally loud halves after each has its own gain, in dB */
    float SoundModel::average(const float a, const float b) {
        if (std::equal_to{}(a, b)) {
            return a;
        }
        return 10.f * std::log10(.5f * (std::pow(10.f, a * .1f) + std::pow(10.f, b * .1f)));
    }

    /** left and right are averaged, and so are mid and side */
    void SoundModel::addUp(const std::array<const float*, kNumBands>& curves, std::array<float, kColumns>& change) {
        used_modes_.fill(false);
        for (size_t i = 0; i < kNumBands; ++i) {
            if (curves[i] == nullptr) {
                continue;
            }
            const auto mode = bands_[i].mode;
            if (!used_modes_[mode]) {
                used_modes_[mode] = true;
                sums_[mode].fill(0.f);
            }
            zldsp::vector::add(sums_[mode].data(), curves[i], kColumns);
        }
        change.fill(0.f);
        if (used_modes_[zlp::kStereo]) {
            change = sums_[zlp::kStereo];
        }
        for (const auto first : {static_cast<size_t>(zlp::kLeft), static_cast<size_t>(zlp::kMid)}) {
            if (!used_modes_[first] && !used_modes_[first + 1]) {
                continue;
            }
            for (size_t j = 0; j < kColumns; ++j) {
                change[j] += average(used_modes_[first] ? sums_[first][j] : 0.f,
                                     used_modes_[first + 1] ? sums_[first + 1][j] : 0.f);
            }
        }
    }

    void SoundModel::publish() {
        auto& frame = frames_->getWriter();

        std::array<const float*, kNumBands> shown{}, pushes{};
        for (size_t i = 0; i < kNumBands; ++i) {
            const auto& band = bands_[i];
            if (band.idle) {
                continue;
            }
            shown[i] = pushes[i] = band.shown.data();
            if (band.mode != zlp::kStereo) {
                for (size_t j = 0; j < kColumns; ++j) {
                    averaged_[i][j] = average(band.shown[j], 0.f);
                }
                pushes[i] = averaged_[i].data();
            }
        }
        addUp(shown, change_);
        frame.change = change_;
        frame.share.update(frame.change, pushes);

        frame.before = usual_.getLine();
        constexpr auto kLevelPerDb = 1.f / SoundScale::kRangeDb;
        for (size_t i = 0; i < kColumns; ++i) {
            frame.after[i] = frame.before[i] + frame.change[i] * kLevelPerDb;
        }
        if (playing_) {
            constexpr auto kLast = static_cast<int>(kColumns) - 1;
            for (int i = 0; i <= kLast; ++i) {
                auto sum = 0.f;
                for (int k = -3; k <= 3; ++k) {
                    sum += eased_[static_cast<size_t>(std::clamp(i + k, 0, kLast))];
                }
                const auto j = static_cast<size_t>(i);
                frame.now[j] = std::min(frame.after[j], sum / 7.f + frame.change[j] * kLevelPerDb);
            }
        } else {
            frame.now = frame.after;
        }

        for (size_t i = 0; i < kNumBands; ++i) {
            frame.bands[i] = bands_[i].info;
            frame.bands[i].level = SoundScale::valueAtFreq(frame.before, handle_freqs_[i])
                + handle_gains_[i] * kLevelPerDb;
        }
        frame.top_db = top_db_;
        frame.playing = playing_;
        frame.easing = since_change_ < kEaseSeconds || usual_.isEasing();
        frame.original = original_;
        frame.has_sound = usual_.hasSound();
        frames_->publish();
    }
}
