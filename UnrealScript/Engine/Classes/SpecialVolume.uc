class SpecialVolume extends Volume
	native
	placeable;

var(Special) array<Actor> ActorList;
var(Special) array<SpecialVolume> VolumesList;

var(Special) bool bAllMore;
var(Special) bool bAllLess;

var(Special) bool bLighthouse;
var(Special) bool bLobby;

var bool bIsDone;

defaultproperties
{
    bIsSpecialVolume=True
}