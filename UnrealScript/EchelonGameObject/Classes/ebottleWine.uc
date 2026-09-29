class EbottleWine extends EGameplayObject;

defaultproperties
{
    bThrowable=True
    bPickable=True
    bShatterable=True
    HitPoints=300
    DamagedMeshes(0)=(StaticMesh=StaticMesh'Gameobjects_Obj.Throwable.WineBottle01b',CollPrimMesh=None,Percent=33.000000)
    DamagedMeshes(1)=(StaticMesh=StaticMesh'Gameobjects_Obj.Throwable.WineBottle01c',CollPrimMesh=None,Percent=66.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XGlassParticle',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    StaticMesh=StaticMesh'Gameobjects_Obj.Throwable.WineBottle01a'
    CollisionRadius=4.000000
    CollisionHeight=4.000000
}
