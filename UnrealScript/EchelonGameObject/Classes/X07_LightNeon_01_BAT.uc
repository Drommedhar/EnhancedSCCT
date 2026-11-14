class X07_LightNeon_01_BAT extends EGameplayObjectLight;

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("07_Battery_OBJ.Lights.LightNeon_01_BAT", class'StaticMesh')));
	if (DamagedMeshes.Length == 0)
	{
		DamagedMeshes.Insert(0, 1);
		DamagedMeshes[0].StaticMesh = StaticMesh(DynamicLoadObject("07_Battery_OBJ.Lights.LightNeon_01B_BAT", class'StaticMesh'));
	}
}

defaultproperties
{
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_BulbeLight',SpawnOnImpact=False,SpawnOffset=(X=0.000000,Y=0.000000,Z=-20.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    bShadowCaster=False
    DrawScale3D=(X=1.000000,Y=2.000000,Z=1.000000)
}
