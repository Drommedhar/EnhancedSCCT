class ECoopRplBtmFinish extends ECoopInteractObject
	native;

function SetInteractLocation(Pawn InteractPawn)
{
	local vector X, Y, Z;
	local EPawn InteractEPawn;

	InteractEPawn = EPawn(InteractPawn);
	if (InteractEPawn == None)
		return;

	// common stuff
	GetAxes(Self.Rotation, X, Y, Z);

	InteractEPawn.m_orientationStart	= InteractPawn.Rotation;
	InteractEPawn.m_locationStart		= InteractPawn.Location;
	InteractEPawn.m_orientationEnd		= Rotator(X);
	InteractEPawn.m_locationEnd			= Self.Location - X * 3.0;
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsAvailable();
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual UBOOL IsValidCoopInteraction();
}

defaultproperties
{
    JumpState="s_CoopRplBtmFinish"
    iPriority=4000
    bExclusive=False
    bDirectional=True
}