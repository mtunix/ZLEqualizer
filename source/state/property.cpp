// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "property.hpp"

#include "state_schema.hpp"

namespace zlstate {
    Property::Property() {
    }

    Property::Property(juce::AudioProcessorValueTreeState& apvts) {
        loadAPVTS(apvts);
    }

    void Property::loadAPVTS(juce::AudioProcessorValueTreeState& apvts) {
        std::lock_guard<std::mutex> lock_guard{mutex_};
        if (checkCreateDirectory()) {
            if (const auto xml = juce::XmlDocument::parse(kUIPath); xml) {
                const auto loaded_state = juce::ValueTree::fromXml(*xml);
                if (!loaded_state.hasType(zlstate::schema::kUISettings) &&
                    !loaded_state.hasType(zlstate::schema::legacy::kUISettings)) {
                    return;
                }
                saved_ = loaded_state;

                juce::ValueTree migrated_state(zlstate::schema::kUISettings);
                migrated_state.copyPropertiesAndChildrenFrom(loaded_state, nullptr);
                apvts.replaceState(migrated_state);

                if (loaded_state.hasType(zlstate::schema::legacy::kUISettings)) {
                    if (const auto migrated_xml = migrated_state.createXml(); migrated_xml) {
                        migrated_xml->writeTo(kUIPath);
                    }
                }
            }
        }
    }

    void Property::saveAPVTS(juce::AudioProcessorValueTreeState& apvts) {
        std::lock_guard<std::mutex> lock{mutex_};
        if (checkCreateDirectory()) {
            if (const auto xml = apvts.copyState().createXml(); xml) {
                if (!xml->writeTo(kUIPath)) {
                    return;
                }
            }
        }
    }

    bool Property::isSaved(const juce::String& id) const {
        return saved_.getChildWithProperty("id", id).isValid();
    }

    bool Property::checkCreateDirectory() const {
        // create directory if not exists
        if (!kPath.isDirectory()) {
            if (!kPath.createDirectory()) {
                return false;
            }
        }
        // check if UI preset exists
        if (kUIPath.existsAsFile()) {
            return true;
        }
        // no -> create a blank UI preset
        const auto res = kUIPath.create();
        return res.wasOk();
    }
}
