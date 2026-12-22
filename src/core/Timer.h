#pragma once

class CTimer
{

	static uint32 m_snTimeInMilliseconds;
	static uint32 m_snTimeInMillisecondsPauseMode;
	static uint32 m_snTimeInMillisecondsNonClipped;
	static uint32 m_snPreviousTimeInMilliseconds;
	static uint32 m_FrameCounter;
	static float ms_fTimeScale;
	static float ms_fTimeStep;
	static float ms_fTimeStepNonClipped;
#ifdef FIX_BUGS
	static uint32 m_LogicalFrameCounter;
	static uint32 m_LogicalFramesPassed;
#ifdef REVC_FIXED30
	static void UpdateInternal(bool fixed);
#endif
#endif
public:
	static bool  m_UserPause;
	static bool  m_CodePause;

	static const float &GetTimeStep(void) { return ms_fTimeStep; }
	static void SetTimeStep(float ts) { ms_fTimeStep = ts; }
	static float GetTimeStepInSeconds() { return ms_fTimeStep / 50.0f; }
	static uint32 GetTimeStepInMilliseconds() {
#ifdef REVC_FIXED30
		if(IsFixedRender()) return Presentation().deltaMs;
#endif
		return ms_fTimeStep / 50.0f * 1000.0f;
	}
	static const float &GetTimeStepNonClipped(void) { return ms_fTimeStepNonClipped; }
	static float GetTimeStepNonClippedInSeconds(void) { return ms_fTimeStepNonClipped / 50.0f; }
	static float GetTimeStepNonClippedInMilliseconds(void) { return ms_fTimeStepNonClipped / 50.0f * 1000.0f; }
	static void SetTimeStepNonClipped(float ts) { ms_fTimeStepNonClipped = ts; }
	static const uint32 &GetFrameCounter(void) { return m_FrameCounter; }
	static void SetFrameCounter(uint32 fc) { m_FrameCounter = fc; }
	static const uint32 &GetTimeInMilliseconds(void) { return m_snTimeInMilliseconds; }
	static void SetTimeInMilliseconds(uint32 t) { m_snTimeInMilliseconds = t; }
	static uint32 GetTimeInMillisecondsNonClipped(void) { return m_snTimeInMillisecondsNonClipped; }
	static void SetTimeInMillisecondsNonClipped(uint32 t) { m_snTimeInMillisecondsNonClipped = t; }
	static uint32 GetTimeInMillisecondsPauseMode(void) { return m_snTimeInMillisecondsPauseMode; }
	static void SetTimeInMillisecondsPauseMode(uint32 t) { m_snTimeInMillisecondsPauseMode = t; }
	static uint32 GetPreviousTimeInMilliseconds(void) { return m_snPreviousTimeInMilliseconds; }
	static void SetPreviousTimeInMilliseconds(uint32 t) { m_snPreviousTimeInMilliseconds = t; }
	static const float &GetTimeScale(void) { return ms_fTimeScale; }
	static void SetTimeScale(float ts) { ms_fTimeScale = ts; }
	static uint32 GetCyclesPerFrame();

	static bool GetIsPaused() { return m_UserPause || m_CodePause; }
	static bool GetIsUserPaused() { return m_UserPause; }
	static bool GetIsCodePaused() { return m_CodePause; }
	static void SetCodePause(bool pause) { m_CodePause = pause; }
	
	static void Initialise(void);
	static void Shutdown(void);
	static void Update(void);
#ifdef REVC_FIXED30
	static void UpdateFixed(void);
	struct RenderTime { int ticks; float alpha; uint32 deltaMs; };
	static RenderTime &Presentation(void) { static RenderTime state = {-1, 1.0f, 0}; return state; }
	static bool IsFixedRender(void) { return Presentation().ticks >= 0; }
#endif
	// Stable per emitter and tick, independent of draw order and refresh rate.
	static uint32 VisualRandom(uint32 seed) {
#ifdef REVC_FIXED30
		if(IsFixedRender()){
			uint32 x = seed + 0x9e3779b9u * (m_FrameCounter + 1u);
			x = (x ^ (x >> 16)) * 0x7feb352du;
			x = (x ^ (x >> 15)) * 0x846ca68bu;
			return (x ^ (x >> 16)) & MYRAND_MAX;
		}
#endif
		return myrand() & MYRAND_MAX;
	}
	static float GetEmissionStep(void) {
#ifdef REVC_FIXED30
		if(IsFixedRender()) return GetDefaultTimeStep() * GetTimeScale();
#endif
		return GetTimeStep();
	}
	// Discrete draw-time effects advance once per simulation step, not per draw.
	static unsigned GetRenderTicks(void) {
#ifdef REVC_FIXED30
		if(IsFixedRender()) return unsigned(Presentation().ticks);
#endif
		return 1;
	}
	static uint32 GetRenderTimeInMilliseconds(void) {
#ifdef REVC_FIXED30
		if(IsFixedRender()){
			uint32 span = m_snTimeInMilliseconds - m_snPreviousTimeInMilliseconds;
			return m_snPreviousTimeInMilliseconds + uint32(span * Presentation().alpha);
		}
#endif
		return m_snTimeInMilliseconds;
	}
	static void Suspend(void);
	static void Resume(void);
	static uint32 GetCyclesPerMillisecond(void);
	static uint32 GetCurrentTimeInCycles(void);
	static bool GetIsSlowMotionActive(void);
	static void Stop(void);
	static void StartUserPause(void);
	static void EndUserPause(void);

	friend bool GenericLoad(void);
	friend bool GenericSave(int file);
	friend class CMemoryCard;

#ifdef FIX_BUGS
	static float GetDefaultTimeStep(void) { return 50.0f / 30.0f; }
	static float GetTimeStepFix(void) { return GetTimeStep() / GetDefaultTimeStep(); }
	static uint32 GetLogicalFrameCounter(void) { return m_LogicalFrameCounter; }
	static uint32 GetLogicalFramesPassed(void) { return m_LogicalFramesPassed; }
#endif
};
