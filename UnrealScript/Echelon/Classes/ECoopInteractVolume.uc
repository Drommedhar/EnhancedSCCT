class ECoopInteractVolume extends PhysicsVolume
	native;

var(CoopInfo) enum _CoopInteraction
{
	DualRappellingUpStart,
	DualRappellingUpFinish,
	HangoverWithRope,
	ClimbOnTeammateShoulders
} CoopInteraction;

var(CoopInfo) float Limit;
var(CoopInfo) float RopeLength;
var(CoopInfo) bool  bAlignAtCenter;
var(CoopInfo) SPatternTrigger ActionInitiated;
var(CoopInfo) SPatternTrigger ActionCompleted;
var(CoopInfo) SPatternTrigger ActionAborted;

var class<ECoopInteractObject> RappellingInitClass;
var class<ECoopInteractObject> RappellingFinishClass;
var class<ECoopInteractObject> HangOverClass;
var class<ECoopInteractObject> TeammateShoulderClass;
var class<EExitInteraction> ExitInteractClass;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	RappellingInitClass		= class<ECoopInteractObject>(DynamicLoadObject("Echelon.ECoopRplBtmInit", class'Class'));
	RappellingFinishClass	= class<ECoopInteractObject>(DynamicLoadObject("Echelon.ECoopRplBtmFinish", class'Class'));
	HangOverClass			= class<ECoopInteractObject>(DynamicLoadObject("Echelon.ECoopHackRope", class'Class'));
	TeammateShoulderClass	= class<ECoopInteractObject>(DynamicLoadObject("Echelon.ECoopTeammateShoulders", class'Class'));
	ExitInteractClass		= class<EExitInteraction>(DynamicLoadObject("Echelon.ECoopExitInteraction", class'Class'));

	Priority = 3;
}

function Touch(actor Other)
{
	local Pawn P;
	local ECoopPlayerController EPC;

	P = Pawn(Other);
	if (P == None)
		return;

	if (!P.bIsPlayerPawn)
		return;

	EPC = ECoopPlayerController(P.Controller);
	if ((EPC != None) && (EPC.InteractionDispatcher != None))
	{
		EPC.InteractionDispatcher.CoopVolume = self;
		EPC.InteractionDispatcher.InteractionPlayerController = EPC;
		if (EPC.InteractionDispatcher.IsAvailable())
			EPC.InteractionDispatcher.Touch(Other);
		else
			Self.UnTouch(Other);
	}
}

function UnTouch(actor Other)
{
	local Pawn P;
	local ECoopPlayerController EPC;

	P = Pawn(Other);
	if (P == None)
		return;

	if (!P.bIsPlayerPawn)
		return;

	EPC = ECoopPlayerController(P.Controller);
	if ((EPC != None) && (EPC.InteractionDispatcher != None))
	{
		EPC.InteractionDispatcher.UnTouch(Other);
	}
}


function PawnEnteredVolume(Pawn P)
{
	local ECoopPlayerController EPC;

	// add coop interaction dispatcher
	Super.PawnEnteredVolume(P);

	if (!P.bIsPlayerPawn)
		return;

	EPC = ECoopPlayerController(P.Controller);

	if (EPC != None)
	{
		Log(self $ "Pawn entering ECoopInteractVolume: " $ P);

		EPC.InteractionDispatcher = spawn(class'ECoopInteractDispatch', EPC, , P.Location, Self.Rotation);
		EPC.InteractionDispatcher.CoopVolume = self;
	}
}

function PawnLeavingVolume(Pawn P)
{
	local ECoopPlayerController EPC;

	// remove coop interaction dispatcher
	Super.PawnLeavingVolume(P);

	if (!P.bIsPlayerPawn)
		return;

	EPC = ECoopPlayerController(P.Controller);

	if (EPC != None)
	{
		Log(self $ "Pawn leaving ECoopInteractVolume: " $ P);

		EPC.ExitFromContextualAction();
		if (EPC.InteractionDispatcher != None)
		{
			EPC.InteractionDispatcher.ShutdownInteraction();
			EPC.InteractionDispatcher.Destroy();
			EPC.InteractionDispatcher = None;
		}
	}
}

cpptext
{

}

defaultproperties
{
    Limit=200.000000
    RopeLength=220.000000
    bStatic=False
    bDirectional=True
    ColFlagPlayer=ECF_Detect
    ColFlagNPC=ECF_Detect
}
