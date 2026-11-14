class EbottleWineb extends EbottleWine;

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Gameobjects_Obj.Throwable.WineBottle02a", class'StaticMesh')));

	if (DamagedMeshes.Length == 0)
	{
		DamagedMeshes.Insert(0, 2);
		DamagedMeshes[0].StaticMesh = StaticMesh(DynamicLoadObject("Gameobjects_Obj.Throwable.WineBottle02b", class'StaticMesh'));
		DamagedMeshes[0].Percent = 33.000000;
		DamagedMeshes[1].StaticMesh = StaticMesh(DynamicLoadObject("Gameobjects_Obj.Throwable.WineBottle02c", class'StaticMesh'));
		DamagedMeshes[1].Percent = 66.000000;
	}
}

defaultproperties
{
    DamagedMeshes(0)=(StaticMesh=StaticMesh'Gameobjects_Obj.Throwable.WineBottle01b',CollPrimMesh=None,Percent=33.000000)
    DamagedMeshes(1)=(StaticMesh=StaticMesh'Gameobjects_Obj.Throwable.WineBottle01c',CollPrimMesh=None,Percent=66.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XGlassParticle',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
}
