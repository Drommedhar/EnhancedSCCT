// Havok physical system, imported from a HKE file (from modellers such as Max or Maya) 
// and associated with the skeletal mesh by name. This is most commonly used for
// ragdolls and rigidbody based deformable meshes.

class EHkSkeletalSystem extends EHkObject
	noteditinlinenew
	native;

cpptext
{
#ifdef UNREAL_HAVOK
	void PostEditChange();
	virtual void UpdateListener();
#endif
}

var actor Owner;
var const notextexport int RigidBodySystemFilterInfo;
var const notextexport int RigidBodySystemNumber;  //the system number (group for rbs in the level) for this body. Set internally. Do not change.
var const notextexport int RigidBodyRootBoneIndex; //the the index into the skel mesh of the physics root bone. Set internally. Do not change.
var const notextexport int RigidBodyLastBoneIndex; //the the index into the skel mesh of the physics root bone. Set internally. Do not change.
var const notextexport int CachedLastRigidBodyRootBoneIndex; // When we quit, this stores the root node so that we can bake it bake into the actor rot if we want.

var const notextexport int hkPhantom; // normally null, but used by keyframed skeletal meshes if intrusion updates are used.

var() string SkeletonPhysicsFile; // HKE to use for this skeletal actor.

