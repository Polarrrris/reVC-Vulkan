#pragma once

#include "Timer.h"
#include "PointLights.h"
#include "Draw.h"

#ifndef FIX_BUGS
#error REVC_FIXED30 requires FIX_BUGS
#endif

// Match the full state in re3.cpp, including platforms with 32-bit long.
#ifdef USE_PS2_RAND
extern unsigned long long myrand_seed;
#else
extern unsigned long myrand_seed;
#endif

// The caller supplies monotonic time and the active RenderWare camera frame.
class FixedGameplay
{
	typedef rw::FixedStepClock<30, 4> Clock;
	rw::int64 lastNs = 0;
	Clock clock;
	RwMatrix previous = {}, current = {};
	RwFrame *camera = nil;
	uint32 frame = 0;
	int16 tickLights = 0;
	float alpha = 0.0f;
	float renderStep = 0.0f;
	bool continuous = false, stale = false;
	float residualMs = 0.0f;
	float previousFov = 0, currentFov = 0;
	unsigned ticks = 0;
public:
	bool active(void) const { return camera != nil; }
	bool stalled(void) const { return stale; }
	float renderAlpha(void) const { return alpha; }

	void reset(void)
	{
		clock.reset();
		stale = false;
		residualMs = 0.0f;
		camera = nil;
	}

	unsigned begin(rw::int64 now, RwFrame *active)
	{
		rw::int64 elapsed = now - lastNs;
		lastNs = now;
		if(!camera || camera != active || frame != CTimer::GetFrameCounter()){
			reset();
			continuous = false;
			alpha = 0.0f;
			renderStep = CTimer::GetDefaultTimeStep();
			return ticks = 1;
		}
		Clock::Frame plan = clock.advance(elapsed);
		continuous = !plan.discontinuity;
		if(plan.discontinuity && !plan.ticks) stale = true;
		alpha = float(plan.alpha);
		renderStep = continuous ? float(elapsed * (50.0 / 1.0e9)) : CTimer::GetDefaultTimeStep();
		if(!continuous){
			previous = current;
			previousFov = currentFov;
		}
		return ticks = plan.ticks;
	}

	bool capture(RwFrame *next, bool cameraCut)
	{
		previous = current;
		current = *RwFrameGetMatrix(next);
		float moved = rw::length(rw::sub(current.pos, previous.pos));
		// The game also flags seamless mode changes, such as entering a car.
		// Only a visible jump is a cut: anything else would freeze the scene for a tick.
		bool cut = stale || !continuous || camera != next || moved > 20.0f ||
		           (cameraCut && (moved > 1.0f || rw::dot(current.at, previous.at) < 0.97f));
		stale = false;
		if(cut) previous = current;
		previousFov = currentFov;
		currentFov = CDraw::GetFOV();
		if(cut) previousFov = currentFov;
		camera = next;
		frame = CTimer::GetFrameCounter();
		tickLights = CPointLights::NumLights;
		return cut;
	}

	// The game matrix and tick counters remain authoritative. Present a temporary
	// RW pose and a display-sized delta to effects, even on zero-tick frames.
	class RenderScope
	{
		RwFrame *target;
		RwMatrix saved = {};
		float step, unclipped, fov;
		decltype(myrand_seed) gameplaySeed;
	public:
		RenderScope(const RenderScope &) = delete;
		RenderScope &operator=(const RenderScope &) = delete;
		explicit RenderScope(FixedGameplay &game) : target(game.camera)
		{
			if(!target) return;
			// Legacy draw calls still use myrand(). Never feed their draws into the next tick.
			gameplaySeed = myrand_seed;
			fov = CDraw::GetFOV();
			CDraw::SetFOV(rw::interpolateScalar(game.previousFov, game.currentFov, game.alpha));
			step = CTimer::GetTimeStep();
			unclipped = CTimer::GetTimeStepNonClipped();
			float dt = game.renderStep * CTimer::GetTimeScale();
			CTimer::SetTimeStep(Min(dt, 3.0f));
			CTimer::SetTimeStepNonClipped(dt);
			// Carry fractional milliseconds for integer HUD timers at high refresh rates.
			game.residualMs += CTimer::GetTimeStep() * 20.0f;
			uint32 whole = uint32(game.residualMs);
			game.residualMs -= whole;
			CTimer::Presentation() = {int(game.ticks), game.stale ? 1.0f : game.alpha, whole};
			CPointLights::NumLights = game.tickLights;
			saved = *RwFrameGetMatrix(target);
			*RwFrameGetMatrix(target) = rw::interpolateRigid(game.previous, game.current, game.alpha);
			RwFrameUpdateObjects(target);
		}
		~RenderScope()
		{
			if(!target) return;
			*RwFrameGetMatrix(target) = saved;
			RwFrameUpdateObjects(target);
			myrand_seed = gameplaySeed;
			CTimer::Presentation() = {-1, 1.0f, 0};
			CDraw::SetFOV(fov);
			CTimer::SetTimeStep(step);
			CTimer::SetTimeStepNonClipped(unclipped);
		}
	};
};
