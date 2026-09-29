class EForegripAttach extends EWeaponAttachment
	native;

function AdjustScope( EScopeAttachment scope )
{
	scope.Sn.mul = 1;
}

cpptext
{
	virtual void AltFire();
	virtual UBOOL AdjustAccuracy( FLOAT &base, FLOAT &movementMod, FLOAT &returnMod );
}

defaultproperties
{
    AttachOffset=(X=25.0000000,Y=0.0000000,Z=3.0000000)
    AttachName="foregrip"
    bCheckSum=false
}