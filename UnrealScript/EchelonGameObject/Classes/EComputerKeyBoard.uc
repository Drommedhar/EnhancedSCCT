class EComputerKeyBoard extends EGameplayObject
	Obsolete
	notplaceable;

function Trigger( actor Other, pawn EventInstigator, optional Name EventID )
{
	Super.Trigger(Other, EventInstigator, EventID);

	if( Owner != None )
		Owner.Trigger(Other, EventInstigator, EventID);
}

defaultproperties
{
    Begin Object Class=ActionComponent Name=ActionComponent0
        Anim="KbrdStNmFd2"
        OffsetLoc=(X=59.000000,Y=0.000000,Z=0.000000)
        Rot=(X=-1.000000,Y=0.000000,Z=0.000000)
    End Object
    ActionComponent=ActionComponent'EchelonGameObject.ActionComponent0'
}