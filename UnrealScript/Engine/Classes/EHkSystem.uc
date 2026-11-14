class EHkSystem extends Actor
	hideCategories(Advanced, CollFlag, Collision, Display, DL, EchelonHeat, EchelonModifier, Events, Havok, Interaction, LightList, Movement, Object, Sound, Surface, Wind)
	native;

#exec Texture Import File=Textures\Echelon\S_HkSystem.pcx Name=S_HkSystem Mips=Off MASKED=1 NOCONSOLE

cpptext
{
	virtual void SelectLinked(TArray<AActor*> &LinkedActors);
	virtual void PostScriptDestroyed();
}

var() editconst string			SystemName;
var() editconst array<actor>	SubActors;

defaultproperties
{
    bHidden=True
    Texture=Texture'Engine.S_HkSystem'
}