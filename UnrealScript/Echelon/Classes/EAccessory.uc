class EAccessory extends EGameplayObject
	native;

var EPawn.eAccInfo accInfo;

// Called from EPawn::PostBeginPlay to set properties
event Setup();

function bool TakeHit()
{
	// If based on pawn && Accessory is set to detach, detach now
	if (Base != None && Base.bIsPawn &&
		(accInfo == EACC_NoBlock_NoDetach || accInfo == EACC_Block_NoDetach))
		return false;

	return Super.TakeHit();
}

cpptext
{
	virtual void AccSetup( AEPawn *pawn, const struct FstAccessoryInfo &info );
}

defaultproperties
{
    bDamageable=False
    bUsePhysic=True
    Begin Object Class=EHkRigidBody Name=EHkRigidBodyAcc
        hkShapeSize=(X=3.000000,Y=2.000000,Z=7.000000)
    End Object
    HavokData=EHkRigidBody'Echelon.EHkRigidBodyAcc'
}