// Havok Ball and Socket constraint (Point to Point) constraint.
// Constrains the given local pivot points of the two Actors together.

class EHkBallAndSocketConstraint extends EHkConstraint
	native;

#exec Texture Import File=Textures\Echelon\S_HkBSConstraint.pcx Name=S_HkBSConstraint Mips=Off MASKED=1 NOCONSOLE

cpptext
{
#ifdef UNREAL_HAVOK
	virtual bool HavokInitActor(UBOOL forceEditor = false);
	virtual void UpdateConstraintDetails();
#endif
}

defaultproperties
{
    Texture=Texture'Engine.S_HkBSConstraint'
}