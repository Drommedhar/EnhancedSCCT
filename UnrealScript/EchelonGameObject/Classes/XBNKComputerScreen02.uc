class XBNKComputerScreen02 extends EComputerMonitor;

defaultproperties
{
    ScreenMaterialIndex=0
    MalfunctionMaterial=SCX_glow_material'03_Bank_Tex.Electronics.PC_Noise_BNK'
    HitPoints=300
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.2ndFlrSec_Computer02_ScreenB_BNK',CollPrimMesh=StaticMesh'03_Bank_OBJ.Electronics.Computer_Screen_BNK_COL',Percent=50.000000)
    DamagedMeshes(1)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.2ndFlrSec_Computer02_ScreenC_BNK',CollPrimMesh=StaticMesh'03_Bank_OBJ.Electronics.Computer_Screen_BNK_COL',Percent=100.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerScreen',SpawnOnImpact=False,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=50.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    SpawnableObjects(1)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerTower',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_SFX_Screen_Dest'
    StopMalfuncSounds(0)=Sound'SCX_Dysfunction.Stop_random_Sfx_Dys_GenElec'
    PlayMalfuncSounds(0)=Sound'SCX_Dysfunction.Play_random_Sfx_Dys_GenElec'
    MalfunctionMaskingIntensity=SM_MediumMasking
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.2ndFlrSec_Computer02_Screen_BNK'
    CollisionPrimitive=StaticMesh'03_Bank_OBJ.Electronics.Computer_Screen_BNK_COL'
    ColFlagPlayer=ECF_BlockCP
    ColFlagNPC=ECF_BlockCP
    HeatIntensity=0.700000
}
