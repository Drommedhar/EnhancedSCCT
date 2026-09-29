class ComputerTrigger extends ComputerAccessComponent
	native;

var() array<Actor>	TriggeredActors;
var() name			TriggeredEvent;

cpptext
{
	virtual UBOOL Access( AEPlayerController *epc );
}

defaultproperties
{
    CompType="TypeTrigger"
}