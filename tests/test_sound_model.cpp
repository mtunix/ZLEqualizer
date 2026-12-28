// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "sound_rig.hpp"

#include <complex>
#include <numbers>

namespace {
    using namespace zlpanel::sound;
    using zltest::RigBand;
    using zltest::SoundRig;

    using Curve = std::array<float, kColumns>;

    size_t getColumn(const double freq) {
        return SoundScale{}.xToColumn(SoundScale{}.freqToX(freq));
    }

    float getHighest(const Curve& curve) {
        return *std::max_element(curve.begin(), curve.end());
    }

    float getDistance(const Curve& a, const Curve& b) {
        auto farthest = 0.f;
        for (size_t i = 0; i < kColumns; ++i) {
            farthest = std::max(farthest, std::abs(a[i] - b[i]));
        }
        return farthest;
    }

    class SoundModelTest final : public juce::UnitTest {
    public:
        SoundModelTest() : juce::UnitTest("Sound model", "sound_view") {
        }

        void runTest() override {
            testResponses();
            testParameters();
            testEasing();
            testMeasured();
            testDynamic();
            testPlaying();
            testHold();
            testRange();
            testRoom();
            testMemory();
        }

    private:
        /**
         * what the engine does to the sound at some columns, in dB, averaged over both channels
         *
         * A click goes through the left and then the right channel; both answers are looked at by frequency.
         */
        static std::vector<float> measure(const std::vector<RigBand>& bands, const float pass_scale,
                                          const std::vector<size_t>& columns) {
            constexpr auto kRate = 192000.0;
            constexpr size_t kLength = 1 << 16;
            std::vector<double> power(columns.size());
            for (size_t input = 0; input < 2; ++input) {
                const auto rig = std::make_unique<SoundRig>(kRate);
                rig->setModelOn(false);
                apply(*rig, bands, pass_scale);
                // the filters are ready after some silence
                rig->play(rig->makeSilence(.05));
                SoundRig::Samples click;
                click.fill(std::vector<float>(kLength));
                click[input][0] = 1.f;
                const auto output = rig->play(click);
                for (size_t i = 0; i < columns.size(); ++i) {
                    const auto step = std::polar(1.0, -2.0 * std::numbers::pi
                                                 * SoundScale::columnToFreq(columns[i]) / kRate);
                    for (const auto& channel : output) {
                        // Horner's rule, from the last sample to the first
                        std::complex<double> sum{};
                        for (size_t k = channel.size(); k-- > 0;) {
                            sum = sum * step + static_cast<double>(channel[k]);
                        }
                        power[i] += .5 * std::norm(sum);
                    }
                }
            }
            std::vector<float> result;
            for (const auto x : power) {
                result.push_back(static_cast<float>(10.0 * std::log10(std::max(x, 1e-12))));
            }
            return result;
        }

        static void apply(SoundRig& rig, const std::vector<RigBand>& bands, const float pass_scale) {
            for (size_t i = 0; i < bands.size(); ++i) {
                if (pass_scale >= 0.f) {
                    rig.set(zlp::PPassScaleON::kID, i, 1.f);
                    rig.set(zlp::PPassScaleV::kID, i, pass_scale);
                }
                rig.setBand(i, bands[i]);
            }
        }

        void compare(const juce::String& name, const std::vector<RigBand>& bands, const float pass_scale = -1.f) {
            std::vector<size_t> columns;
            for (size_t i = 0; i < kColumns; i += 13) {
                columns.push_back(i);
            }
            const auto measured = measure(bands, pass_scale, columns);
            const auto rig = std::make_unique<SoundRig>(192000.0);
            apply(*rig, bands, pass_scale);
            rig->wait(.02);
            const auto& change = rig->model.getFrame().change;
            auto farthest = 0.f;
            for (size_t i = 0; i < columns.size(); ++i) {
                // below that nothing is seen any more
                if (measured[i] > -60.f) {
                    farthest = std::max(farthest, std::abs(change[columns[i]] - measured[i]));
                } else {
                    expectLessThan(change[columns[i]], -55.f, name);
                }
            }
            expectLessThan(farthest, .5f, name + " is wrong by " + juce::String(farthest, 2) + " dB");
        }

        void testResponses() {
            using namespace zldsp::filter;
            beginTest("The change is what the engine does, for every filter type");
            for (int type = 0; type < zlp::PFilterType::kChoices.size(); ++type) {
                for (const auto order : {0, 1, 2, 4, 6}) {
                    for (const auto gain : {-9.f, 6.f}) {
                        if (gain > 0.f && !isGainFilter(static_cast<FilterType>(type))) {
                            continue;
                        }
                        compare(zlp::PFilterType::kChoices[type] + " with slope " + zlp::POrder::kChoices[order]
                                    + " and " + juce::String(gain) + " dB",
                                {{static_cast<FilterType>(type), 700.f, gain, 1.1f, order}});
                    }
                }
            }

            beginTest("The change is what the engine does, for scaled low and high pass");
            for (const auto type : {kLowPass, kHighPass}) {
                for (const auto scale : {0.f, 40.f, 100.f}) {
                    compare("scaled pass " + juce::String(scale), {{type, 900.f, 0.f, .707f, 2}}, scale);
                }
            }

            beginTest("Left, right, mid and side count with half of the power");
            for (const auto mode : {zlp::kLeft, zlp::kRight, zlp::kMid, zlp::kSide}) {
                compare("mode " + juce::String(static_cast<int>(mode)), {{kPeak, 700.f, 8.f, 1.f, 1, mode}});
                compare("mode " + juce::String(static_cast<int>(mode)), {{kNotch, 700.f, 0.f, 1.f, 1, mode}});
            }
            compare("left and right", {{kPeak, 700.f, 6.f, 1.f, 1, zlp::kLeft},
                                       {kPeak, 700.f, 6.f, 1.f, 1, zlp::kRight}});
            compare("mid, side and stereo", {{kPeak, 700.f, 6.f, 1.f, 1, zlp::kMid},
                                             {kPeak, 900.f, -9.f, 1.f, 1, zlp::kSide}, {kLowShelf, 300.f, 3.f}});

            beginTest("Several bands together");
            compare("start", zltest::getStartBands());
        }

        void testParameters() {
            const auto rig = std::make_unique<SoundRig>();
            const auto middle = getColumn(1000.0);

            beginTest("No bands, no change, a flat line at mid height");
            rig->wait(.1);
            const auto& model = rig->model;
            expectEquals(getHighest(model.getFrame().change), 0.f);
            expectEquals(getHighest(model.getFrame().before), .5f);
            expect(!model.getFrame().has_sound);
            expect(!model.getFrame().playing);
            expect(!model.getFrame().bands[0].exists);

            beginTest("A band is described as it is");
            rig->setBand(0, {zldsp::filter::kPeak, 1000.f, 6.f, 1.f});
            rig->wait(1.0);
            const auto band = model.getFrame().bands[0];
            expect(band.exists && band.on && !band.dynamic);
            expectWithinAbsoluteError(band.freq, 1000.0, .01);
            expectWithinAbsoluteError(band.gain, 6.f, .01f);
            expectWithinAbsoluteError(model.getFrame().change[middle], 6.f, .02f);
            expectWithinAbsoluteError(band.level, .5f + 6.f / 64.f, .001f);
            expectEquals(model.getFrame().share.getStrongest(middle), 0);

            beginTest("total_gain_scale scales what is shown");
            rig->set(zlp::PGainScale::kID, 50.f);
            rig->wait(1.0);
            expectWithinAbsoluteError(model.getFrame().change[middle], 3.f, .02f);
            expectWithinAbsoluteError(model.getFrame().bands[0].gain, 3.f, .01f);
            rig->set(zlp::PGainScale::kID, 100.f);

            beginTest("A band that is switched off changes nothing, but its handle stays");
            rig->set(zlp::PFilterStatus::kID, 0, static_cast<float>(zlp::FilterStatus::kBypass));
            rig->wait(1.0);
            expectEquals(getHighest(model.getFrame().change), 0.f);
            expect(model.getFrame().bands[0].exists && !model.getFrame().bands[0].on);
            expectWithinAbsoluteError(model.getFrame().bands[0].level, .5f + 6.f / 64.f, .001f);
            rig->set(zlp::PFilterStatus::kID, 0, static_cast<float>(zlp::FilterStatus::kOn));

            beginTest("Original: no change, and the handle stays too");
            rig->set(zlp::PBypass::kID, 1.f);
            rig->wait(1.0);
            expect(model.getFrame().original);
            expectEquals(getHighest(model.getFrame().change), 0.f);
            expectWithinAbsoluteError(model.getFrame().bands[0].level, .5f + 6.f / 64.f, .001f);
            rig->set(zlp::PBypass::kID, 0.f);

            beginTest("Deleting it leaves nothing");
            rig->set(zlp::PFilterStatus::kID, 0, static_cast<float>(zlp::FilterStatus::kOff));
            rig->wait(1.0);
            expect(!model.getFrame().bands[0].exists);
            expectEquals(getHighest(model.getFrame().change), 0.f);

            beginTest("Nothing to do, no new frame");
            expect(!rig->model.update(.016));
            expect(!rig->model.pull());
        }

        void testEasing() {
            beginTest("A change eases in, also without sound, and comes to rest");
            const auto rig = std::make_unique<SoundRig>();
            const auto middle = getColumn(1000.0);
            rig->wait(.1);
            rig->setBand(0, {zldsp::filter::kPeak, 1000.f, 6.f, 1.f});
            expect(rig->model.update(1.0 / 60.0));
            rig->model.pull();
            const auto first = static_cast<float>(1.0 - std::exp(-22.0 / 60.0));
            expectWithinAbsoluteError(rig->model.getFrame().change[middle], 6.f * first, .02f);
            // the handle is there at once
            expectWithinAbsoluteError(rig->model.getFrame().bands[0].level, .5f + 6.f / 64.f, .001f);
            rig->wait(1.0);
            expect(!rig->model.update(1.0 / 60.0));

            beginTest("While a deleted band fades out its colour stays");
            rig->set(zlp::PFilterStatus::kID, 0, static_cast<float>(zlp::FilterStatus::kOff));
            rig->model.update(1.0 / 60.0);
            rig->model.pull();
            expectGreaterThan(rig->model.getFrame().change[middle], 3.f);
            expectEquals(rig->model.getFrame().share.getStrongest(middle), 0);

            beginTest("The first picture does not move");
            const auto other = std::make_unique<SoundRig>();
            other->setBand(0, {zldsp::filter::kPeak, 1000.f, 6.f, 1.f});
            other->model.update(1.0 / 60.0);
            other->model.pull();
            expectWithinAbsoluteError(other->model.getFrame().change[middle], 6.f, .02f);
        }

        /** how far two lines in dB are apart where the first is well inside the picture */
        float getError(const SoundRig& a, const Curve& line_a, const SoundRig& b, const Curve& line_b,
                       const float offset = 0.f) {
            auto farthest = 0.f;
            auto count = 0;
            for (size_t i = 0; i < kColumns; ++i) {
                if (line_a[i] > .08f && line_b[i] > .08f && line_a[i] < .99f && line_b[i] < .99f) {
                    farthest = std::max(farthest, std::abs(a.toDb(line_a[i]) + offset - b.toDb(line_b[i])));
                    ++count;
                }
            }
            expectGreaterThan(count, 400);
            return farthest;
        }

        /** what the analyzer makes of a response: 1/12 octave of power, then the smoothing of UsualLevel */
        static Curve blur(const Curve& response) {
            constexpr auto kLast = static_cast<int>(kColumns) - 1;
            const auto at = [kLast](const Curve& curve, const int i) {
                return curve[static_cast<size_t>(std::clamp(i, 0, kLast))];
            };
            const auto per_octave = 1.0 / std::log2(SoundScale::columnToFreq(1) / SoundScale::columnToFreq(0));
            const auto half = static_cast<int>(std::round(per_octave / 24.0));
            Curve power{}, result{};
            for (int i = 0; i <= kLast; ++i) {
                auto sum = 0.f;
                for (int k = -half; k <= half; ++k) {
                    sum += std::pow(10.f, .1f * at(response, i + k));
                }
                power[static_cast<size_t>(i)] = 10.f * std::log10(sum / static_cast<float>(2 * half + 1));
            }
            constexpr auto kSmooth = UsualLevel::kSmooth;
            for (int i = 0; i <= kLast; ++i) {
                auto sum = 0.f;
                for (int k = -kSmooth; k <= kSmooth; ++k) {
                    sum += static_cast<float>(kSmooth + 1 - std::abs(k)) * at(power, i + k);
                }
                result[static_cast<size_t>(i)] = sum / static_cast<float>((kSmooth + 1) * (kSmooth + 1));
            }
            return result;
        }

        void testMeasured() {
            beginTest("Steady noise: the after line is what is measured behind the EQ, within 1.5 dB");
            const auto rig = std::make_unique<SoundRig>(), behind = std::make_unique<SoundRig>();
            rig->setBands(zltest::getStartBands());
            const auto noise = rig->makeNoise(6.0, .1f);
            behind->play(rig->play(noise));
            const auto& frame_in = rig->model.getFrame();
            const auto& measured = behind->model.getFrame().before;
            // the analyzer fills the tip of a narrow cut, which the computed line shows at its true depth
            auto seen = frame_in.before;
            const auto change = blur(frame_in.change);
            for (size_t i = 0; i < kColumns; ++i) {
                seen[i] += change[i] / SoundScale::kRangeDb;
            }
            const auto error = getError(*rig, seen, *behind, measured);
            logMessage("the largest error is " + juce::String(error, 2) + " dB, and "
                + juce::String(getError(*rig, frame_in.after, *behind, measured), 2)
                + " dB without regard to the blur of the measurement");
            expectLessThan(error, 1.5f);

            beginTest("6 dB more in the EQ and sound that is 6 dB louder give the same line");
            const auto boosted = std::make_unique<SoundRig>(), louder = std::make_unique<SoundRig>();
            boosted->setBand(0, {zldsp::filter::kFlatGain, 1000.f, 6.f});
            boosted->play(noise);
            auto loud = noise;
            const auto factor = std::pow(10.f, 6.f / 20.f);
            for (auto& channel : loud) {
                for (auto& x : channel) {
                    x *= factor;
                }
            }
            louder->play(loud);
            expectLessThan(getError(*boosted, boosted->model.getFrame().after,
                                    *louder, louder->model.getFrame().before), .3f);
            const auto& frame = boosted->model.getFrame();
            const SoundScale scale;
            const auto column = getColumn(1000.0);
            expectWithinAbsoluteError(scale.levelToY(frame.before[column]) - scale.levelToY(frame.after[column]),
                                      6.f * 11.f, .2f);

            beginTest("The level right now is never above the after line");
            for (size_t i = 0; i < kColumns; ++i) {
                expect(frame.now[i] <= frame.after[i]);
            }
        }

        void testDynamic() {
            const auto rig = std::make_unique<SoundRig>();
            const auto middle = getColumn(1000.0);
            rig->setBand(0, {zldsp::filter::kPeak, 1000.f, 0.f, 1.f});
            rig->set(zlp::PTargetGain::kID, 0, -8.f);
            rig->set(zlp::PThresholdMode::kID, 0, 0.f);
            rig->set(zlp::PThresholdReference::kID, 0, 0.f);
            rig->set(zlp::PAbsoluteThreshold::kID, 0, -45.f);
            rig->set(zlp::PSideFreq::kID, 0, 1000.f);
            rig->set(zlp::PDynamicON::kID, 0, 1.f);
            const auto& model = rig->model;

            beginTest("While stopped a dynamic band shows all it can do");
            rig->wait(1.0);
            expect(model.getFrame().bands[0].dynamic);
            expectWithinAbsoluteError(model.getFrame().change[middle], -8.f, .02f);

            beginTest("While quiet sound plays it waits, and its handle stays");
            const auto level = model.getFrame().bands[0].level;
            rig->play(rig->makeNoise(2.0, .001f));
            expect(model.getFrame().playing);
            expectWithinAbsoluteError(model.getFrame().bands[0].live_gain, 0.f, .1f);
            expectWithinAbsoluteError(model.getFrame().change[middle], 0.f, .1f);
            const auto shift = SoundScale::valueAtFreq(model.getFrame().before, 1000.0) - .5f;
            expectWithinAbsoluteError(model.getFrame().bands[0].level, level + shift, .001f);

            beginTest("While loud sound plays it shows what it does right now");
            rig->play(rig->makeNoise(2.0, .5f));
            const auto gain = static_cast<float>(rig->processor.getController().getCurrentGain(0));
            expectLessThan(gain, -6.f);
            expectWithinAbsoluteError(model.getFrame().bands[0].live_gain, gain, .01f);
            expectWithinAbsoluteError(model.getFrame().change[middle], gain, 1.f);

            beginTest("With its dynamics bypassed it is a normal band");
            rig->set(zlp::PDynamicBypass::kID, 0, 1.f);
            rig->wait(1.0);
            expect(!model.getFrame().bands[0].dynamic);
            expectWithinAbsoluteError(model.getFrame().change[middle], 0.f, .02f);
        }

        void testPlaying() {
            const auto rig = std::make_unique<SoundRig>();
            const auto& model = rig->model;

            beginTest("Playing lasts 300 ms after the last sound");
            rig->play(rig->makeNoise(.5, .1f));
            expect(model.getFrame().playing);
            rig->wait(.25);
            expect(model.getFrame().playing);
            rig->wait(.1);
            expect(!model.getFrame().playing);

            beginTest("Silence from the host is no sound and changes nothing");
            rig->play(rig->makeNoise(4.0, .1f));
            rig->wait(1.0);
            const auto before = model.getFrame().before;
            rig->play(rig->makeSilence(5.0));
            expect(!model.getFrame().playing);
            expectLessThan(getDistance(model.getFrame().before, before), .001f);
            expect(!rig->model.update(.016));
        }

        void testHold() {
            beginTest("The before line and the range stand still while held");
            const auto rig = std::make_unique<SoundRig>();
            const auto& model = rig->model;
            rig->play(rig->makeNoise(1.0, .01f));
            rig->model.setHeld(true);
            rig->play(rig->makeNoise(.1, .01f));
            const auto before = model.getFrame().before;
            const auto top_db = model.getFrame().top_db;
            rig->play(rig->makeNoise(5.0, .5f));
            expect(model.getFrame().before == before);
            expectEquals(model.getFrame().top_db, top_db);

            beginTest("Afterwards they follow");
            rig->model.setHeld(false);
            rig->play(rig->makeNoise(4.0, .5f));
            expectGreaterThan(model.getFrame().top_db, top_db + 10.f);
            expectLessThan(getHighest(model.getFrame().before), .95f);
        }

        void testRange() {
            beginTest("Quiet and loud sound are both well in the picture after a few seconds");
            for (const auto gain : {.0005f, .02f, .9f}) {
                const auto rig = std::make_unique<SoundRig>();
                rig->play(rig->makeNoise(4.5, gain));
                expectWithinAbsoluteError(getHighest(rig->model.getFrame().before), .79f, .03f);
            }

            beginTest("Then the range stays, also when the sound gets a little louder or quieter");
            const auto rig = std::make_unique<SoundRig>();
            const auto& model = rig->model;
            rig->play(rig->makeNoise(4.0, .1f));
            const auto top_db = model.getFrame().top_db;
            rig->play(rig->makeNoise(10.0, .18f));
            expectEquals(model.getFrame().top_db, top_db);
            rig->play(rig->makeNoise(10.0, .03f));
            expectEquals(model.getFrame().top_db, top_db);

            beginTest("It moves when the sound leaves the picture");
            rig->play(rig->makeNoise(20.0, .9f));
            expectGreaterThan(model.getFrame().top_db, top_db + 5.f);
            expectLessThan(getHighest(model.getFrame().before), .95f);
        }

        /** how high the after line and the handles are */
        static float getHighestPoint(const SoundFrame& frame) {
            auto highest = getHighest(frame.after);
            for (const auto& band : frame.bands) {
                highest = std::max(highest, band.exists ? band.level : 0.f);
            }
            return highest;
        }

        void testRoom() {
            for (const auto gain : {0.f, 12.f, 24.f}) {
                const auto what = juce::String(gain) + " dB";
                beginTest("Loud sound after quiet sound: everything is in the picture after 2 s, with " + what);
                const auto rig = std::make_unique<SoundRig>();
                const auto& model = rig->model;
                rig->setBand(0, {zldsp::filter::kPeak, 3000.f, gain, 1.f});
                rig->play(rig->makeNoise(5.0, .003f));
                expectLessThan(getHighestPoint(model.getFrame()), .95f, what);
                expectGreaterThan(getHighestPoint(model.getFrame()), .7f, what);
                auto top_db = model.getFrame().top_db;
                auto moves = 0;
                auto before = model.getFrame().before;
                for (auto time = 0.0; time < 25.0; time += .05) {
                    rig->play(rig->makeNoise(.05, .9f));
                    const auto& frame = model.getFrame();
                    if (time > 2.0) {
                        expectLessThan(getHighestPoint(frame), .97f, what + " after " + juce::String(time, 2) + " s");
                    }
                    // it glides, and does not go to and fro
                    expectLessThan(getDistance(frame.before, before), .12f, what);
                    before = frame.before;
                    expectGreaterOrEqual(frame.top_db, top_db, what);
                    moves += frame.top_db > top_db ? 1 : 0;
                    top_db = frame.top_db;
                }
                logMessage(what + ": the range moved " + juce::String(moves) + " times");
                expect(moves >= 1 && moves <= 4, what + ": " + juce::String(moves));
                expectGreaterThan(getHighestPoint(model.getFrame()), .7f, what);

                beginTest("Then it stays, and comes down when it is quiet for long, with " + what);
                rig->play(rig->makeNoise(5.0, .003f));
                expectEquals(model.getFrame().top_db, top_db, what);
                rig->play(rig->makeNoise(60.0, .003f));
                expectLessThan(model.getFrame().top_db, top_db - 20.f, what);
                expectLessThan(getHighestPoint(model.getFrame()), .95f, what);
            }

            beginTest("Sound that changes all the time does not move the range all the time");
            {
                const auto rig = std::make_unique<SoundRig>();
                rig->setBand(0, {zldsp::filter::kPeak, 3000.f, 12.f, 1.f});
                rig->play(rig->makeNoise(6.0, .3f));
                auto top_db = rig->model.getFrame().top_db;
                auto moves = 0;
                for (int i = 0; i < 40; ++i) {
                    rig->play(rig->makeNoise(.4, i % 2 == 0 ? .05f : .5f));
                    moves += std::abs(rig->model.getFrame().top_db - top_db) > .01f ? 1 : 0;
                    top_db = rig->model.getFrame().top_db;
                }
                expect(moves <= 2, juce::String(moves));
            }

            beginTest("A band that is pulled over the top while held: nothing moves before it is let go");
            for (const auto playing : {true, false}) {
                const auto what = juce::String(playing ? "playing" : "stopped");
                const auto rig = std::make_unique<SoundRig>();
                const auto& model = rig->model;
                rig->setBand(0, {zldsp::filter::kPeak, 3000.f, 0.f, 1.f});
                rig->play(rig->makeNoise(5.0, .3f));
                rig->model.setHeld(true);
                rig->play(rig->makeNoise(.1, .3f));
                const auto before = model.getFrame().before;
                const auto top_db = model.getFrame().top_db;
                rig->set(zlp::PGain::kID, 0, 24.f);
                const auto go = [&](const double seconds) {
                    if (playing) {
                        rig->play(rig->makeNoise(seconds, .3f));
                    } else {
                        rig->wait(seconds);
                    }
                };
                go(4.0);
                expect(model.getFrame().before == before, what);
                expectEquals(model.getFrame().top_db, top_db, what);
                expectGreaterThan(getHighestPoint(model.getFrame()), 1.f, what);
                rig->model.setHeld(false);
                go(1.0);
                expectLessThan(getHighestPoint(model.getFrame()), .95f, what);
                expectGreaterThan(model.getFrame().top_db, top_db + 5.f, what);
            }
        }

        void testMemory() {
            beginTest("The processor remembers the line while the editor is closed");
            const auto rig = std::make_unique<SoundRig>();
            rig->play(rig->makeNoise(4.0, .1f));
            const auto before = rig->model.getFrame().before;
            const auto top_db = rig->model.getFrame().top_db;
            rig->model.save(rig->processor.sound_memory_);

            const auto reopened = std::make_unique<SoundModel>(rig->processor);
            reopened->start();
            reopened->stop();
            reopened->update(.016);
            reopened->pull();
            expectLessThan(getDistance(reopened->getFrame().before, before), .01f);
            expectEquals(reopened->getFrame().top_db, top_db);
            expect(reopened->getFrame().has_sound);
            expect(rig->processor.sound_memory_.sample_rate > 0.0);

            beginTest("Another sample rate makes it forget");
            rig->prepare(44100.0);
            reopened->update(.016);
            reopened->pull();
            expect(!reopened->getFrame().has_sound);
            expectEquals(getHighest(reopened->getFrame().before), .5f);
            reopened->save(rig->processor.sound_memory_);
            expectEquals(rig->processor.sound_memory_.sample_rate, 0.0);

            beginTest("What was learned is not part of the saved state");
            juce::MemoryBlock state;
            rig->processor.getStateInformation(state);
            const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
            expectEquals(xml->getNumChildElements(), 2);
        }
    };

    SoundModelTest sound_model_test;
}
