#include "common.h"
#include "rphanim.h"
#include "PedIK.h"
#include "Record.h"
#include "SpecialFX.h"
#include "Coronas.h"
#include "Fixed30.h"
#include "FixedPedPose.h"
#include "FixedWheels.h"
#include "templates.h"
#include <cstdio>
#include <initializer_list>
#include <cstdlib>

void re3_assert(const char *expr, const char *file, unsigned line, const char *)
{
	std::fprintf(stderr, "%s:%u: assertion failed: %s\n", file, line, expr);
	std::abort();
}

// Supply platform time, recording state and frame notifications without a device.
static double wallMs;
decltype(myrand_seed) myrand_seed = 1;
int myrand(void) { return int(++myrand_seed & MYRAND_MAX); }
double RsTimer(void) { return wallMs; }
uint16 CRecordDataForGame::RecordingState;
uint8 CRecordDataForChase::Status;
bool CSpecialFX::bSnapShotActive;
int16 CPointLights::NumLights;
float CDraw::ms_fFOV;
void CDraw::SetFOV(float fov) { ms_fFOV = fov; }
RwMatrix *RwFrameGetMatrix(RwFrame *frame) { return &frame->matrix; }
RwFrame *RwFrameUpdateObjects(RwFrame *frame) { return frame; }
static unsigned skeletonRestores;
RwBool RpHAnimHierarchyUpdateMatrices(RpHAnimHierarchy *) { ++skeletonRestores; return TRUE; }

#define CHECK(expr) do { if(!(expr)){ std::fprintf(stderr, "Failed line %d: %s\n", __LINE__, #expr); return 1; } } while(0)

int main(void)
{
	CTimer::SetTimeScale(1.0f);
	CHECK(CTimer::VisualRandom(3) == 2 && myrand_seed == 2);
	CRegisteredCorona trail = {};
	trail.prevX[0] = 10;
	trail.prevY[0] = 20;
	trail.prevRed[0] = 15;
	trail.prevGreen[0] = 30;
	trail.prevBlue[0] = 45;
	trail.hasValue[0] = true;
	trail.BeginStreakDraw(1);
	CHECK(!trail.hasValue[0] && trail.hasValue[1] && trail.prevX[1] == 10);
	for(int i = 0; i < 8; ++i){
		trail.prevX[0] = 11 + i;
		trail.hasValue[0] = true;
		trail.BeginStreakDraw(0);
		CHECK(!trail.hasValue[0] && trail.prevX[1] == 10 && !trail.hasValue[2]);
	}
	trail.hasValue[0] = true;
	trail.BeginStreakDraw(2);
	CHECK(trail.prevX[1] == 18 && trail.prevX[2] == 18 && trail.prevX[3] == 10);
	CHECK(trail.hasValue[3] && trail.prevY[3] == 20 && trail.prevRed[3] == 15 &&
	      trail.prevGreen[3] == 30 && trail.prevBlue[3] == 45);
	trail.BeginStreakDraw(4);
	CHECK(!trail.hasValue[4] && trail.hasValue[5]);
	FixedMarkerState script = {}, hud = {};
	CHECK(!script.beginTick(false, true));
	CHECK(!script.beginTick(true, false));
	CHECK(script.draw(true, 2) && script.draw(false, 0) && script.draw(false, 0));
	CHECK(!script.draw(false, 1));
	CHECK(hud.beginTick(true, true) && hud.beginTick(true, false));
	CHECK(hud.draw(true, 2) && hud.draw(false, 0) && !hud.draw(false, 1));
	FixedEquipment from = {TWOPI - 0.1f, 0.1f, 1, 3};
	FixedEquipment to = {0.1f, TWOPI - 0.1f, 3, 5};
	auto mid = from.sample(to, 0.5f);
	CHECK(Abs(mid.rotation - TWOPI) < 0.00001f && Abs(mid.turret) < 0.00001f);
	CHECK(mid.spotX == 2 && mid.spotY == 4);
	struct Skeleton {
		rw::AnimInterpolator anim;
		rw::HAnimInterpFrame bone;
	} data = {};
	data.anim.numNodes = 1;
	data.anim.currentInterpKeyFrameSize = sizeof(data.bone);
	CHECK(data.anim.getFrames() == &data.bone);
	RwMatrix matrix = {};
	rw::HAnimHierarchy skin = {};
	skin.numNodes = 1;
	skin.interpolator = &data.anim;
	skin.matrices = &matrix;
	RwFrame root = {};
	FixedTarget player = {&root, &skin, 9, 1, -1};
	FixedRigidPose body;
	CPool<uint32> pool(1, "Slot reuse");
	uint32 *slot = pool.New();
	FixedTarget car = {&root, nil, pool.GetIndex(slot), 10, 0};
	root.matrix.setIdentity();
	body.capture(car, false);
	root.matrix.pos.x = 4.0f;
	body.capture(car, false);
	CHECK(body.apply(car, 0.25f) && root.matrix.pos.x == 1.0f);
	CHECK(body.restore(car) && root.matrix.pos.x == 4.0f);
	CHECK(!body.apply({&root, nil, car.handle, 11, 0}, 0.25f));
	CHECK(body.apply(car, 0.25f));
	pool.Delete(slot);
	CHECK(pool.New() == slot && pool.GetAt(car.handle) == nil);
	FixedTarget replacement = {&root, nil, pool.GetIndex(slot), 10, 0};
	root.matrix.pos.x = 20.0f;
	CHECK(!body.restore(replacement) && root.matrix.pos.x == 20.0f);
	CHECK(!body.apply(replacement, 0.25f));
	body.capture(replacement, false);
	CHECK(!body.apply(replacement, 0.5f));
	root.matrix.pos.x = 30.0f;
	body.capture(replacement, false);
	CHECK(!body.apply(replacement, 0.5f));
	root.matrix.right.x = 1.5f;
	body.capture(replacement, false);
	CHECK(!body.apply(replacement, 0.5f));
	FixedWheels a = {}, b = {};
	b.rotation[0] = -8.0f;
	a.rotation[1] = TWOPI - 0.2f;
	b.rotation[1] = 0.2f;
	b.height[0] = 0.2f;
	b.steer = -0.2f;
	b.fork = 0.4f;
	b.lean = -0.6f;
	auto w = a.sample(b, 0.5f, true);
	CHECK(w.rotation[0] == -4.0f && Abs(w.rotation[1] - TWOPI) < 0.00001f);
	CHECK(w.height[0] == 0.1f && w.steer == -0.1f && w.fork == 0.2f && w.lean == -0.3f);
	for(int fps : {20, 30, 60, 90, 120, 144, 165, 240}){
		FixedGameplay game;
		FixedPedPose history;
		FixedRigidPose hinge;
		RwFrame door = {};
		door.matrix.setIdentity();
		FixedTarget doorTarget = {&door, nil, 100, 10, 1};
		hinge.capture(doorTarget, true);
		unsigned hudMs = 0, renderTicks = 0;
		RwFrame camera = {};
		camera.matrix.setIdentity();
		// MoveLimb uses only the limb data, never dereferencing the owner.
		CPedIK ik(reinterpret_cast<CPed*>(&camera));
		const float target = DEGTORAD(85.0f);
		CHECK(game.begin(0, &camera) == 1);
		CTimer::UpdateFixed();
		root.matrix.setIdentity();
		data.bone.q = rw::makeQuat(1, 0, 0, 0);
		data.bone.t = rw::makeV3d(0, 0, 0);
		CDraw::SetFOV(60.0f);
		CPointLights::NumLights = 2;
		history.capture(player, game.capture(&camera, false));
		{
			// The camera flag only cuts together with a visible jump or turn.
			FixedGameplay g;
			RwMatrix start = camera.matrix;
			rw::int64 now = 1;
			auto shot = [&](float dx, float yaw, bool flag){
				g.begin(now += 33333334, &camera);
				rw::V3d pos = camera.matrix.pos;
				rw::Matrix::makeRotation(&camera.matrix, rw::Quat::rotation(yaw, rw::makeV3d(0, 1, 0)));
				camera.matrix.pos = pos;
				camera.matrix.pos.x += dx;
				return g.capture(&camera, flag);
			};
			shot(0, 0, false);
			CHECK(!shot(0.2f, 0, true) && !shot(5.0f, 0, false));
			CHECK(shot(5.0f, 0, true) && shot(25.0f, 0, false));
			CHECK(!shot(0, 0.1f, true) && !shot(0, 1.0f, false) && shot(0, 2.0f, true));
			camera.matrix = start;
		}
		float rotor = 0.0f;
		uint32 flicker = 0;
		const uint32 startMs = CTimer::GetTimeInMilliseconds();
		const uint32 startFrame = CTimer::GetFrameCounter();
		unsigned tick = 0, reached = 0, intermediate = 0;
		for(int i = 1; i <= fps; i++){
			rw::int64 now = 1000000000LL * i / fps;
			wallMs += 1000.0 / fps;
			unsigned due = game.begin(now, &camera);
			for(unsigned j = 0; j < due; j++){
				CTimer::UpdateFixed();
				CHECK(Abs(CTimer::GetTimeStepInSeconds() - 1.0f/30.0f) < 1.0e-6f);
				CHECK(CTimer::GetLogicalFramesPassed() == 1);
				++tick;
				rotor = FixedEquipment::advanceRotor(rotor);
				CPointLights::NumLights = 2;
				ik.MoveLimb(ik.m_headOrient, target, 0, CPedIK::ms_headInfo);
				if(!reached && ik.m_headOrient.yaw == target) reached = tick;
				camera.matrix.pos.x = float(tick);
				camera.matrix.update();
				root.matrix = camera.matrix;
				data.bone.t.x = float(tick);
				data.bone.q = rw::Quat::rotation(float(tick) * 0.04f, rw::makeV3d(0, 0, 1));
				CDraw::SetFOV(60.0f + tick);
				// A seamless camera mode change must not freeze the scene.
				bool cut = game.capture(&camera, tick == 12);
				if(tick == 12) CHECK(!cut);
				// The seat callbacks run at ticks 6 and 21. Only the preceding
				// snapshots know that entry or exit is in progress.
				player.parent = tick >= 6 && tick < 21 ? 100 : -1;
				int animated = tick == 5 || tick == 20 ? 100 : -1;
				bool paired = history.capture(player, cut, animated);
				if(tick == 6 || tick == 21) CHECK(paired);
				float angle = 0.05f * float(tick <= 15 ? tick : 30 - tick);
				rw::Matrix::makeRotation(&door.matrix, rw::Quat::rotation(angle, rw::makeV3d(0, 0, 1)));
				hinge.capture(doorTarget, cut);
			}
			float step = CTimer::GetTimeStep();
			auto seed = myrand_seed;
			{
				FixedGameplay::RenderScope scope(game);
				CHECK(CTimer::IsFixedRender() && CTimer::GetRenderTicks() == due);
				CHECK(CPointLights::NumLights == 2);
				++CPointLights::NumLights;
				CHECK(CTimer::GetEmissionStep() == CTimer::GetDefaultTimeStep());
				if(i > 1 && !due) CHECK(flicker == CTimer::VisualRandom(77));
				flicker = CTimer::VisualRandom(77);
				CHECK(myrand_seed == seed);
				myrand();
				renderTicks += CTimer::GetRenderTicks();
				hudMs += CTimer::GetTimeStepInMilliseconds();
				bool applied = history.apply(player, game.renderAlpha());
				bool doorApplied = hinge.apply(doorTarget, game.renderAlpha());
				float x = camera.matrix.pos.x;
				float angle = 0.05f * (x <= 15.0f ? x : 30.0f - x);
				CHECK(Abs(door.matrix.right.y - sinf(angle)) < 1.0e-5f);
				CHECK(Abs(CDraw::GetFOV() - (60.0f + x)) < 1.0e-5f);
				CHECK(Abs(x - root.matrix.pos.x) < 1.0e-5f);
				CHECK(Abs(x - data.bone.t.x) < 1.0e-5f);
				CHECK(Abs(data.bone.q.z - sinf(x * 0.02f)) < 1.0e-5f);
				CHECK(x >= float(tick) - 1 && x <= float(tick));
				if(x > float(tick)-1 && x < float(tick)) ++intermediate;
				CHECK(hinge.restore(doorTarget) == doorApplied);
				CHECK(history.restore(player) == applied);
			}
			CHECK(!CTimer::IsFixedRender() && CTimer::GetRenderTicks() == 1);
			CHECK(myrand_seed == seed);
			CHECK(CDraw::GetFOV() == 60.0f + tick);
			CHECK(camera.matrix.pos.x == float(tick));
			CHECK(root.matrix.pos.x == float(tick) && data.bone.t.x == float(tick));
			CHECK(Abs(data.bone.q.z - sinf(tick * 0.02f)) < 1.0e-5f);
			CHECK(CTimer::GetTimeStep() == step);
			float angle = 0.05f * float(tick <= 15 ? tick : 30 - tick);
			CHECK(Abs(door.matrix.right.y - sinf(angle)) < 1.0e-5f);
		}
		CHECK(tick == 30 && CTimer::GetFrameCounter() - startFrame == 30);
		CHECK(CTimer::GetTimeInMilliseconds() - startMs == 1000);
		CHECK(reached == 6);
		CHECK(Abs(rotor - 4.0f * TWOPI / 13.0f) < 0.00001f);
		CHECK(hudMs >= 999 && hudMs <= 1000 && renderTicks == 30);
		if(fps > 30) CHECK(intermediate > 0);
		CHECK(skeletonRestores > 0);
		skeletonRestores = 0;
		{
			CHECK(!history.apply({&root, &skin, 10, 1, -1}, 0.5f));
			CHECK(!history.apply({&root, &skin, 9, 1, 100}, 0.5f));
			player.parent = 100;
			history.capture(player, false);
			CHECK(!history.apply(player, 0.5f));
			player.parent = 101;
			history.capture(player, false);
			CHECK(!history.apply(player, 0.5f));
			player.parent = -1;
			history.capture(player, false, 100);
			player.parent = 101;
			CHECK(!history.capture(player, false));
			history.capture(player, false, 101);
			player.parent = -1;
			CHECK(!history.capture(player, true));
			history.capture(player, false, 100);
			player.parent = 100;
			root.matrix.pos.x = 32.0f;
			CHECK(!history.capture(player, false));
			root.matrix.pos.x = 30.0f;
			player.parent = -1;
			CHECK(!hinge.apply({&door, nil, 101, 10, 1}, 0.5f));
			hinge.capture({}, false);
			CHECK(!hinge.capture(doorTarget, false));
		}
		CHECK(skeletonRestores == 0);
		CHECK(game.begin(3000000000LL, &camera) == 0);
		{ FixedGameplay::RenderScope scope(game); CHECK(camera.matrix.pos.x == 30); }
		CHECK(game.stalled() && game.begin(3001000000LL, &camera) == 0 && game.stalled());
		game.reset();
		CHECK(game.begin(4000000000LL, &camera) == 1);
		std::printf("%d fps: %u ticks, head at tick %u, %u intermediate camera samples\n", fps, tick, reached, intermediate);
	}
	return 0;
}
