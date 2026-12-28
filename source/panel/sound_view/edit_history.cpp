// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "edit_history.hpp"

#include <algorithm>

namespace zlpanel::sound {
    EditHistory::EditHistory(juce::AudioProcessorValueTreeState& parameters) :
        state_(parameters), parameters_(parameters) {
        state_.state.addListener(this);
    }

    EditHistory::~EditHistory() {
        state_.state.removeListener(this);
    }

    void EditHistory::begin() {
        forgetIfOutdated();
        ++depth_;
    }

    void EditHistory::touch(const size_t band, const BandPara para) {
        jassert(isOpen());
        if (!isOpen()) {
            return;
        }
        auto& change = getChange(band);
        const auto i = static_cast<size_t>(para);
        if (!change.touched[i]) {
            change.touched.set(i);
            change.before[i] = parameters_.get(band, para).getValue();
        }
    }

    const BandMemory& EditHistory::getMemory(const size_t band) {
        forgetIfOutdated();
        return memories_[band];
    }

    void EditHistory::setMemory(const size_t band, const BandMemory& memory) {
        jassert(isOpen());
        if (isOpen()) {
            getChange(band);
            memories_[band] = memory;
        }
    }

    EditHistory::BandChange& EditHistory::getChange(const size_t band) {
        const auto found = std::ranges::find(open_, band, &BandChange::band);
        if (found != open_.end()) {
            return *found;
        }
        auto& change = open_.emplace_back(BandChange{band, {}, parameters_.read(band), {}, memories_[band], {}});
        // the engine may change these as a consequence
        for (const auto linked : {BandPara::kSideFilterType, BandPara::kSideFreq, BandPara::kSideQ}) {
            change.touched.set(static_cast<size_t>(linked));
        }
        return change;
    }

    void EditHistory::end() {
        jassert(isOpen());
        if (depth_ == 0 || --depth_ > 0) {
            return;
        }
        Step step;
        std::swap(step, open_);
        for (auto& change : step) {
            change.after = parameters_.read(change.band);
            change.memory_after = memories_[change.band];
            for (size_t i = 0; i < kBandParas; ++i) {
                if (juce::exactlyEqual(change.before[i], change.after[i])) {
                    change.touched.reset(i);
                }
            }
        }
        std::erase_if(step, [](const BandChange& change) { return change.touched.none(); });
        if (is_outdated_.load(std::memory_order::acquire) || step.empty()) {
            return;
        }
        past_.push_back(std::move(step));
        if (past_.size() > kMaxSteps) {
            past_.pop_front();
        }
        future_.clear();
    }

    bool EditHistory::canUndo() {
        forgetIfOutdated();
        return !past_.empty();
    }

    bool EditHistory::canRedo() {
        forgetIfOutdated();
        return !future_.empty();
    }

    std::optional<size_t> EditHistory::undo() {
        return move(past_, future_, true);
    }

    std::optional<size_t> EditHistory::redo() {
        return move(future_, past_, false);
    }

    void EditHistory::clear() {
        open_.clear();
        past_.clear();
        future_.clear();
        memories_ = {};
    }

    void EditHistory::forgetIfOutdated() {
        if (is_outdated_.exchange(false, std::memory_order::acquire)) {
            clear();
        }
    }

    std::optional<size_t> EditHistory::move(std::deque<Step>& from, std::deque<Step>& to, const bool back) {
        forgetIfOutdated();
        if (isOpen() || from.empty()) {
            return std::nullopt;
        }
        const auto step = std::move(from.back());
        from.pop_back();
        for (const auto& change : step) {
            // what the step did not touch stays as it is now, for example if the host automates it
            auto target = parameters_.read(change.band);
            for (size_t i = 0; i < kBandParas; ++i) {
                if (change.touched[i]) {
                    target[i] = back ? change.before[i] : change.after[i];
                }
            }
            parameters_.write(change.band, target, [&](const BandPara para, const float value) {
                auto& p = parameters_.get(change.band, para);
                p.beginChangeGesture();
                p.setValueNotifyingHost(value);
                p.endChangeGesture();
            });
            memories_[change.band] = back ? change.memory_before : change.memory_after;
        }
        const auto band = step.front().band;
        to.push_back(step);
        return band;
    }

    void EditHistory::valueTreeRedirected(juce::ValueTree&) {
        is_outdated_.store(true, std::memory_order::release);
    }
}
