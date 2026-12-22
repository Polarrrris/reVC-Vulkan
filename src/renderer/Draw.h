#pragma once

enum eAspectRatio 
{
	// Make sure these work the same as FrontEndMenuManager.m_PrefsUseWideScreen
	// without widescreen support
	AR_AUTO,
	AR_4_3,
	AR_5_4,
	AR_16_10,
	AR_16_9,
	AR_21_9,

	AR_MAX,
};

class CDraw
{
private:
	static float ms_fNearClipZ;
	static float ms_fFarClipZ;
	static float ms_fFOV;
	// we use this variable to scale a lot of 2D elements
	// so better cache it
	static float ms_fAspectRatio;
#ifdef ASPECT_RATIO_SCALE
	// similar thing for 3D rendering
	static float ms_fScaledFOV;
#endif
public:
	static float ms_fLODDistance;	// set but unused?

	static uint8 FadeValue;
	static uint8 FadeRed;
	static uint8 FadeGreen;
	static uint8 FadeBlue;
	
#ifdef PROPER_SCALING	
	static bool ms_bProperScaling;
#endif
#ifdef FIX_RADAR
	static bool ms_bFixRadar;	
	static bool FixRadar(void) { return ms_bFixRadar && !PS2Hud(); }
#endif
	static bool PS2Mode(void);
#ifdef RW_VULKAN
	// the PS2 page of the menu
	enum { PS2RES_ORIGINAL, PS2RES_DOUBLE, PS2RES_SCREEN };
	static int8 ms_nPS2Graphics;
	static int8 ms_nPS2Resolution;
	static int8 ms_nPS2Flicker;
	static int8 ms_nPS2Shape;	// 0: fill the screen, 1: 4:3
	static int8 ms_nPS2Scaling;	// 0: smooth, 1: sharp
	static int8 ms_nPS2Dither;	// 16 bit colours
	enum { PS2TRAILS_OFF, PS2TRAILS_ORIGINAL, PS2TRAILS_STRONG };
	static int8 ms_nPS2Trails;	// with the PS2 colour filter
	static int8 ms_nPS2AlphaTest;
	static int8 ms_nPS2Hud;
	static int8 ms_nPS2SharpHud;	// not blurred with the picture
	static int8 ms_nPS2Sprites;
	static int8 ms_nPS2Reflections;	// works without the others
	static int8 ms_nFrameRateCap;	// when the frame limiter (30) is off. 0: none
	static bool PS2AlphaTest(void) { return ms_nPS2AlphaTest && PS2Mode(); }
	static bool PS2Hud(void) { return ms_nPS2Hud && PS2Mode(); }
	static bool PS2Sprites(void) { return ms_nPS2Sprites && PS2Mode(); }
	static bool PS2Letterbox(void) { return ms_nPS2Shape && PS2Mode(); }
	static void InitPS2Options(void);
	static void ApplyPS2Options(void);
#else
	static bool PS2AlphaTest(void) { return false; }
	static bool PS2Hud(void) { return false; }
	static bool PS2Sprites(void) { return false; }
	static bool PS2Letterbox(void) { return false; }
#endif
#ifdef FIX_SPRITES
	static bool ms_bFixSprites;	
#endif

	static void SetNearClipZ(float nearclip) { ms_fNearClipZ = nearclip; }
	static float GetNearClipZ(void) { return ms_fNearClipZ; }
	static void SetFarClipZ(float farclip) { ms_fFarClipZ = farclip; }
	static float GetFarClipZ(void) { return ms_fFarClipZ; }

	static void SetFOV(float fov);
	static float GetFOV(void) { return ms_fFOV; }
#ifdef ASPECT_RATIO_SCALE
	static float GetScaledFOV(void) { return ms_fScaledFOV; }
#else
	static float GetScaledFOV(void) { return ms_fFOV; }
#endif

	static float CalculateAspectRatio(void);
#ifdef ASPECT_RATIO_SCALE
	static float ConvertFOV(float fov);
#endif
	static float GetAspectRatio(void) { return ms_fAspectRatio; }
	static void SetAspectRatio(float ratio) { ms_fAspectRatio = ratio; }
#ifdef PROPER_SCALING	
	static float ScaleY(float y);
#endif 
};
