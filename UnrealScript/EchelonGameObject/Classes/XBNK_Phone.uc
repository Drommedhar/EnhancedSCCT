class XBNK_Phone extends EGameplayObject;

defaultproperties
{
    bElectricObject=True
    bDestroyWhenDestructed=False
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.2ndFlrSec_Phone_B_BNK',CollPrimMesh=None,Percent=100.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerKeyboard',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_Sfx_Phone_Dest'
    StopMalfuncSounds(0)=Sound'SCX_Dysfunction.Stop_random_Sfx_Dys_Tel'
    PlayMalfuncSounds(0)=Sound'SCX_Dysfunction.Play_random_Sfx_Dys_Tel'
    MalfunctionMaskingIntensity=SM_SmallMasking
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.2ndFlrSec_Phone_BNK'
    ColFlagNPCShot=ECF_Block
}
