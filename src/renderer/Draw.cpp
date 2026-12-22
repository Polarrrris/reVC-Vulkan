#include "common.h"

#include "Draw.h"
#include "Frontend.h"
#include "Camera.h"
#include "CutsceneMgr.h"

float CDraw::ms_fAspectRatio = DEFAULT_ASPECT_RATIO;
#ifdef ASPECT_RATIO_SCALE
float CDraw::ms_fScaledFOV = 45.0f;
#endif

float CDraw::ms_fNearClipZ;
float CDraw::ms_fFarClipZ;
float CDraw::ms_fFOV = 45.0f;
float CDraw::ms_fLODDistance;

uint8 CDraw::FadeValue;
uint8 CDraw::FadeRed;
uint8 CDraw::FadeGreen;
uint8 CDraw::FadeBlue;

#ifdef PROPER_SCALING	
bool CDraw::ms_bProperScaling = true;
#endif
#ifdef  FIX_RADAR
bool CDraw::ms_bFixRadar = true;	
#endif

// librw's PS2 mode is on: use the HUD layout and sprite sizes of the PS2 version
bool
CDraw::PS2Mode(void)
{
#ifdef RW_VULKAN
	int32 w, h;
	return rw::gl3::ps2FrameSize(&w, &h);
#else
	return false;
#endif
}

#ifdef RW_VULKAN
int8 CDraw::ms_nPS2Graphics = 0;
int8 CDraw::ms_nPS2Resolution = CDraw::PS2RES_ORIGINAL;
int8 CDraw::ms_nPS2Flicker = 1;
int8 CDraw::ms_nPS2Shape = 0;
int8 CDraw::ms_nPS2Scaling = 0;
int8 CDraw::ms_nPS2Dither = 0;
int8 CDraw::ms_nPS2Trails = CDraw::PS2TRAILS_ORIGINAL;
int8 CDraw::ms_nPS2AlphaTest = 1;
int8 CDraw::ms_nPS2Hud = 1;
int8 CDraw::ms_nPS2SharpHud = 1;
int8 CDraw::ms_nPS2Sprites = 1;
int8 CDraw::ms_nPS2Reflections = 1;
int8 CDraw::ms_nFrameRateCap = 0;

void
CDraw::ApplyPS2Options(void)
{
	static const int32 sizes[3][2] = { { 640, 448 }, { 1280, 896 }, { 0, 0 } };
	int i = Clamp(ms_nPS2Resolution, 0, 2);
	rw::gl3::PS2Options opt;
	opt.enabled = ms_nPS2Graphics != 0;
	opt.width = sizes[i][0];
	opt.height = sizes[i][1];
	opt.flicker = ms_nPS2Flicker != 0;
	opt.dither16 = ms_nPS2Dither != 0;
	opt.nearest = ms_nPS2Scaling != 0;
	opt.aspect = ms_nPS2Shape ? 4.0f/3.0f : 0.0f;
	rw::gl3::setPS2Options(&opt);

	rw::MatFX::envMapApplyLight = ms_nPS2Reflections != 0;
	rw::MatFX::envMapUseMatColor = ms_nPS2Reflections != 0;
	rw::MatFX::envMapFlipU = ms_nPS2Reflections != 0;
}

// When the engine has started
void
CDraw::InitPS2Options(void)
{
	static bool done;
	if(!done && getenv("RW_VK_PS2")){	// goes before reVC.ini
		rw::gl3::PS2Options opt;
		rw::gl3::getPS2Options(&opt);
		ms_nPS2Graphics = opt.enabled != 0;
		ms_nPS2Resolution = opt.width == 0 ? PS2RES_SCREEN : opt.width > 640 ? PS2RES_DOUBLE : PS2RES_ORIGINAL;
		ms_nPS2Flicker = opt.flicker != 0;
		ms_nPS2Dither = opt.dither16 != 0;
		ms_nPS2Scaling = opt.nearest != 0;
	}
	done = true;
	ApplyPS2Options();
}
#endif
#ifdef FIX_SPRITES
bool CDraw::ms_bFixSprites = true;	
#endif

#ifdef ASPECT_RATIO_SCALE
float
FindAspectRatio(void)
{
#ifdef RW_VULKAN
	if(CDraw::PS2Letterbox())
		return 4.0f / 3.0f;
#endif
	switch (FrontEndMenuManager.m_PrefsUseWideScreen) {
	case AR_AUTO:
		return SCREEN_WIDTH / SCREEN_HEIGHT;
	default:
	case AR_4_3:
		return 4.0f / 3.0f;
	case AR_5_4:
		return 5.0f / 4.0f;
	case AR_16_10:
		return 16.0f / 10.0f;
	case AR_16_9:
		return 16.0f / 9.0f;
	case AR_21_9:
		return 21.0f / 9.0f;
	};
}
#endif

float
CDraw::CalculateAspectRatio(void)
{
#ifdef ASPECT_RATIO_SCALE
	if (TheCamera.m_WideScreenOn)
		CDraw::ms_fAspectRatio = (5.f / 3.f) * FindAspectRatio() / (16.f / 9.f); // It's used on theatrical showings according to Wiki
	else
		CDraw::ms_fAspectRatio = FindAspectRatio();
#else
	if(FrontEndMenuManager.m_PrefsUseWideScreen) {
		if (TheCamera.m_WideScreenOn)
			CDraw::ms_fAspectRatio = 5.f / 3.f; // It's used on theatrical showings according to Wiki
		else
			CDraw::ms_fAspectRatio = 16.f / 9.f;
	} else if (TheCamera.m_WideScreenOn) {
		CDraw::ms_fAspectRatio = 5.f/4.f;
	} else {
		CDraw::ms_fAspectRatio = 4.f/3.f;
	}
#endif
	return CDraw::ms_fAspectRatio;
}

#ifdef ASPECT_RATIO_SCALE
// convert a 4:3 hFOV to vFOV,
// then convert that vFOV to hFOV for our aspect ratio,
// i.e. HOR+
float
CDraw::ConvertFOV(float hfov)
{
	// => tan(hFOV/2) = tan(vFOV/2)*aspectRatio
	// => tan(vFOV/2) = tan(hFOV/2)/aspectRatio
	float ar1 = DEFAULT_ASPECT_RATIO;
	float ar2 = GetAspectRatio();
	hfov = DEGTORAD(hfov);
	float vfov = Atan(tan(hfov/2) / ar1) *2;
	hfov = Atan(tan(vfov/2) * ar2) *2;
	return RADTODEG(hfov);
}
#endif

void
CDraw::SetFOV(float fov)
{
#ifdef ASPECT_RATIO_SCALE
	if (!CCutsceneMgr::IsRunning())
		ms_fScaledFOV = ConvertFOV(fov);
	else
		ms_fScaledFOV = fov;
#endif
	ms_fFOV = fov;
}

#ifdef PROPER_SCALING	
float CDraw::ScaleY(float y)
{
	return ms_bProperScaling ? y : y * ((float)DEFAULT_SCREEN_HEIGHT/SCREEN_HEIGHT_NTSC);
}
#endif 