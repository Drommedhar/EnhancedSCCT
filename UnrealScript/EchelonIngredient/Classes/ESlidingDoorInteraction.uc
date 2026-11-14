class ESlidingDoorInteraction extends EDoorInteraction
	native;

function bool CanUseOpenDoorType(eOpenDoorType openType)
{
	if (openType == ODT_Normal || openType == ODT_Cautious)
		return true;

	return false;
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsAvailable();
	virtual void SetInteractLocation( APawn *interactPawn );
}
