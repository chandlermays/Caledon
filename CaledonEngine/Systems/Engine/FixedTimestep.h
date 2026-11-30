/*------------------------------
| File: FixedTimestep.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <algorithm>
#include <cmath>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| FixedTimestep
	| ------------------------------------
	| Role:
	|	Controls fixed-rate simulation timing by accumulating elapsed frame time and determining when
	|	fixed simulation steps should be executed.
	|
	| Responsibility:
	|	Accumulates elapsed time between frames, calculates the number of fixed steps available, and
	|	limits the number of steps per frame to prevent excessive catch-up processing. Discards excess
	|	time beyond the step limit while preserving the fractional remainder, providing an interpolation
	|	factor for rendering and the ability to reset accumulated time.
	---------------------------------------------------------------------------------------------------*/
	class FixedTimestep
	{
	private:
		double m_step;														// Seconds per fixed step (0 = disabled)
		int m_maxSteps;														// Cap on steps returned per frame (>= 1)
		double m_accumulator;												// Unspent time carried between frames

	public:
		/*---------------------
		| --- Constructor --- |
		---------------------*/
		FixedTimestep(double stepSeconds, int maxStepsPerFrame) noexcept
			: m_step{ stepSeconds > 0.0 ? stepSeconds : 0.0 }
			, m_maxSteps{ std::max(maxStepsPerFrame, 1) }
			, m_accumulator{ 0.0 }
		{ }

		/*---------------------------------------------------------
		| --- IsEnabled: Returns whether fixed stepping is on --- |
		---------------------------------------------------------*/
		bool IsEnabled() const noexcept
		{
			return m_step > 0.0;
		}

		/*--------------------------------------------------
		| --- Step: Returns the seconds per fixed step --- |
		--------------------------------------------------*/
		double Step() const noexcept
		{
			return m_step; 
		}
		
		/*----------------------------------------------------------------------
		| --- Advance: Returns the number of fixed steps to run this frame --- |
		----------------------------------------------------------------------*/
		int Advance(double frameSeconds) noexcept
		{
			if (m_step <= 0.0 || frameSeconds <= 0.0)
				return 0;

			m_accumulator += frameSeconds;

			int steps = static_cast<int>(m_accumulator / m_step);
			if (steps > m_maxSteps)
			{
				steps = m_maxSteps;

				// Drop the backlog, keep the partial step
				m_accumulator = std::fmod(m_accumulator, m_step);
			}
			else
			{
				m_accumulator -= steps * m_step;
			}

			return steps;
		}

		/*----------------------------------------------------------------
		| --- Alpha: Returns the leftover fraction of a step (0...1) --- |
		----------------------------------------------------------------*/
		double Alpha() const noexcept
		{
			return (m_step > 0.0) ? m_accumulator / m_step : 0.0;
		}

		/*-----------------------------------------------
		| --- Reset: Discards any carried-over time --- |
		-----------------------------------------------*/
		void Reset() noexcept
		{
			m_accumulator = 0.0;
		}
	};
}