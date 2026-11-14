class ETelemetricDevice extends EGameplayObject
	notplaceable
	native;

var StaticMesh	FemaleTelemetricMesh;

state s_PawnPlacement
{
QuickCheck:
	Stop;

PlaceOnWall:
	// Device has been spawned with Epc as Owner
	Interaction.Interact(Controller(Owner));
}

defaultproperties
{
    FemaleTelemetricMesh=StaticMesh'Ingredients_obj.LockPick.SCX_DualLockpickLR_F'
    bElectricObject=True
    bDamageable=False
    StaticMesh=StaticMesh'Ingredients_obj.LockPick.SCX_DualLockpickLR_M'
    HeatIntensity=0.7000000
}