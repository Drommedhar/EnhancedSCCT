class EVolumeTrigger extends Trigger
	native;

var() Actor	AssociatedActor;	// Actor that's gonna be notified upon triggering self

var() bool				bLiquid,
						bFlammable;
var   int				iDirtynessFactor;

var()(Special)	float	fSpeedThreshold;
var()(Special)	name	TriggerEventID;

var bool bForwardTouchingEvent;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	// By default, use Owner as AssociatedActor
	if( AssociatedActor == None )
		AssociatedActor = Owner;
	SetBase(AssociatedActor);
}

function Touch( actor Other )
{
	if( IsRelevant(Other) )
	{
		// notify associated actor
		if( (fSpeedThreshold <= 0 || VSize(Other.Velocity) > fSpeedThreshold) &&
			AssociatedActor != None )
		{
			// For volume detection (mines, sensors, etc..)
			if( bForwardTouchingEvent )
				AssociatedActor.Touch(Other);
			AssociatedActor.Trigger(self, EPawn(Other), TriggerEventID);
		}

		if( bTriggerOnceOnly )
			Destroy();
		else if ( RepeatTriggerTime > 0 )
			SetTimer(RepeatTriggerTime, false);
	}
}

function UnTouch( actor Other )
{
	if( IsRelevant( Other ) && AssociatedActor != None && bForwardTouchingEvent )
		AssociatedActor.UnTouch(Other);
}

//------------------------------------------------------------------------
// Description		
//		for shootable volume (oil barrel,etc...)
//------------------------------------------------------------------------
function TakeDamage( int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag )
{
	if( TriggerType == TT_Shoot && AssociatedActor != None )
		AssociatedActor.Trigger(self, EventInstigator);
}

defaultproperties
{
    TriggerType=TT_PawnProximity
    RepeatTriggerTime=0.500000
    ColFlagNPC=ECF_Detect
    ColFlagProj=ECF_Detect
}
