class EHkMotor extends Actor
	hideCategories(CollFlag, Collision, Display, EchelonHeat, EchelonModifier, Events, Havok, Interaction, LightList, Object, Sound, Surface, Wind)
	placeable
	native;

#exec Texture Import File=Textures\Echelon\S_HkMotor.pcx Name=S_HkMotor Mips=Off MASKED=1 NOCONSOLE

cpptext
{
#ifdef UNREAL_HAVOK

	virtual bool HavokInitActor(UBOOL forceEditor = false);
	virtual void HavokQuitActor();

	void* GetRigidBodyPtr();					// internal call

	void CheckForErrors();						// used for checking that this constraint is valid during map build
#ifndef RETAIL
	void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	UBOOL CheckOwnerUpdated();

	void Serialize(FArchive& Ar);
#endif
}

enum eRigidBodyAxis
{
	HKA_AxisX,
	HKA_AxisY,
	HKA_AxisZ,
};

var transient notextexport const HavokPointer hkMotorPtr;

// Actor to which apply action
var(HavokMotor) Actor			hkAttachedActor;
var(HavokMotor) eRigidBodyAxis	RotationAxis;
var(HavokMotor) float			Spin;
var(HavokMotor) float			Gain;
var(HavokMotor) bool			Active;

defaultproperties
{
    RotationAxis=HKA_AxisY
    Spin=5.000000
    Gain=2.000000
    Active=True
    Physics=PHYS_Havok
    Texture=Texture'Engine.S_HkMotor'
}
