class EVent extends EGameplayObject
	native;

var(EntranceHeight) const enum EVentHeight
{
	VENT_Low,
	VENT_Med,
	VENT_High,
} EntranceHeight;

var() string InteractText;
var() string InteractOutText;
var() string InteractOutBackText;
var() bool NoGetIn;

var(Sound)(Occlusion) SoundData StaticMeshActor LinkedDynOccluder;
var(Multiplayer)	  EGameplayObject			LinkedEVent;

function SetOpeningFactor( float Fact )
{
	LinkedDynOccluder.OpeningFactor = Fact;
}

cpptext
{
	virtual void	PostLoad();
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_Obj.Object.VentEntrance", class'StaticMesh')));
}

defaultproperties
{
    InteractText="EnterCrawlSpace"
    InteractOutText="ExitFront"
    InteractOutBackText="ExitBack"
    bCheckSum=false
    bDamageable=false
    bDirectional=true
    CollisionRadius=10.0000000
    CollisionHeight=10.0000000
    InteractionClass=Class'EchelonIngredient.EVentInteraction'
}