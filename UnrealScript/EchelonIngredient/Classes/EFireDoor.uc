class EFireDoor extends ESwingingDoor
	NoAutoLoad // load only if in the map
	native;
var(Door)(Fire)		eDoorSide	NoInteractionSide;


cpptext
{
	virtual void GetActions( APawn *pawn, stDoorAction &op, stDoorAction &st, stDoorAction &ba, stDoorAction &br, stDoorAction &cl, stDoorAction &pi, stDoorAction &opt );
}

defaultproperties
{
    HandleType=SWHT_PushBar
}
