class EDetect extends Actor;

var bool bSent;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	SetBase(Owner);
}

function Touch(actor Other)
{
	if (!bSent && Other.bIsNPCPawn && Owner.Instigator.bIsPawn)
	{
		bSent = true;
		EAIPawn(Other).AI.NotifyShotJustMissed(EPawn(Owner.Instigator));
	}
}

defaultproperties
{
    bHidden=True
    bUseCollision=True
    CollisionRadius=50.000000
    CollisionHeight=50.000000
    ColFlagNPC=ECF_Detect
}
