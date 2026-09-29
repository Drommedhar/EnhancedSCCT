class EOtomoInteraction extends EInteractObject;

var() name	OtomoPatternID, OtomoLabel;

event bool IsAvailable()
{
	local vector PawnDir, OwnerDir;
	local float fDot;

	if((Owner != None) && (Owner.GetStateName() != 'DefaultState'))
		return false;

	PawnDir		= InteractionPlayerController.Pawn.Location;
	PawnDir.Z	= Owner.Location.Z;
	PawnDir		= Normal(PawnDir - Owner.Location);
	OwnerDir	= vector(Owner.Rotation);
	fDot		= OwnerDir dot PawnDir;
	if( fDot < 0.5f )
		return false;

	return Super.IsAvailable();
}

function string GetDescription()
{
	return Localize("Interaction", "Otomo", "Localization\\HUD");
}

function InitInteract( Controller instigator )
{
	// Hardcoded 
	EchelonLevelInfo(Level).SendPatternEvent(OtomoPatternID, OtomoLabel);

	instigator.Interaction = self;
	instigator.GotoState('s_SaveOtomo');
}

function SetInteractLocation( Pawn InteractPawn )
{
	local vector MovePos, X,Y,Z;
	local rotator MoveRot;
	local EPawn InteractEPawn;
	InteractEPawn = EPawn(InteractPawn);

	GetAxes(Owner.Rotation, X, Y, Z);

	MovePos = Owner.Location;
	MovePos += 75.495 * X;
	MovePos += -55.735 * Y;

	MoveRot = owner.Rotation;
	MoveRot.Yaw += 24939;

	AdjustPawnPosition(InteractPawn, MovePos);
	InteractEPawn.m_orientationStart	= InteractEPawn.Rotation;
	InteractEPawn.m_locationStart		= InteractEPawn.Location;
	InteractEPawn.m_orientationEnd		= MoveRot;
	InteractEPawn.m_locationEnd			= MovePos;
}

defaultproperties
{
    OtomoPatternID="Obj"
    OtomoLabel="OtomoSavedObjectives"
}