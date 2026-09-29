class EHokMic extends EGameplayObject;

var() float		CustomInteractionRadius,
				CustomInteractionHeight;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	if( Interaction != None )
		Interaction.SetCollisionSize(CustomInteractionRadius, CustomInteractionHeight);
}

defaultproperties
{
    CustomInteractionRadius=20.000000
    CustomInteractionHeight=20.000000
    eEEVAction=eEEVActions_Scan
    bElectricObject=True
    bHidden=True
    bJustVisibleHeat=True
    StaticMesh=StaticMesh'06_Hokkaido_OBJ.Details.Alcove_Pot_HOK'
    HeatIntensity=1.000000
    InteractionClass=Class'EchelonIngredient.EDisableMicInteraction'
}
