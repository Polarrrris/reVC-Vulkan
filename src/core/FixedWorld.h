#pragma once

#ifdef REVC_FIXED30
class CObject;
class FixedWorld
{
public:
	static void capture(bool cut);
	static void saveEffect(CObject *obj);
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
#endif
