class EPatternTrigger extends Actor
	placeable;

var	   bool				 bAlreadyVisited;
var	   float			 TriggerTime;

var()  bool			     bTriggerOnlyOnce;
var()  class<EPattern>   PatternClass;
var()  Name				 JumpLabel;
var()  bool				 bEventExclusivity;  //It means we want our scripted event the only one to filter event

var EPattern			 Pattern;

/*-----------------------------------------------------------*\
|															 |
| PostBeginPlay                                              |
|                                                            |
\*-----------------------------------------------------------*/
function PostBeginPlay()
{
	bAlreadyVisited = false;
}


/*-----------------------------------------------------------*\
|															 |
| Touch                                                      |
|                                                            |
\*-----------------------------------------------------------*/
function Touch(actor Other)
{
	local vector HitNormal, HitLocation;
	local Pawn P;

	//cast the actor in Pawn
	P = Pawn(Other);
	if (P != None)
	{
		//check if the player is colliding
		if (P.controller.bIsPlayer)
		{
			if (Pattern == None)
			{
				// make sure not touching through wall
				if (Trace(HitNormal, HitLocation, Other.Location, Location, , , ETT_AsProj, true) == Other)
				{
					if (!((bAlreadyVisited) && (bTriggerOnlyOnce)))
					{
						bAlreadyVisited = true;
					}
				}
			}
		}
	}
}

defaultproperties
{
    bTriggerOnlyOnce=True
    bEventExclusivity=True
    bHidden=True
    bUseCollision=True
    CollisionRadius=40.0000000
    CollisionHeight=40.0000000
}