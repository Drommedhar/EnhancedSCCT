class XBNKComputerTower extends EComputerSystem;

defaultproperties
{
    ScreenSaver=SCX_glow_material'03_Bank_Tex.Electronics.PC_ScreenSaver01_BNK'
    BootSequences(0)=(Screen=SCX_glow_material'03_Bank_Tex.Electronics.PC_Loading01_BNK',Sound=None,Time=2.000000)
    HitPoints=500
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Computer_TowerB_BNK',CollPrimMesh=StaticMesh'03_Bank_OBJ.Electronics.Computer_Tower_BNK_COL',Percent=50.000000)
    DamagedMeshes(1)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Computer_TowerC_BNK',CollPrimMesh=StaticMesh'03_Bank_OBJ.Electronics.Computer_Tower_BNK_COL',Percent=100.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerTower',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_Sfx_Electronic_Dest'
    StopMalfuncSounds(0)=Sound'SCX_Dysfunction.Stop_random_Sfx_Dys_GenElec'
    PlayMalfuncSounds(0)=Sound'SCX_Dysfunction.Play_random_Sfx_Dys_GenElec'
    MalfunctionMaskingIntensity=SM_MediumMasking
    AmbientPlaySound=Sound'SCX_Machine.Play_SFX_Computer_Hum_1'
    AmbientStopSound=Sound'SCX_Machine.Stop_SFX_Computer_Hum_1'
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Computer_Tower_BNK'
    SoundRadiusSaturation=150.000000
    SoundRadiusInaudible=500.000000
    SoundRadiusTransitLinear=400.000000
    CollisionPrimitive=StaticMesh'03_Bank_OBJ.Electronics.Computer_Tower_BNK_COL'
    ColFlagPlayer=ECF_BlockCP
    ColFlagHavok=ECF_BlockCP
    ColFlagProj=ECF_BlockCP
    ColFlagNPCShot=ECF_BlockCP
    ColFlagNPCVision=ECF_BlockCP
    HeatIntensity=0.800000
}
