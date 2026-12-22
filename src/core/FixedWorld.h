#pragma once

class CEntity;
#ifdef REVC_FIXED30
class CObject;
class FixedWorld
{
public:
	static void capture(bool cut);
	static void saveEffect(CObject *obj);
	// Call before moving a static entity (doors, bridge, cranes) in a game tick.
	static void track(CEntity *entity);
	class Scope
	{
		bool active;
	public:
		Scope(bool enabled, float alpha);
		~Scope();
		Scope(const Scope &) = delete;
		Scope &operator=(const Scope &) = delete;
	};
};
#define TRACK_MOVED_ENTITY(e) FixedWorld::track(e)
#else
#define TRACK_MOVED_ENTITY(e)
#endif
