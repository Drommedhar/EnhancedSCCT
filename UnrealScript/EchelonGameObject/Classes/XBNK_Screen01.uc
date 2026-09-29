class XBNK_Screen01 extends EComputerMonitor;

defaultproperties
{
    MalfunctionMaterial=SCX_glow_material'03_Bank_Tex.Electronics.PC_Noise_BNK'
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.1stFlrOffices_Secur_Screen01B_BNK',CollPrimMesh=None,Percent=0.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerScreen',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    bStaticMasking=True
    MaskingIntensity=SM_MediumMasking
    AmbientPlaySound=Sound'SCX_MaskingSound.Play_SFX_MaskingTemp'
    AmbientStopSound=Sound'SCX_MaskingSound.Stop_SFX_MaskingTemp'
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.1stFlrOffices_Secur_Screen01_BNK'
    SoundRadiusSaturation=350.000000
    SoundRadiusInaudible=1000.000000
    SoundRadiusTransitLinear=650.000000
    CollisionPrimitive=StaticMesh'03_Bank_OBJ.Electronics.1stFlrOffices_Secur_Screen01_BNK_COL'
    ColFlagProj=ECF_BlockCP
    ColFlagNPCVision=ECF_BlockCP
    HeatIntensity=0.400000
}
