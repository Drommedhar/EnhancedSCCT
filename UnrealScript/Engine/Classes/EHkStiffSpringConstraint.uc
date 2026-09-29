// Havok stiff spring constraint (Point to Point) constraint.
// Constrains the given local pivot points of the two Actors together.

class EHkStiffSpringConstraint extends EHkConstraint
	native;

#exec Texture Import File=Textures\Echelon\S_HkStiffSpringConstraint.pcx Name=S_HkStiffSpringConstraint Mips=Off MASKED=1 NOCONSOLE

cpptext
{
#ifdef UNREAL_HAVOK
	virtual bool HavokInitActor(UBOOL forceEditor = false);
	virtual void PostEditMove();
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
#endif
}

var(HavokConstraint)(Spring) editconst int	hkSpringLength;

defaultproperties
{
    Texture=Texture'Engine.S_HkStiffSpringConstraint'
}