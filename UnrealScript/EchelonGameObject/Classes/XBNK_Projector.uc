class XBNK_Projector extends EGameplayObjectLight;

defaultproperties
{
    bShatterable=False
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.2ndFlrSec_ProjectorB_BNK',CollPrimMesh=None,Percent=0.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerTower',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_Sfx_Electronic_Dest'
    StopMalfuncSounds(0)=Sound'SCX_Dysfunction.Stop_random_Sfx_Dys_GenElec'
    PlayMalfuncSounds(0)=Sound'SCX_Dysfunction.Play_random_Sfx_Dys_GenElec'
    MalfunctionMaskingIntensity=SM_MediumMasking
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.2ndFlrSec_Projector_BNK'
    CollisionRadius=44.000000
    HeatIntensity=0.100000
}
