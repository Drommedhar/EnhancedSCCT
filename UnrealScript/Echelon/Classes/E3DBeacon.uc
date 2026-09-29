class E3DBeacon extends Actor
	placeable
	native;

var vector	InitialLocation;
var() float	fRotationSpeed,
			fMoveDistance,
			fIncrementer;

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
}

defaultproperties
{
    fRotationSpeed=25000.000000
    bHidden=True
    DrawType=DT_StaticMesh
    StaticMesh=StaticMesh'Opsatmap_OBJ.Icons_minimap.Omap_Primary_All'
}
