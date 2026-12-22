#include "common.h"
#ifdef REVC_FIXED30
#include "Pools.h"
#include "Bike.h"
#include "Boat.h"
#include "Heli.h"
#include "Plane.h"
#include "ModelIndices.h"
#include "RwHelper.h"
#include "Shadows.h"
#include "Timer.h"
#include "FixedWorld.h"
#include "FixedPedPose.h"
#include "FixedWheels.h"

namespace {
struct Hinge { int component; eDoors door; };
const Hinge hinges[] = {
	{CAR_DOOR_LF, DOOR_FRONT_LEFT}, {CAR_DOOR_RF, DOOR_FRONT_RIGHT},
	{CAR_DOOR_LR, DOOR_REAR_LEFT}, {CAR_DOOR_RR, DOOR_REAR_RIGHT},
	{CAR_BONNET, DOOR_BONNET}, {CAR_BOOT, DOOR_BOOT}
};
static_assert(ARRAY_SIZE(hinges) <= NUM_BOAT_NODES, "Vehicle part history too small");

struct VehicleHistory {
	FixedRigidPose pose, parts[NUM_BOAT_NODES];
	FixedEquipment oldParts = {}, newParts = {}, savedParts = {};
	float flapSteer = 0.0f;
	FixedWheels previous = {}, current = {}, saved = {};
	bool leanClean = false;
	CMatrix leanMatrix;
};

FixedPedPose pedestrians[NUMPEDS];
VehicleHistory vehicles[NUMVEHICLES];
FixedRigidPose objects[NUMOBJECTS];
struct ObjectEffect {
	FixedTarget live;
	RwMatrix root;
	bool hidden;
};
ObjectEffect effects[NUMOBJECTS];
int touched[NUMOBJECTS], numTouched;
// Static entities never enter the moving object path, but garages, scripts,
// the lift bridge and cranes still move them once per tick.
struct MovedEntity {
	int type, handle;	// type 0 marks a free entry
	int ticks;	// captures left without another move
	FixedRigidPose pose;
};
MovedEntity movedEntities[96];
CStoredShadow tickShadows[MAX_STOREDSHADOWS];
int16 numTickShadows;

FixedTarget target(CPed *ped)
{
	static const bool skipPlayer = getenv("REVC_NO_PLAYER_INTERPOLATION") != nil;
	if(!ped || !ped->m_rwObject || ped->m_attachedTo || (skipPlayer && ped->IsPlayer()) ||
	   RwObjectGetType(ped->m_rwObject) != rpCLUMP) return {};
	RpClump *clump = ped->GetClump();
	RpHAnimHierarchy *skin = IsClumpSkinned(clump) ? GetAnimHierarchyFromSkinClump(clump) : nil;
	int parent = ped->InVehicle() ? CPools::GetVehicleRef(ped->m_pMyVehicle) : -1;
	return {RpClumpGetFrame(clump), skin, CPools::GetPedRef(ped), ped->GetModelIndex(), parent};
}

FixedTarget target(CVehicle *v)
{
	if(!v || !v->m_rwObject) return {};
	return {rwObjectGetParent(v->m_rwObject), nil, CPools::GetVehicleRef(v), v->GetModelIndex(), v->m_vehType};
}

FixedTarget doorTarget(CAutomobile *car, const Hinge &part)
{
	if(!car->m_aCarNodes[part.component] || car->Damage.GetDoorStatus(part.door) == DOOR_STATUS_MISSING)
		return {};
	return {car->m_aCarNodes[part.component], nil, CPools::GetVehicleRef(car), car->GetModelIndex(), part.component};
}

// On helicopters the bonnet and boot nodes are rotors, not hinges.
unsigned hingeCount(CAutomobile *car)
{
	int model = car->GetModelIndex();
	return model == MI_DODO || model == MI_RHINO || car->IsRealHeli() ? 4 : ARRAY_SIZE(hinges);
}

void captureDoors(CAutomobile *car, VehicleHistory &h, bool cut)
{
	unsigned count = hingeCount(car);
	unsigned swing = car->GetModelIndex() == MI_DODO ? 2 : (count == 4 ? 0 : count);
	for(unsigned i = 0; i < count; ++i){
		const Hinge &part = hinges[i];
		if(i < swing) car->ProcessSwingingDoor(part.component, part.door);
		// Damage and detachment can change during ProcessSwingingDoor.
		h.parts[i].capture(doorTarget(car, part), cut);
	}
}

FixedTarget boatTarget(CBoat *boat, int node)
{
	return {boat->m_aBoatNodes[node], nil, CPools::GetVehicleRef(boat), boat->GetModelIndex(), node};
}

FixedEquipment equipment(CVehicle *v)
{
	if(v->IsCar()){
		auto *car = static_cast<CAutomobile*>(v);
		return {car->m_fPropellerRotation, car->m_fCarGunLR, 0, 0};
	}
	if(v->IsHeli()){
		auto *heli = static_cast<CHeli*>(v);
		return {heli->m_fRotorRotation, 0, heli->m_fSearchLightX, heli->m_fSearchLightY};
	}
#ifdef CPLANE_ROTORS
	if(v->IsPlane()) return {static_cast<CPlane*>(v)->m_fRotorRotation, 0, 0, 0};
#endif
	return {};
}

void setEquipment(CVehicle *v, const FixedEquipment &p)
{
	if(v->IsCar()){
		auto *car = static_cast<CAutomobile*>(v);
		car->m_fPropellerRotation = p.rotation;
		car->m_fCarGunLR = p.turret;
	}else if(v->IsHeli()){
		auto *heli = static_cast<CHeli*>(v);
		heli->m_fRotorRotation = p.rotation;
		heli->m_fSearchLightX = p.spotX;
		heli->m_fSearchLightY = p.spotY;
	}
#ifdef CPLANE_ROTORS
	else if(v->IsPlane()) static_cast<CPlane*>(v)->m_fRotorRotation = p.rotation;
#endif
}

FixedTarget target(CObject *obj)
{
	if(!obj || !obj->m_rwObject || obj->GetIsStatic() || obj->bIsPickup) return {};
	return {rwObjectGetParent(obj->m_rwObject), nil, CPools::GetObjectRef(obj), obj->GetModelIndex(), -1};
}

int entityHandle(CEntity *e)
{
	if(e->IsObject()) return CPools::GetObjectRef(static_cast<CObject*>(e));
	if(e->IsBuilding()) return CPools::GetBuildingPool()->GetIndex(static_cast<CBuilding*>(e));
	if(e->IsDummy()) return CPools::GetDummyPool()->GetIndex(static_cast<CDummy*>(e));
	return -1;
}

// Streaming and dummy conversion can free the entity at any time: resolve its handle.
FixedTarget target(const MovedEntity &m)
{
	CEntity *e = nil;
	if(m.type == ENTITY_TYPE_OBJECT && CPools::GetObjectPool()){
		CObject *obj = CPools::GetObject(m.handle);
		// Moving objects and pickups have their own path.
		if(obj && obj->GetIsStatic() && !obj->bIsPickup) e = obj;
	}else if(m.type == ENTITY_TYPE_BUILDING && CPools::GetBuildingPool())
		e = CPools::GetBuildingPool()->GetAt(m.handle);
	else if(m.type == ENTITY_TYPE_DUMMY && CPools::GetDummyPool())
		e = CPools::GetDummyPool()->GetAt(m.handle);
	if(!e || !e->m_rwObject) return {};
	return {rwObjectGetParent(e->m_rwObject), nil, m.handle, e->GetModelIndex(), -2 - m.type};
}

template<class T>
FixedWheels readWheels(T *v)
{
	FixedWheels w = {};
	w.steer = v->m_fSteerAngle;
	for(unsigned i = 0; i < ARRAY_SIZE(v->m_aWheelRotation); i++){
		w.rotation[i] = v->m_aWheelRotation[i];
		w.height[i] = v->m_aWheelPosition[i];
	}
	return w;
}

template<class T>
void writeWheels(T *v, const FixedWheels &w)
{
	v->m_fSteerAngle = w.steer;
	for(unsigned i = 0; i < ARRAY_SIZE(v->m_aWheelRotation); i++){
		v->m_aWheelRotation[i] = w.rotation[i];
		v->m_aWheelPosition[i] = w.height[i];
	}
}

FixedWheels readBike(CBike *bike)
{
	FixedWheels w = readWheels(bike);
	w.fork = bike->m_fWheelAngle;
	w.lean = bike->m_fLeanLRAngle;
	return w;
}

// Resolve every slot again on exit: streaming may have destroyed its original frame.
void present(bool restore, float alpha)
{
	auto *vp = CPools::GetVehiclePool();
	for(int i = 0; vp && i < vp->GetSize() && i < NUMVEHICLES; i++){
		CVehicle *v = vp->GetSlot(i);
		VehicleHistory &h = vehicles[i];
		FixedTarget live = target(v);
		if(!(restore ? h.pose.restore(live) : h.pose.apply(live, alpha))) continue;
		if(!restore) h.savedParts = equipment(v);
		setEquipment(v, restore ? h.savedParts : h.oldParts.sample(h.newParts, alpha));
		if(v->IsCar()){
			CAutomobile *car = static_cast<CAutomobile*>(v);
			unsigned count = hingeCount(car);
			for(unsigned j = 0; j < count; ++j){
				FixedTarget door = doorTarget(car, hinges[j]);
				if(restore) h.parts[j].restore(door);
				else h.parts[j].apply(door, alpha);
			}
			if(!restore) h.saved = readWheels(car);
			writeWheels(car, restore ? h.saved : h.previous.sample(h.current, alpha, car->IsRealHeli()));
		}else if(v->IsBike()){
			CBike *bike = static_cast<CBike*>(v);
			if(!restore){
				h.saved = readBike(bike);
				h.leanClean = bike->bLeanMatrixClean;
				if(h.leanClean) h.leanMatrix = bike->m_leanMatrix;
			}
			FixedWheels w = restore ? h.saved : h.previous.sample(h.current, alpha, false);
			writeWheels(bike, w);
			bike->m_fWheelAngle = w.fork;
			bike->m_fLeanLRAngle = w.lean;
			bike->bLeanMatrixClean = restore && h.leanClean;
			if(bike->bLeanMatrixClean) bike->m_leanMatrix = h.leanMatrix;
		}else if(v->IsBoat()){
			for(int j = BOAT_MOVING; j < NUM_BOAT_NODES; ++j){
				FixedTarget node = boatTarget(static_cast<CBoat*>(v), j);
				if(restore) h.parts[j].restore(node);
				else h.parts[j].apply(node, alpha);
			}
		}
	}
	auto *pp = CPools::GetPedPool();
	for(int i = 0; pp && i < pp->GetSize() && i < NUMPEDS; i++){
		FixedTarget live = target(pp->GetSlot(i));
		if(restore) pedestrians[i].restore(live);
		else pedestrians[i].apply(live, alpha);
	}
	auto *op = CPools::GetObjectPool();
	for(int i = 0; op && i < op->GetSize() && i < NUMOBJECTS; i++){
		FixedTarget live = target(op->GetSlot(i));
		if(restore) objects[i].restore(live);
		else objects[i].apply(live, alpha);
	}
	for(auto &m : movedEntities){
		if(!m.type) continue;
		if(restore) m.pose.restore(target(m));
		else m.pose.apply(target(m), alpha);
	}
}
}

void FixedWorld::track(CEntity *entity)
{
	if(!entity || !entity->m_rwObject) return;
	int type = entity->GetType(), handle = entityHandle(entity);
	if(handle < 0) return;
	MovedEntity *slot = nil;
	for(auto &m : movedEntities){
		if(m.type == type && m.handle == handle){
			m.ticks = 2;
			return;
		}
		if(!slot && (!m.type || !target(m).root)) slot = &m;
	}
	if(!slot) return;
	slot->type = type;
	slot->handle = handle;
	slot->ticks = 2;
	slot->pose.reset();
	// The pose before the first step, so that the movement also starts smoothly.
	slot->pose.capture(target(*slot), true);
}

// Save only objects touched by draw-time effects, including on stalled frames.
void FixedWorld::saveEffect(CObject *obj)
{
	if(!obj->m_rwObject) return;
	int handle = CPools::GetObjectRef(obj);
	int index = handle >> 8;
	if(index < 0 || index >= NUMOBJECTS) return;
	ObjectEffect &e = effects[index];
	FixedTarget live = {rwObjectGetParent(obj->m_rwObject), nil, handle, obj->GetModelIndex(), -1};
	if(!live.root || e.live.matches(live)) return;
	if(!e.live.root) touched[numTouched++] = index;
	e.live = live;
	e.root = *RwFrameGetMatrix(live.root);
	e.hidden = obj->bDoNotRender;
}

void FixedWorld::capture(bool cut)
{
	auto *vp = CPools::GetVehiclePool();
	for(int i = 0; vp && i < vp->GetSize() && i < NUMVEHICLES; i++){
		CVehicle *v = vp->GetSlot(i);
		VehicleHistory &h = vehicles[i];
		FixedTarget live = target(v);
		bool paired = h.pose.capture(live, cut);
		if(!live.root) continue;
		h.previous = h.current;
		if(v->IsCar()){
			CAutomobile *car = static_cast<CAutomobile*>(v);
			car->UpdateSimpleWheelContacts();
			car->AdvanceWheelRotation();
			car->AdvanceMovingParts();
			captureDoors(car, h, !paired);
			h.current = readWheels(car);
		}else if(v->IsBike()){
			CBike *bike = static_cast<CBike*>(v);
			bike->AdvanceWheelRotation();
			h.current = readBike(bike);
		}else if(v->IsBoat()){
			auto *boat = static_cast<CBoat*>(v);
			if(!paired) h.flapSteer = 0.0f;
			boat->AdvanceMovingParts(h.flapSteer);
			for(int j = BOAT_MOVING; j < NUM_BOAT_NODES; ++j)
				h.parts[j].capture(boatTarget(boat, j), !paired);
		}else if(v->IsHeli()){
			auto *heli = static_cast<CHeli*>(v);
			heli->m_fRotorRotation = FixedEquipment::advanceRotor(heli->m_fRotorRotation);
		}
#ifdef CPLANE_ROTORS
		else if(v->IsPlane()){
			auto *plane = static_cast<CPlane*>(v);
			plane->m_fRotorRotation = FixedEquipment::advanceRotor(plane->m_fRotorRotation);
		}
#endif
		h.oldParts = h.newParts;
		h.newParts = equipment(v);
	}
	auto *pp = CPools::GetPedPool();
	for(int i = 0; pp && i < pp->GetSize() && i < NUMPEDS; i++){
		CPed *ped = pp->GetSlot(i);
		int32 animatedVehicle = -1;
		if(ped && ped->m_pMyVehicle && !ped->bVehExitWillBeInstant &&
		   (ped->EnteringCar() || ped->m_nPedState == PED_EXIT_CAR))
			animatedVehicle = CPools::GetVehicleRef(ped->m_pMyVehicle);
		pedestrians[i].capture(target(ped), cut, animatedVehicle);
	}
	auto *op = CPools::GetObjectPool();
	for(int i = 0; op && i < op->GetSize() && i < NUMOBJECTS; i++)
		objects[i].capture(target(op->GetSlot(i)), cut);

	for(auto &m : movedEntities){
		if(!m.type) continue;
		// One capture after the last move settles both poses at the end position.
		if(--m.ticks < 0 || !target(m).root) m.type = 0;
		else m.pose.capture(target(m), cut);
	}

	// Preserve only simulation submissions. PreRender rebuilds the rest per draw.
	numTickShadows = CShadows::ShadowsStoredToBeRendered;
	for(int i = 0; i < numTickShadows; i++) tickShadows[i] = CShadows::asShadowsStored[i];
}

FixedWorld::Scope::Scope(bool enabled, float alpha) : active(enabled)
{
	if(!active) return;
	if(!CTimer::GetRenderTicks()){
		CShadows::ShadowsStoredToBeRendered = numTickShadows;
		for(int i = 0; i < numTickShadows; i++) CShadows::asShadowsStored[i] = tickShadows[i];
	}
	present(false, alpha);
}

FixedWorld::Scope::~Scope()
{
	while(numTouched){
		ObjectEffect &e = effects[touched[--numTouched]];
		CObject *obj = CPools::GetObjectPool() ? CPools::GetObject(e.live.handle) : nil;
		if(obj && obj->m_rwObject && obj->GetModelIndex() == e.live.model &&
		   rwObjectGetParent(obj->m_rwObject) == e.live.root){
			obj->bDoNotRender = e.hidden;
			*RwFrameGetMatrix(e.live.root) = e.root;
			RwFrameUpdateObjects(e.live.root);
		}
		e.live = {};
	}
	if(active) present(true, 0.0f);
}
#endif
