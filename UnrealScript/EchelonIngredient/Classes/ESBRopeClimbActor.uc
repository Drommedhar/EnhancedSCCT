class ESBRopeClimbActor extends ESBRopeActor native placeable;

var Pawn PawnAttached;
var bool StiffenTop;
var bool StiffenBottom;
var() bool StartsRolled;
var() bool Rolled;

event PostBeginPlay()
{
	Super.PostBeginPlay();
	Rolled = StartsRolled;
}

function Stiffen(bool top)
{
	if (top)
	{
		StiffenTop = true;
		StiffenBottom = false;
	}
	else
	{
		StiffenTop = false;
		StiffenBottom = true;
	}
}

function UnRoll()
{
	Rolled = false;
	bCollides = true;
	bHidden = false;
}

function bool IsRolled()
{
	return Rolled;
}

function UnStiffen()
{
	StiffenTop = false;
	StiffenBottom = false;
}

cpptext
{
	AESBRopeClimbActor() {}
	virtual void Build();
	virtual void AttachPawn(APawn *p, UBOOL bAttach, UBOOL bCanGoDown = false);
	virtual UBOOL StepClimb(UBOOL bGoUp);
}

defaultproperties
{
    nbSeg=18
    Length=64.000000
    prevLength=32.000000
    collPlanes(0)=(W=-24.000000,X=1.000000,Y=0.000000,Z=0.000000)
    collPlanes(1)=(W=-24.000000,X=0.000000,Y=-1.000000,Z=0.000000)
    collPlanes(2)=(W=-24.000000,X=0.000000,Y=1.000000,Z=0.000000)
    collPlanes(3)=(W=-24.000000,X=-1.000000,Y=0.000000,Z=0.000000)
    collBoxes(0)=(X=(Min=0.000000,Max=100.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=-134.000000,Max=30.000000))
    nbIter=2
    nbNormalizeIter=6
    collActor=True
    bForceOwnZoneVisibility=False
    InteractionClass=Class'Echelon.ESBRopeClimbInteraction'
}
