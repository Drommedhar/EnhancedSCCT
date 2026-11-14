class ECoopBlockingVolume extends PhysicsVolume
	native;

function Touch(actor Other);
function UnTouch(actor Other);

function PostBeginPlay()
{
	Priority = 1;
}

function PawnEnteredVolume(Pawn P)
{
	local ECoopPlayerController EPC;

	if (!P.bIsPlayerPawn)
		return;

	EPC = ECoopPlayerController(P.Controller);

	if (EPC != None)
	{
		Log(self $ "Pawn entering ECoopBlockingVolume: " $ P);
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
		Log(self $ "Pawn leaving ECoopBlockingVolume: " $ P);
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
