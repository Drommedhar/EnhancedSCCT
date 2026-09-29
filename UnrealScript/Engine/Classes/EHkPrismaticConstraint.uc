// Havok Prismatic constraint. This constraint keeps the object
// on a given orientation and lateral movement (along primary axis)

class EHkPrismaticConstraint extends EHkConstraint
	native;

#exec Texture Import File=Textures\Echelon\S_HkPrismaticConstraint.pcx Name=S_HkPrismaticConstraint Mips=Off MASKED=1 NOCONSOLE

cpptext
{
#ifdef UNREAL_HAVOK
	virtual bool HavokInitActor(UBOOL forceEditor = false);
	virtual void UpdateConstraintDetails();
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
#endif
}

defaultproperties
{
    bDirectional=true
    Texture=Texture'Engine.S_HkPrismaticConstraint'
}