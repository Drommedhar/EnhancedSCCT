// The Havok Rigid body class.

class EHkRigidBody extends EHkObject
	native;

var actor Owner;
var transient notextexport const HavokPointer hkEntityPtr; //the hkEntity pointer for hkRigidbody

enum eHavokShapeType
{
	HST_Box,
	HST_Sphere,
	HST_Pill,
	HST_Cylinder,
	HST_Convex,
	HST_Concave,
};

enum eHavokAlignAxis
{
	HRB_AxisX,
	HRB_AxisY,
	HRB_AxisZ,
};

var()	float	hkMass;					// 0 == fixed body, overrides the keyframed flag. >0 == dynamic or keyframed motion.
var()	float	hkFriction;				// [0,1] How sticky something is.
var()	float	hkRestitution;			// [0,1] How bouncy something is.
var()   float	hkLinearDamping;		// >=0  damping on the linear velocity. Usualy very small (0 by default)
var()   float	hkAngularDamping;		// >=0  damping on the angular velocity. Usualy very small (0.05 by default)
var()	float	hkExtraRadius;
var()	vector	hkCenterOfMass;
var()   bool	hkActive;				// is the body to start moving?
var()   bool	hkKeyframed;			// transform taken from Unreal when Actor moves? Use this mode for Movers etc.
var()   bool    hkStabilizedInertia;	// false by default, but you can use this special Inertia computation mode 
										// for more unstable configurations like long thin objects

var()(SimpleShape) eHavokShapeType	hkShapeType;
var()(SimpleShape) eHavokAlignAxis	hkShapeAxis;
var()(SimpleShape) vector			hkShapeSize;

var()(Collision)   int		hkCollisionLayer; // 32 layers (see the 5 defaults above, but you can use whatever)
var()(Collision)   int		hkCollisionSystemGroup; // 0..32768 system groups.
var()(Collision)   int		hkCollisionSubpartID; // 0..64 subpart ids
var()(Collision)   int		hkCollisionSubpartIgnoreID; // 0..64 subpart ids

cpptext
{
#ifdef UNREAL_HAVOK
	void PostEditChange();
	void Serialize(FArchive& Ar);
	virtual void PostLoad();
#endif
}

defaultproperties
{
    hkMass=10.0000000
    hkFriction=0.5000000
    hkRestitution=0.4000000
    hkAngularDamping=0.0500000
    hkExtraRadius=3.0000000
    hkActive=true
    hkShapeSize=(X=10.0000000,Y=10.0000000,Z=10.0000000)
}