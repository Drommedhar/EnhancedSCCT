class EComputerMonitor extends EGameplayObjectDisplay;

function ChangeDisplay( optional Material newMaterial, optional bool bClear, optional bool bAdTex )
{
	Super.ChangeDisplay(newMaterial, bClear, bAdTex);

	// Turn lights 
	if( Skins.Length <= ScreenMaterialIndex )
		return;
	TurnLight( Skins[ScreenMaterialIndex] != OffMaterial, AI_NONE);
}
