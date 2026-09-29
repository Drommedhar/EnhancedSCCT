class ECustomObjectiveInteraction extends EObjectiveInteraction;

var() string	ObjectiveDescription;
var() bool		bUseOnlyOnce;

function PostBeginPlay()
{
	local string mapName;
	// Put back localized string into 
	mapName = "Localization\\" $ EchelonLevelInfo(Level).GetCurrentMapName(true);
	ObjectiveDescription = Localize("Interaction", ObjectiveDescription, mapName);
}

function string	GetDescription()
{
	return ObjectiveDescription;
}

function InitInteract( Controller instigator )
{
	PostInteract(instigator);	// needs to be bExclusive; PostInteract called before InitInteract
	if( bUseOnlyOnce )
		Destroy();
}

defaultproperties
{
    ObjectiveDescription="Custom interaction"
    bExclusive=false
}