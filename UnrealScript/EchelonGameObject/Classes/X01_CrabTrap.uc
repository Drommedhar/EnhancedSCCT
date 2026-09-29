class X01_CrabTrap extends EGameplayObject;

defaultproperties
{
    bDestroyWhenDestructed=False
    bDestroyOnlyByExplosion=True
    DamagedMeshes(0)=(StaticMesh=StaticMesh'01_LightHouse_OBJ.Details.CrabsTrap01_Broken_LGH',CollPrimMesh=None,Percent=100.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_CrabTrap',SpawnOnImpact=False,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=100.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    bUsePhysic=True
    StaticMesh=StaticMesh'01_LightHouse_OBJ.Details.CrabsTrap01_LGH'
}
