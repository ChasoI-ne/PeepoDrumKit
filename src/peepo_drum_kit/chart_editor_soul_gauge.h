#pragma once
#include "chart_editor_context.h"
#include "chart_editor_theme.h"

namespace PeepoDrumKit
{
	// NOTE: Soul gauge (Taiko no Tatsujin style).
	// Mirrors the original game's formula: an all-good note is worth
	// floor(10000 / (totalJudgeableNotes * fullRate% / 100)) points out of 10000.
	// This editor has no note judgement, so every passed judgeable note counts as good.
	// Judgeable notes are Don/Ka (incl. big/hand) and KaDon; drumrolls, balloons
	// (incl. fuse), bombs and adlibs do not affect the gauge.
	// Full rates (all-good) by course/level: Easy 60/63.3/73.3, Normal 65.6/70/75,
	// Hard 65/68/75, Oni/OniUra/Tower/Dan 70.7/70/75.
	// Norma (clear line) rates: Easy 60, Normal/Hard 70, Oni/OniUra/Tower/Dan 80.
	inline f32 GetSoulGaugeFullRate(DifficultyType type, i32 level)
	{
		switch (type)
		{
		case DifficultyType::Easy:   return level <= 1 ? 60.0f : (level <= 3 ? 63.3f : 73.3f);
		case DifficultyType::Normal: return level <= 2 ? 65.6f : (level <= 4 ? 70.0f : 75.0f);
		case DifficultyType::Hard:   return level <= 4 ? 65.0f : (level <= 8 ? 68.0f : 75.0f);
		default:                     return level <= 7 ? 70.7f : (level == 8 ? 70.0f : 75.0f);
		}
	}

	inline f32 GetSoulGaugeNormaRate(DifficultyType type)
	{
		switch (type)
		{
		case DifficultyType::Easy: return 60.0f;
		case DifficultyType::Normal:
		case DifficultyType::Hard: return 70.0f;
		default: return 80.0f;
		}
	}

	inline f32 GetSoulGaugePercent(ChartContext& context, const Time& cursorTime)
	{
		ChartCourse* course = context.ChartSelectedCourse;
		if (!course)
			return 0.0f;

		i32 totalCount = 0;
		i32 passedCount = 0;
		for (Note& note : course->GetNotes(context.ChartSelectedBranch))
		{
			if (!IsDonNote(note.Type) && !IsKaNote(note.Type) && !IsKaDonNote(note.Type))
				continue;

			++totalCount;
			if (context.BeatToTime(note.GetStart()) + note.TimeOffset <= cursorTime)
				++passedCount;
		}

		if (totalCount <= 0)
			return 0.0f;

		const f32 fullRate = GetSoulGaugeFullRate(course->Type, static_cast<i32>(course->Level));
		const i32 goodPoints = static_cast<i32>(std::floor(10000.0 / ((f64)totalCount * (f64)fullRate / 100.0)));
		if (goodPoints <= 0)
			return 0.0f;

		return Clamp((f32)(passedCount * goodPoints) / 100.0f, 0.0f, 100.0f);
	}

	inline u32 LerpSoulGaugeColor(u32 a, u32 b, f32 t)
	{
		// NOTE: ImU32 channel order is A<<24 | B<<16 | G<<8 | R
		const f32 alpha = (f32)((a >> 24) & 0xFF) + ((f32)((b >> 24) & 0xFF) - (f32)((a >> 24) & 0xFF)) * t;
		const f32 blue  = (f32)((a >> 16) & 0xFF) + ((f32)((b >> 16) & 0xFF) - (f32)((a >> 16) & 0xFF)) * t;
		const f32 green = (f32)((a >> 8) & 0xFF) + ((f32)((b >> 8) & 0xFF) - (f32)((a >> 8) & 0xFF)) * t;
		const f32 red   = (f32)(a & 0xFF) + ((f32)(b & 0xFF) - (f32)(a & 0xFF)) * t;
		return ((u32)(alpha + 0.5f) << 24) | ((u32)(blue + 0.5f) << 16) | ((u32)(green + 0.5f) << 8) | (u32)(red + 0.5f);
	}

	// NOTE: Draws the gauge bar between barTL/barBR with the soul orb at soulCenter.
	// All sizes are derived from the bar height / orb radius so callers can
	// place it at any scale (timeline HUD or game preview screen).
	inline void DrawSoulGauge(ImDrawList* drawList, f32 percent, f32 normaRate, const vec2& barTL, const vec2& barBR, const vec2& soulCenter, f32 soulRadius)
	{
		const b8 isFull = percent >= 100.0f;
		const b8 isNormaReached = percent >= normaRate;
		const b8 isFlashing = isNormaReached && !isFull && (std::fmod(ImGui::GetTime(), 0.533) < 0.2665);

		const f32 barHeight = barBR.y - barTL.y;
		const f32 barWidth = barBR.x - barTL.x;
		const f32 borderThickness = barHeight * 0.08f > 1.0f ? barHeight * 0.08f : 1.0f;

		// NOTE: Track
		drawList->AddRectFilled(barTL, barBR, TimelineSoulGaugeTrackColor, barHeight * 0.5f);
		drawList->AddRect(barTL, barBR, TimelineSoulGaugeBorderColor, barHeight * 0.5f, 0, borderThickness);

		// NOTE: Segmented fill (50 segments, like the original game)
		static constexpr i32 segmentCount = 50;
		const i32 filledSegmentCount = Clamp(static_cast<i32>(std::floor(percent * 0.01f * (f32)segmentCount)), 0, segmentCount);
		const f32 segmentWidth = barWidth / (f32)segmentCount;
		const f32 grooveMax = barHeight * 0.08f;
		const f32 groove = segmentWidth * 0.08f < grooveMax ? segmentWidth * 0.08f : grooveMax;
		const f32 fillInsetY = barHeight * 0.083f;
		for (i32 i = 0; i < filledSegmentCount; ++i)
		{
			const f32 segTLx = barTL.x + segmentWidth * (f32)i + groove;
			const f32 segBRx = barTL.x + segmentWidth * (f32)(i + 1) - groove;

			u32 color;
			const f32 segCenterRate = ((f32)i + 0.5f) / (f32)segmentCount * 100.0f;
			if (isFull)
			{
				ImVec4 hsvColor;
				ImGui::ColorConvertHSVtoRGB(std::fmod((f32)i * 0.02f + (f32)ImGui::GetTime() * 0.25f, 1.0f), 0.85f, 1.0f, hsvColor.x, hsvColor.y, hsvColor.z);
				color = ImGui::ColorConvertFloat4ToU32(ImVec4(hsvColor.x, hsvColor.y, hsvColor.z, 1.0f));
			}
			else if (segCenterRate > normaRate)
			{
				color = TimelineSoulGaugeNormaColor;
			}
			else
			{
				color = LerpSoulGaugeColor(TimelineSoulGaugeFillColorA, TimelineSoulGaugeFillColorB, (f32)i / (f32)(segmentCount - 1));
			}

			if (isFlashing)
				color = LerpSoulGaugeColor(color, 0xFFFFFFFF, 0.35f);

			drawList->AddRectFilled(vec2(segTLx, barTL.y + fillInsetY), vec2(segBRx, barBR.y - fillInsetY), color, barHeight * 0.04f);
		}

		// NOTE: Norma (clear line) marker
		{
			const f32 normaX = barTL.x + barWidth * normaRate * 0.01f;
			const f32 markerHalfWidth = barHeight * 0.17f;
			drawList->AddLine(vec2(normaX, barTL.y - barHeight * 0.04f), vec2(normaX, barBR.y + barHeight * 0.04f), 0xFFFFFFFF, borderThickness);
			drawList->AddTriangleFilled(
				vec2(normaX - markerHalfWidth, barTL.y - barHeight * 0.25f),
				vec2(normaX + markerHalfWidth, barTL.y - barHeight * 0.25f),
				vec2(normaX, barTL.y - barHeight * 0.04f), 0xFFFFFFFF);
		}

		// NOTE: Soul orb (lights up past the norma, ignites with flames when full)
		if (isFull)
		{
			for (i32 i = -1; i <= 1; ++i)
			{
				const f32 flicker = soulRadius * 0.32f + soulRadius * 0.16f * (f32)std::sin(ImGui::GetTime() * 13.0 + (f64)i * 2.1);
				const f32 baseX = soulCenter.x + (f32)i * soulRadius * 0.45f;
				const f32 baseY = soulCenter.y - soulRadius * 0.82f;
				drawList->AddTriangleFilled(
					vec2(baseX - soulRadius * 0.34f, baseY),
					vec2(baseX + soulRadius * 0.34f, baseY),
					vec2(soulCenter.x + (f32)i * soulRadius * 0.1f, baseY - flicker), TimelineSoulGaugeFlameColor);
			}
		}

		drawList->AddCircleFilled(soulCenter, soulRadius, isNormaReached ? TimelineSoulGaugeSoulLitColor : TimelineSoulGaugeSoulColor);
		drawList->AddCircle(soulCenter, soulRadius, TimelineSoulGaugeBorderColor, 0, borderThickness);

		if (soulRadius >= GuiScale(12.0f))
		{
			Gui::PushFont(FontMain, GuiScaleI32_AtTarget(FontBaseSizes::Medium));
			{
				const cstr soulText = "\xE9\xAD\x82"; // NOTE: Soul kanji
				const ImVec2 textSize = ImGui::CalcTextSize(soulText);
				drawList->AddText(vec2(soulCenter.x - textSize.x * 0.5f, soulCenter.y - textSize.y * 0.5f), isNormaReached ? 0xFF003A7A : 0xFFC7BDB8, soulText);
			}
			Gui::PopFont();
		}
	}
}
