//
// Level Change
// When triggered causes change to level described in URL
//
class ELevelChange extends Actor placeable;

var() string URL;
var() bool   bTravel;

function Touch(actor Other)
{
	local vector HitNormal, HitLocation;
	// make sure not touching through wall
	if (Other.bIsPlayerPawn && Trace(HitNormal, HitLocation, Other.Location, Location, vect(0, 0, 0), , ETT_AsPlayer, true) == Other)
	{
		ConsoleCommand("TRAVEL MAPNAME=" $ URL @ "ITEMS=" $ bTravel);
	}
}

defaultproperties
{
    bTravel=True
    bHidden=True
    bUseCollision=True
    ColFlagPlayer=ECF_Detect
}
