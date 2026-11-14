class EReflexSightAttach extends EScopeAttachment
	native;

function ResetNoise()
{
	Sn.mul = 2;
}

cpptext
{
	virtual eUseViewDir GetViewDir( FRotator &viewRot );
	virtual UBOOL AdjustAccuracy( FLOAT &base, FLOAT &movementMod, FLOAT &returnMod );
}

defaultproperties
{
    FOVs(0)=45.0000000
    ZoomLevel(0)=1.5000000
    bCheckSum=False
}