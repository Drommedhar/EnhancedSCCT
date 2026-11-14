class ETrapMover extends Mover
	native;

var() stPatternEvent			OpenEvent;
var() bool						Locked,
								bOpenAvailable,
								bNoOpticCable;
var() bool						bUseOpenWindowLowAnim;
var() vector					OpenOffset;

var()(LockPick) stPickLockInfo	PickLockSetting;

state TriggerToggle
{
	function Trigger(Actor Other, Pawn EventInstigator, optional name EventID)
	{
		switch (EventID)
		{
			case 'Toggle':
				bOpenAvailable = !bOpenAvailable;
				break;
			case 'Activate':
				bOpenAvailable = true;
				break;
			case 'Deactivate':
				bOpenAvailable = false;
				break;
			default:
				Super.Trigger(Other, EventInstigator, EventID);
				break;
		}
	}
}

function bool IsClosed()
{
	return (KeyNum == 0);
}

defaultproperties
{
    bOpenAvailable=True
    OpenOffset=(X=-101.000000)
    PickLockSetting=(TimePerQuadrant=1.000000,TiltPerQuadrant=2,MoveThreshold=0.300000)
    MoverGlideType=MV_MoveByTime
    bTriggerOnceOnly=True
    bIsTrapMover=True
    bUsePhysic=True
    InitialState="TriggerToggle"
}
