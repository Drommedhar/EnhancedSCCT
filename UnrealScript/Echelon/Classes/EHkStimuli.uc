class EHkStimuli extends Actor
	hideCategories(Advanced, CollFlag, Collision, Display, DL, EchelonHeat, EchelonModifier, Havok, Interaction, LightList, Object, Sound, Surface, Wind)
	placeable;

#exec Texture Import File=..\Echelon\Textures\ic_hkStimuli.pcx Name=S_HkStimuli Mips=Off MASKED=0 NOCONSOLE

var(HavokStimuli) Actor		hkTargetActor;
var(HavokStimuli) float		hkForce;

function Trigger(actor Other, pawn EventInstigator, optional Name EventID)
{
	Log("HavokStimuli triggered on " $ hkTargetActor $ " by " $ Other);
	if (hkTargetActor != None)
		hkTargetActor.ApplyDamageImpulse(DM_None, /*P_LBody*/2, hkForce * Vector(Rotation), Location);
}

defaultproperties
{
    hkForce=100.0000000
    bHidden=True
    bDirectional=True
    Texture=Texture'Echelon.S_HkStimuli'
}