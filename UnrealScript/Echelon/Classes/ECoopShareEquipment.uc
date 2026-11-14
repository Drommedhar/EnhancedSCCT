/*************************************************************

Exchange equipment

	MasterAnimation --> giver
	SlaveAnimation  --> taker

**************************************************************/

class ECoopShareEquipment extends ECoopInteractObject
	native;

var EInventoryItem	ItemToShare;

// Just to be sure nothing gets called.
function Touch(actor Other);
function UnTouch(actor Other);
function Tick(float DeltaTime);

function SetInteractLocation(Pawn InteractPawn)
{
	local vector direction, direction2, X, Y, Z;
	local EPawn lPawn;

	lPawn = EPawn(InteractPawn);

	/* determine the future location/rotation */
	direction = PeerPC.Pawn.Location - lPawn.Location;

	lPawn.m_orientationStart	= lPawn.Rotation;
	lPawn.m_orientationEnd		= rotator(direction);
	lPawn.m_locationStart		= lPawn.Location;
	if (IsMaster)
	{
		direction2 = lPawn.Location - PeerPC.Pawn.Location;
		GetAxes(Rotator(direction2), X, Y, Z);
		lPawn.m_locationEnd			= PeerPC.Pawn.Location + (X * 70);
	}
	else
	{
		lPawn.m_locationEnd			= lPawn.Location;
	}
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact(AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual UBOOL IsValidCoopInteraction();
	AEInventoryItem*	GetItemToShare();
}

defaultproperties
{
    IsMaster=True
    JumpState="s_coopShareEquipment"
    MasterAnimation(0)="CoopPassCrAlGv0"
    MasterAnimation(1)="CoopPassStAlGv0"
    SlaveAnimation(0)="CoopPassCrAlRv0"
    SlaveAnimation(1)="CoopPassStAlRv0"
    iPriority=5000
    bUseCollision=False
}