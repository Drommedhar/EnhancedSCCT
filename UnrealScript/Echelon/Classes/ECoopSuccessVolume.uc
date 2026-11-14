class ECoopSuccessVolume extends PhysicsVolume
	native;

var(CoopInfo) enum _CoopSuccessInteraction
{
	CourteEchelleOrBoost,
	TomoeNage
} CoopSuccessInteraction;

var(CoopInfo) SPatternTrigger ActionInitiated;
var(CoopInfo) SPatternTrigger ActionCompleted;
var(CoopInfo) SPatternTrigger ActionAborted;

function Touch(actor Other);
function UnTouch(actor Other);

function PostBeginPlay()
{
	Priority = 2;
}

function PawnEnteredVolume(Pawn P)
{
	local ECoopPlayerController EPC;

	if (!P.bIsPlayerPawn)
		return;

	EPC = ECoopPlayerController(P.Controller);

	if (EPC != None)
	{
		Log(self $ " Pawn entering ECoopSuccessVolume: " $ P);
	}
}

function PawnLeavingVolume(Pawn P)
{
	local ECoopPlayerController EPC;

	if (!P.bIsPlayerPawn)
		return;

	EPC = ECoopPlayerController(P.Controller);

	if (EPC != None)
	{
		Log(self $ " Pawn leaving ECoopSuccessVolume: " $ P);
	}
}

cpptext
{

}

defaultproperties
{
    bStatic=False
    bDirectional=True
    ColFlagPlayer=ECF_Detect
    ColFlagNPC=ECF_Detect
}
