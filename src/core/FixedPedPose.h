#pragma once

#include "rphanim.h"

// Compare live handles before touching any object retained across simulation ticks.
struct FixedTarget
{
	RwFrame *root;
	RpHAnimHierarchy *skin;
	int32 handle, model, parent;

	bool sameEntity(const FixedTarget &other) const
	{
		return root && root == other.root && skin == other.skin && handle == other.handle && model == other.model;
	}

	bool matches(const FixedTarget &other) const
	{
		return sameEntity(other) && parent == other.parent;
	}
};

template<int MaxBones>
class FixedEntityPose
{
	struct Pose {
		RwMatrix root;
		rw::LocalPose bones[MaxBones ? MaxBones : 1];
	};
	Pose previous = {}, current = {}, saved = {};
	FixedTarget target = {};
	bool applied = false;
	int count = 0;
	bool paired = false;
	int32 transitionVehicle = -1;

	static int boneCount(RpHAnimHierarchy *skin)
	{
		if(!skin || !skin->matrices || !skin->interpolator || skin->numNodes <= 0 || skin->numNodes > MaxBones)
			return 0;
		rw::AnimInterpolator *anim = skin->interpolator;
		if(anim->numNodes != skin->numNodes || anim->currentInterpKeyFrameSize != sizeof(rw::HAnimInterpFrame))
			return 0;
		return skin->numNodes;
	}

	static rw::HAnimInterpFrame &bone(RpHAnimHierarchy *skin, int index)
	{
		return *reinterpret_cast<rw::HAnimInterpFrame*>(skin->interpolator->getInterpFrame(index));
	}

public:
	void reset(void) { target = {}; paired = false; transitionVehicle = -1; }

	bool capture(FixedTarget next, bool cut, int32 animatedVehicle = -1)
	{
		if(!next.root || !rw::isRigidTransform(*RwFrameGetMatrix(next.root))){
			reset();
			return false;
		}
		int n = boneCount(next.skin);
		previous = current;
		current.root = *RwFrameGetMatrix(next.root);
		float distance = rw::length(rw::sub(current.root.pos, previous.root.pos));
		// The last animation tick identifies the vehicle before the seat callback
		// flips bInVehicle. Only bridge a short, continuous on-foot/seat handoff.
		bool handoff = MaxBones && transitionVehicle >= 0 && distance <= 1.0f &&
			(animatedVehicle < 0 || animatedVehicle == transitionVehicle) &&
			((target.parent == -1 && next.parent == transitionVehicle) ||
			 (target.parent == transitionVehicle && next.parent == -1));
		paired = !cut && target.sameEntity(next) && n == count && distance <= 5.0f &&
		         (target.parent == next.parent || handoff);
		target = next;
		transitionVehicle = animatedVehicle;
		count = n;
		for(int i = 0; i < n; i++){
			const auto &f = bone(next.skin, i);
			current.bones[i] = {f.q, f.t};
		}
		return paired;
	}

	// CPed::PreRender evaluates the skeleton from local channels, not world matrices.
	bool apply(FixedTarget live, float alpha)
	{
		if(!paired || !target.matches(live) || boneCount(live.skin) != count) return false;
		saved.root = *RwFrameGetMatrix(live.root);
		*RwFrameGetMatrix(live.root) = rw::interpolateRigid(previous.root, current.root, alpha);
		RwFrameUpdateObjects(live.root);
		for(int i = 0; i < count; i++){
			auto &f = bone(live.skin, i);
			saved.bones[i] = {f.q, f.t};
			auto pose = rw::interpolatePose(previous.bones[i], current.bones[i], alpha);
			f.q = pose.rotation;
			f.t = pose.translation;
		}
		applied = true;
		return true;
	}

	bool restore(FixedTarget live)
	{
		if(!applied) return false;
		applied = false;
		if(!target.matches(live)) return false;
		*RwFrameGetMatrix(live.root) = saved.root;
		RwFrameUpdateObjects(live.root);
		if(boneCount(live.skin) == count){
			for(int i = 0; i < count; i++){
				auto &f = bone(live.skin, i);
				f.q = saved.bones[i].rotation;
				f.t = saved.bones[i].translation;
			}
			if(count) RpHAnimHierarchyUpdateMatrices(live.skin);
		}
		return true;
	}
};

// RpAnimBlendClumpInitSkinned uses a 64-entry bone table.
typedef FixedEntityPose<64> FixedPedPose;
typedef FixedEntityPose<0> FixedRigidPose;
