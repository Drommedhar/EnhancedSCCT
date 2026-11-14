////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Name: Retinal Scanner door opening Interaction
//
// Description: Interaction to be able to open a door from a Retinal Scanner depending on who is scanned
//
////////////////////////////////////////////////////////////////////////////////////////////////////////////
class ECoopRetinalScannerInt extends ECoopInteractObject
	native;

var ERetinalScanner		Scanner;

function GetScanner()
{
	Scanner = ERetinalScanner(Owner);
	if (Scanner == None)
		Log("ERetinalScannerInteraction problem with Owner");
}

event FailedCoopTimedInteraction()
{
	Scanner.ObjectState = EObjectState_off;
}

function PostInteract(Controller Instigator)
{
	Super.PostInteract(Instigator);

	// reset granted stuff
	Scanner.GrantedByRequiredPawn = false;

	// Alone or grab both call this
	Instigator.GotoState(, 'RetinalEnd');
}

function SetInteractLocation(Pawn InteractPawn)
{
	local vector MovePos, X, Y, Z;
	local EPawn InteractEPawn;
	local vector HitLocation, HitNormal;

	if (Scanner == none)
		GetScanner();

	InteractEPawn = EPawn(InteractPawn);
	if (InteractEPawn == None)
		return;

	GetAxes(Scanner.Rotation, X, Y, Z);

	// set location depending on state
	MovePos		= Scanner.Location;
	MovePos    += Scanner.default.CollisionRadius * X;
	switch (InteractEPawn.Controller.GetStateName())
	{
		case 's_RetinalScanner':
			MovePos    += InteractEPawn.CollisionRadius * X;
			break;

		case 's_Grab':
			MovePos    += InteractEPawn.CollisionRadius * 1.7f * X;
			break;
		default: // needed when NPC not quite in s_RetinalScanner yet but wants to know destination to go
			MovePos    += InteractEPawn.CollisionRadius * X;
			break;
	}
	AdjustPawnPosition(InteractPawn, MovePos);
	InteractEPawn.m_orientationEnd		= Rotator(-X);
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsAvailable();
	virtual UBOOL IsValidCoopInteraction();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
}

defaultproperties
{
    iPriority=4000
}