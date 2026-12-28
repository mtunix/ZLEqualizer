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
#include <map>
#include <set>
#include <vector>

#include "PluginProcessor.hpp"
#include "skipped.hpp"

#include "../source/panel/sound_view/band_edit.hpp"
#include "../source/panel/sound_view/input_state.hpp"

namespace zltest {
    /** the mouse and the keys as the test holds them, and a clock that stands still in between; as long as it exists */
    class FakeInput final : public zlpanel::sound::InputState {
    public:
        juce::ModifierKeys buttons;
        std::set<int> keys;
        double milliseconds{1000.0};

        juce::ModifierKeys getMouseButtons() const override { return buttons; }

        bool isKeyDown(const juce::KeyPress& key) const override { return keys.contains(key.getKeyCode()); }

        double getMilliseconds() const override { return milliseconds; }

    private:
        ScopedReplacement replacement_{*this};
    };

    /** what a host hears about the parameters */
    class HostLog final : public juce::AudioProcessorListener {
    public:
        struct Counts {
            int begins{0}, values{0}, ends{0};
        };

        explicit HostLog(PluginProcessor& processor) :
            processor_(processor) {
            processor_.addListener(this);
        }

        ~HostLog() override { processor_.removeListener(this); }

        void clear() { counts_.clear(); }

        /** nothing at all was heard */
        [[nodiscard]] bool isEmpty() const { return counts_.empty(); }

        [[nodiscard]] Counts get(const zlpanel::sound::BandPara para, const size_t band = 0) const {
            const auto id = zlpanel::sound::kBandParaIDs[static_cast<size_t>(para)] + std::to_string(band);
            const auto found = counts_.find(processor_.parameters_.getParameter(id)->getParameterIndex());
            return found == counts_.end() ? Counts{} : found->second;
        }

        /** every parameter that began a gesture also ended it, and no value came outside of one */
        [[nodiscard]] bool isBalanced() const {
            return std::ranges::all_of(counts_, [](const auto& entry) {
                return entry.second.begins == entry.second.ends && entry.second.begins > 0;
            });
        }

    private:
        PluginProcessor& processor_;
        std::map<int, Counts> counts_;

        void audioProcessorParameterChanged(juce::AudioProcessor*, const int index, float) override {
            ++counts_[index].values;
        }

        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {
        }

        void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, const int index) override {
            ++counts_[index].begins;
        }

        void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, const int index) override {
            ++counts_[index].ends;
        }
    };

    /** a processor with what the panel needs to edit its bands */
    struct BandFixture {
        PluginProcessor processor;
        zlpanel::sound::EditHistory history{processor.parameters_};
        zlpanel::sound::BandEdit edit{processor.parameters_, history};
        zlpanel::sound::BandParameters parameters{processor.parameters_};

        /** as the host does it when it plays automation: no gesture */
        void automate(const zlpanel::sound::BandPara para, const double value, const size_t band = 0) {
            auto& p = parameters.get(band, para);
            p.setValueNotifyingHost(p.convertTo0to1(static_cast<float>(value)));
        }

        [[nodiscard]] double get(const zlpanel::sound::BandPara para, const size_t band = 0) const {
            return parameters.getValue(band, para);
        }

        /** the value of every parameter of the plugin */
        [[nodiscard]] std::vector<float> readAll() const {
            std::vector<float> values;
            for (const auto* p : processor.getParameters()) {
                values.push_back(p->getValue());
            }
            return values;
        }
    };
}
