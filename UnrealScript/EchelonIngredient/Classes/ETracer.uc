class ETracer extends Actor
	native
	placeable;

cpptext
{
	virtual void performPhysics(FLOAT DeltaSeconds);
}

defaultproperties
{
    Physics=PHYS_Flying
    DrawType=DT_StaticMesh
    StaticMesh=StaticMesh'Ingredients_obj.LightTracer_SFX.LightTracer_SFX'
}
