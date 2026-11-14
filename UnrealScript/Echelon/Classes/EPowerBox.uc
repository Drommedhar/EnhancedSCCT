class EPowerBox extends EGameplayObject
	native;

var() array<EGameplayObject>	PoweredObjects;
var() bool						bPowered;

native(2070) final function SwitchPower(bool bOn, Pawn pawnInstigator);

function TakeDamage(int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag)
{
	Super.TakeDamage(Damage, EventInstigator, HitLocation, HitNormal, Momentum, DamageType, PillTag);

	if (DamageType == DM_Electrostatic)
		Trigger(EventInstigator, EventInstigator, 'Toggle');
}

function Trigger(Actor Other, Pawn EventInstigator, optional Name EventID)
{
	Super.Trigger(Other, EventInstigator, EventID);
	switch (EventID)
	{
		case 'Activate':
		case 'SwitchOn':
			SwitchPower(true, EventInstigator);
			break;
		case 'Deactivate':
		case 'SwitchOff':
			SwitchPower(false, EventInstigator);
			break;
		case 'Toggle':
		default:
			SwitchPower(!bPowered, EventInstigator);
			break;
	}
}

cpptext
{
	virtual void PostBeginPlay();
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	UBOOL HasPower();
	void SwitchPower( UBOOL bOn, APawn *pawnInstigator );
}

defaultproperties
{
    bPowered=True
    bDamageable=False
}