//=============================================================================
// Scout used for path generation.
//=============================================================================
class Scout extends Pawn
	native;

var const float MaxLandingVelocity;

function PreBeginPlay()
{
	Destroy(); //scouts shouldn't exist during play
}

defaultproperties
{
    AccelRate=1.000000
    bIsNPCPawn=True
    bCollides=False
    bUseCollision=False
    CollisionRadius=52.000000
    ColFlagPlayer=ECF_None
    ColFlagNPC=ECF_None
}
