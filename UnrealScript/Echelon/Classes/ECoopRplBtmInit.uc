class ECoopRplBtmInit extends ECoopInteractObject
	native;

var	ERapelRopeActor		Rope;
var EInteractObject		CoopExitInteraction;
var (Limits) float		fRight;
var (Limits) float		fLeft;
var bool				fromTop;
var float				fLength;			// sets by ECoopInteractionDispatch

function InitInteract(Controller Instigator)
{
	local EPlayerController EPC;

	if (bDisplayOnly)
		return;

	Instigator.Interaction = self;

	EPC = EPlayerController(Instigator);

	if (CoopExitInteraction == None)
		CoopExitInteraction = EPC.spawn(class'ECoopExitInteraction', EPC);

	EPC.Imanager.AddInteractionObj(CoopExitInteraction);

	Rope = ERapelRopeActor(EPC.RapelRope);

	// Create Rope
	if (Rope == None)
		Rope = Spawn(class'ERapelRopeActor', self);

	Super.InitInteract(Instigator);
}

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
	InteractEPawn.m_locationEnd			= Self.Location;

//	SetFoldPoint(EPlayerController(InteractPawn.Owner));
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual UBOOL IsValidCoopInteraction();
}

defaultproperties
{
    fRight=100.0000000
    fLeft=100.0000000
    fLength=450.0000000
    JumpState="s_CoopRplBtmInit"
    iPriority=4000
    bExclusive=False
    bDirectional=True
}