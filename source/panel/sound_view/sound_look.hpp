// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <array>
#include <cstddef>

#include <juce_graphics/juce_graphics.h>

/**
 * colours, sizes and times of the new interface, from docs/new-interface/SPEC.md
 *
 * sizes are in pixels at 1280x800; multiply them by SoundScale::getUnit()
 */
namespace zlpanel::sound::look {
    // colours

    inline const juce::Colour kBackground{0xff12171c};
    /** top bar and panel */
    inline const juce::Colour kBar{0xff1b2229};
    inline const juce::Colour kPanelOutline{0xff36424d};
    inline const juce::Colour kPanelShadow{0x73000000};
    inline const juce::Colour kButton{0xff2a343d};
    inline const juce::Colour kButtonHover{0xff36424d};
    inline const juce::Colour kButtonPressed{0xfff3f6f8};
    inline const juce::Colour kButtonPressedText{0xff12171c};
    inline const juce::Colour kText{0xfff3f6f8};
    /** second line of labels, legend, help */
    inline const juce::Colour kTextSecondary{0xffd3dbe2};
    /** names of the panel's rows, and the sentence of a band that is off */
    inline const juce::Colour kTextRow{0xffb4c0ca};
    inline const juce::Colour kTextFreq{0xff93a1ad};
    /** behind the text of the labels, so that it can be read on any colour */
    inline const juce::Colour kLabelOutline{0xd912171c};
    inline const juce::Colour kSliderTrack{0xff36424d};
    /** the filled part of every slider but Gain, which has the colour of its band */
    inline const juce::Colour kSliderFill{0xffb4c0ca};
    inline const juce::Colour kSliderThumb{0xffffffff};
    inline const juce::Colour kFocus{0xffffffff};

    inline const juce::Colour kSoundStopped{0xff2f3a44};
    /** up to the after line while playing */
    inline const juce::Colour kSoundPlaying{0xff1f272e};
    /** the level right now while playing */
    inline const juce::Colour kSoundNow{0xff3d4a56};
    inline const juce::Colour kBeforeLine{0xffa9b6c1};
    inline const juce::Colour kAfterLine{0xffffffff};
    /** the little pictures in the legend that belong to no band */
    inline const juce::Colour kLegendStripe{0xffc3ccd4};
    inline const juce::Colour kLegendStripeGap{0x29c3ccd4};
    inline const juce::Colour kLegendAdded{0xff98a4af};
    /** the glow around the spot one listens to, before its alpha */
    inline const juce::Colour kListen{0xfff3f6f8};

    inline constexpr size_t kBandColours = 8;

    inline const std::array<juce::Colour, kBandColours> kBands{
        juce::Colour(0xfff2c14e), juce::Colour(0xffff8a5c), juce::Colour(0xff5fb6ff), juce::Colour(0xffc792ff),
        juce::Colour(0xff5fd6a2), juce::Colour(0xffff86b8), juce::Colour(0xff4fd3dc), juce::Colour(0xffb5d95a)
    };

    /** the colour of a band; they repeat after eight bands */
    inline juce::Colour getBandColour(const size_t band) {
        return kBands[band % kBandColours];
    }

    // the coloured change

    inline constexpr float kTakenAwayAlpha = .20f;
    inline constexpr float kStripeAlpha = .68f;
    inline constexpr float kAddedAlpha = .60f;
    /** how much stronger the band under the pointer is drawn */
    inline constexpr float kHighlight = .45f;
    /** the distance along x from one stripe to the next; they rise to the right at 45 degrees */
    inline constexpr float kStripeStep = 8.f;
    inline constexpr float kStripeWidth = 1.7f;

    // lines, handles, arrows

    inline constexpr float kBeforeWidth = 1.75f;
    inline constexpr std::array<float, 2> kBeforeDashes{6.f, 5.f};
    inline constexpr float kAfterWidth = 3.f;

    inline constexpr float kDotRadius = 8.f;
    inline constexpr float kDotSelectedRadius = 12.f;
    /** centred on the edge of the dot, in the background colour */
    inline constexpr float kDotOutlineWidth = 4.f;
    /** the white ring of the selected dot */
    inline constexpr float kDotRingWidth = 3.f;
    inline constexpr float kDotWaitingAlpha = .6f;
    inline constexpr float kDotOffAlpha = .5f;
    inline constexpr float kDotOriginalAlpha = .35f;

    /** no arrow for a smaller change */
    inline constexpr float kArrowMinDb = 1.5f;
    inline constexpr float kArrowMinLength = 8.f;
    inline constexpr float kArrowWidth = 2.f;
    inline constexpr float kArrowHeadLength = 8.f;
    inline constexpr float kArrowHeadHalfWidth = 6.f;
    /** the free space between the tip and the centre of the dot, or the after line while a dynamic band works */
    inline constexpr float kArrowGap = 15.f;
    inline constexpr float kArrowGapDynamic = 4.f;

    inline constexpr float kListenAlpha = .45f;
    inline constexpr float kListenHalfWidth = 70.f;

    // text

    inline constexpr float kFontSize = 14.f;
    inline constexpr float kFontFreq = 12.f;
    inline constexpr float kFontTag = 13.f;
    inline constexpr float kFontHelp = 15.f;
    inline constexpr float kFontLabel = 15.f;
    inline constexpr float kFontLabelSecond = 13.f;
    inline constexpr float kLabelOutlineWidth = 5.f;
    /** from the dot to the middle of its label */
    inline constexpr float kLabelDistance = 34.f;
    /** the middles of the two lines are this far above and below the middle of the label */
    inline constexpr float kLabelLineOffset = 9.f;
    inline constexpr float kLabelMinWidth = 70.f;
    /** labels at the same place move apart by the step, and have this much room between them */
    inline constexpr float kLabelSpace = 22.f;
    inline constexpr float kLabelStep = 40.f;
    /** the text of labels stays this far away from the left and the right edge */
    inline constexpr float kLabelMarginLeft = 12.f;
    inline constexpr float kLabelMarginRight = 40.f;
    /** between a label and an open panel */
    inline constexpr float kLabelPanelGap = 8.f;
    /** the middle of the frequency numbers */
    inline constexpr float kFreqTextY = 781.f;

    // legend, help and tag

    inline constexpr float kLegendX = 20.f;
    /** the middle of the little pictures and of the text of the legend */
    inline constexpr float kLegendY = 79.f;
    inline constexpr float kLegendTextY = 78.f;
    inline constexpr float kLegendSwatchWidth = 18.f;
    inline constexpr float kLegendSwatchHeight = 12.f;
    inline constexpr float kLegendTextGap = 7.f;
    inline constexpr float kLegendGap = 18.f;
    /** the middle of the help line */
    inline constexpr float kHelpY = 82.f;
    /** the same if there is no room beside the legend, for what has to be said */
    inline constexpr float kHintY = 104.f;
    inline constexpr float kTagHeight = 24.f;
    inline constexpr float kTagPadding = 10.f;
    inline constexpr float kTagCorner = 8.f;
    /** the left and the top of the tag as seen from the pointer */
    inline constexpr float kTagOffsetX = 16.f;
    inline constexpr float kTagOffsetY = -36.f;
    /** the top of the tag if it goes below the pointer, so that it does not cover the legend or the help */
    inline constexpr float kTagOffsetBelow = 24.f;
    /** text never gets smaller than at this many pixels per design pixel */
    inline constexpr float kTextMinUnit = .62f;

    // buttons, bar and panel

    inline constexpr float kBarHeight = 56.f;
    inline constexpr float kButtonHeight = 32.f;
    inline constexpr float kButtonCorner = 8.f;
    inline constexpr float kPanelWidth = 316.f;
    inline constexpr float kPanelHeight = 226.f;
    inline constexpr float kPanelHeightDynamic = 326.f;
    inline constexpr float kPanelCorner = 14.f;
    inline constexpr float kPanelPadding = 12.f;
    /** from the pointer to the near side of the panel */
    inline constexpr float kPanelDistance = 24.f;
    /** the near end of the panel reaches this far past the pointer */
    inline constexpr float kPanelOverlap = 28.f;
    /** the panel closes when the pointer is further away */
    inline constexpr float kPanelLeaveDistance = 150.f;

    // reach of the pointer

    inline constexpr float kDotReach = 22.f;
    /** how far a coloured area can be missed above and below */
    inline constexpr float kAreaReach = 4.f;
    /** a coloured area that is less tall cannot be clicked */
    inline constexpr float kAreaMinHeight = 8.f;
    /** the pointer has to move this far before a band moves */
    inline constexpr float kDragStart = 4.f;
    /** the pointer has to move this far up or down before empty sound becomes a band */
    inline constexpr float kPullStart = 8.f;
    /** the same after listening has begun, so that sweeping does not make a band */
    inline constexpr float kPullStartListening = 16.f;

    // times

    inline constexpr int kHoldBandMs = 380;
    inline constexpr int kHoldSoundMs = 280;
    inline constexpr int kPanelFadeMs = 140;
    /** a change eases in with 1 - exp(-kEaseRate * seconds) */
    inline constexpr float kEaseRate = 22.f;
}
